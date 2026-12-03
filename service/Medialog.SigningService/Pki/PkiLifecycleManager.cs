using System.Security.Cryptography.X509Certificates;
using System.Net.NetworkInformation;
using System.Text.Json;

namespace Medialog.SigningService.Pki;

public sealed class PkiLifecycleManager : BackgroundService
{
    private readonly PkiOptions _options;
    private readonly PkiInitializationResult _initial;
    private readonly IServerCertificateIssuer _certificateIssuer;
    private readonly ILogger<PkiLifecycleManager> _logger;
    private readonly SemaphoreSlim _gate = new(1, 1);
    private readonly object _historyLock = new();
    private readonly List<PkiRotationHistoryEntry> _history = [];
    private readonly string _statePath;
    private X509Certificate2 _serverCertificate;
    private DateTimeOffset? _lastCheckUtc;
    private string? _lastError;
    private CancellationToken _stoppingToken;

    public PkiLifecycleManager(PkiOptions options, PkiInitializationResult initial,
        IServerCertificateIssuer certificateIssuer, ILogger<PkiLifecycleManager> logger)
    {
        _options = options;
        _initial = initial;
        _certificateIssuer = certificateIssuer;
        _logger = logger;
        _serverCertificate = initial.ServerCertificate;
        _statePath = Path.GetFullPath(Environment.ExpandEnvironmentVariables(options.Lifecycle.StatePath));
        LoadState();
    }

    public X509Certificate2 CurrentServerCertificate => Volatile.Read(ref _serverCertificate);

    public PkiLifecycleStatus GetStatus()
    {
        var now = DateTimeOffset.UtcNow;
        var server = CurrentServerCertificate;
        PkiRotationHistoryEntry[] history;
        lock (_historyLock) history = _history.ToArray();
        return new PkiLifecycleStatus(
            _options.Lifecycle.Enabled, _options.Lifecycle.RenewalLeadTimeDays,
            _options.Lifecycle.CheckIntervalHours,
            _initial.RootCaCertificate.Thumbprint ?? string.Empty,
            _initial.RootCaCertificate.NotAfter.ToUniversalTime(),
            _initial.IssuingCaCertificate.Thumbprint ?? string.Empty,
            _initial.IssuingCaCertificate.NotAfter.ToUniversalTime(),
            server.Thumbprint ?? string.Empty, server.NotBefore.ToUniversalTime(),
            server.NotAfter.ToUniversalTime(),
            Math.Max(0, (int)Math.Ceiling((server.NotAfter.ToUniversalTime() - now.UtcDateTime).TotalDays)),
            _lastCheckUtc, _lastError, history);
    }

    public async Task<PkiRotationResult> RotateServerCertificateAsync(
        string actor, bool force, CancellationToken cancellationToken = default)
    {
        await _gate.WaitAsync(cancellationToken);
        try
        {
            var current = CurrentServerCertificate;
            var now = DateTimeOffset.UtcNow;
            var sanRefreshRequired = _certificateIssuer.RequiresServerCertificateRefresh(current);
            if (!force && !sanRefreshRequired &&
                current.NotAfter.ToUniversalTime() - now.UtcDateTime >
                    TimeSpan.FromDays(_options.Lifecycle.RenewalLeadTimeDays))
                return new PkiRotationResult(false, "NOT_DUE",
                    current.Thumbprint ?? string.Empty, current.NotAfter.ToUniversalTime(),
                    "The active Server TLS certificate is not yet inside the renewal window and its SAN set is current.");

            var next = _certificateIssuer.IssueReplacementServerCertificate(
                _initial.IssuingCaCertificate, _initial.RootCaCertificate);
            if (string.Equals(next.Thumbprint, current.Thumbprint, StringComparison.OrdinalIgnoreCase))
            {
                next.Dispose();
                throw new InvalidOperationException("Replacement Server TLS certificate has the same thumbprint.");
            }

            Interlocked.Exchange(ref _serverCertificate, next);
            var entry = new PkiRotationHistoryEntry(
                Guid.NewGuid().ToString("N"), "ServerTls",
                current.Thumbprint ?? string.Empty, next.Thumbprint ?? string.Empty,
                now, next.NotAfter.ToUniversalTime(), actor, "Activated",
                sanRefreshRequired
                    ? "Network interface or DNS SAN set changed; same Issuing CA and non-exportable server key retained."
                    : "Same Issuing CA; existing non-exportable server key retained.");
            lock (_historyLock) _history.Insert(0, entry);
            _lastError = null;
            try { await SaveStateAsync(cancellationToken); }
            catch (Exception ex)
            {
                _lastError = "Certificate activated, but lifecycle history persistence failed.";
                _logger.LogError(ex, "Server TLS rotated but lifecycle state could not be persisted.");
            }

            _logger.LogInformation(
                "Server TLS rotated. Previous={Previous}; Current={Current}; NotAfter={NotAfter}; Actor={Actor}",
                entry.PreviousThumbprint, entry.NewThumbprint, entry.NotAfterUtc, actor);
            return new PkiRotationResult(true, "ROTATED", entry.NewThumbprint,
                entry.NotAfterUtc, "Server TLS certificate was replaced and chains to the existing Issuing CA.");
        }
        catch (Exception ex)
        {
            _lastError = ex.Message;
            _logger.LogError(ex, "Server TLS certificate rotation failed.");
            throw;
        }
        finally { _gate.Release(); }
    }

    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        ValidateOptions();
        _stoppingToken = stoppingToken;
        NetworkChange.NetworkAddressChanged += OnNetworkAddressChanged;
        try
        {
            await CheckAndRotateAsync(stoppingToken);
            while (!stoppingToken.IsCancellationRequested)
            {
                await Task.Delay(TimeSpan.FromHours(_options.Lifecycle.CheckIntervalHours), stoppingToken);
                await CheckAndRotateAsync(stoppingToken);
            }
        }
        finally
        {
            NetworkChange.NetworkAddressChanged -= OnNetworkAddressChanged;
        }
    }

    private void OnNetworkAddressChanged(object? sender, EventArgs eventArgs)
    {
        if (_stoppingToken.IsCancellationRequested)
            return;

        _ = Task.Run(async () =>
        {
            try
            {
                await CheckAndRotateAsync(_stoppingToken);
            }
            catch (OperationCanceledException) when (_stoppingToken.IsCancellationRequested)
            {
                // Service is stopping.
            }
        }, CancellationToken.None);
    }

    private async Task CheckAndRotateAsync(CancellationToken ct)
    {
        _lastCheckUtc = DateTimeOffset.UtcNow;
        if (!_options.Lifecycle.Enabled) return;
        try
        {
            var result = await RotateServerCertificateAsync("automatic-pki-lifecycle", false, ct);
            if (result.Rotated) _logger.LogInformation("Automatic PKI lifecycle action: {Code}", result.Code);
        }
        catch (Exception ex)
        {
            _lastError = ex.Message;
            _logger.LogError(ex, "Automatic PKI lifecycle check failed.");
        }
    }

    private void ValidateOptions()
    {
        if (_options.Lifecycle.RenewalLeadTimeDays is < 1 or > 365)
            throw new InvalidOperationException("RenewalLeadTimeDays must be 1..365.");
        if (_options.Lifecycle.CheckIntervalHours is < 1 or > 24)
            throw new InvalidOperationException("CheckIntervalHours must be 1..24.");
        if (string.IsNullOrWhiteSpace(_options.Lifecycle.StatePath))
            throw new InvalidOperationException("PKI lifecycle StatePath is required.");
    }

    private void LoadState()
    {
        try
        {
            if (!File.Exists(_statePath)) return;
            var state = JsonSerializer.Deserialize<PkiLifecyclePersistedState>(File.ReadAllText(_statePath));
            if (state?.History is null) return;
            lock (_historyLock) _history.AddRange(state.History.OrderByDescending(x => x.StartedUtc));
        }
        catch (Exception ex) { _logger.LogWarning(ex, "PKI lifecycle state could not be loaded."); }
    }

    private async Task SaveStateAsync(CancellationToken ct)
    {
        var directory = Path.GetDirectoryName(_statePath)
            ?? throw new InvalidOperationException("PKI lifecycle state path has no parent directory.");
        Directory.CreateDirectory(directory);
        PkiRotationHistoryEntry[] history;
        lock (_historyLock) history = _history.Take(200).ToArray();
        var state = new PkiLifecyclePersistedState(1, DateTimeOffset.UtcNow,
            CurrentServerCertificate.Thumbprint ?? string.Empty, history);
        var temporary = _statePath + ".tmp";
        await File.WriteAllTextAsync(temporary,
            JsonSerializer.Serialize(state, new JsonSerializerOptions { WriteIndented = true }), ct);
        File.Move(temporary, _statePath, overwrite: true);
    }
}

public sealed record PkiLifecycleStatus(
    bool AutomaticRenewalEnabled, int RenewalLeadTimeDays, int CheckIntervalHours,
    string RootCaThumbprint, DateTime RootCaNotAfterUtc,
    string IssuingCaThumbprint, DateTime IssuingCaNotAfterUtc,
    string ServerTlsThumbprint, DateTime ServerTlsNotBeforeUtc,
    DateTime ServerTlsNotAfterUtc, int ServerTlsDaysRemaining,
    DateTimeOffset? LastCheckUtc, string? LastError,
    IReadOnlyList<PkiRotationHistoryEntry> History);

public sealed record PkiRotationHistoryEntry(
    string RotationId, string CertificateType, string PreviousThumbprint,
    string NewThumbprint, DateTimeOffset StartedUtc, DateTime NotAfterUtc,
    string Actor, string Status, string Details);

public sealed record PkiRotationResult(
    bool Rotated, string Code, string Thumbprint, DateTime NotAfterUtc, string Message);

internal sealed record PkiLifecyclePersistedState(
    int SchemaVersion, DateTimeOffset UpdatedUtc, string ActiveServerTlsThumbprint,
    IReadOnlyList<PkiRotationHistoryEntry> History);
