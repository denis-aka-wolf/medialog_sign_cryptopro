using System.Text.Json;

namespace Medialog.SigningService;

public sealed class DailyJsonLog
{
    private readonly IConfiguration _configuration;
    private readonly ILogger<DailyJsonLog> _logger;
    private readonly SemaphoreSlim _gate = new(1, 1);
    private volatile bool _interactionEnabled;

    public DailyJsonLog(IConfiguration configuration, ILogger<DailyJsonLog> logger)
    {
        _configuration = configuration;
        _logger = logger;
        _interactionEnabled = configuration.GetValue<bool>(
            $"{SigningServiceOptions.SectionName}:Logging:InteractionEnabled");
    }

    public bool InteractionEnabled => _interactionEnabled;

    public void SetInteractionEnabled(bool enabled) => _interactionEnabled = enabled;

    public Task ErrorAsync(
        string eventName,
        string message,
        string? operationId = null,
        string? clientId = null,
        CancellationToken cancellationToken = default)
    {
        return WriteAsync("errors", "errors.jsonl", new
        {
            timestamp = DateTimeOffset.Now,
            level = "Error",
            eventName,
            message,
            operationId,
            clientId
        }, cancellationToken);
    }

    public Task ServiceAsync(
        string eventName,
        object details,
        CancellationToken cancellationToken = default)
    {
        return WriteAsync("service", "service.jsonl", new
        {
            timestamp = DateTimeOffset.Now,
            level = "Information",
            eventName,
            details
        }, cancellationToken);
    }

    public Task InteractionAsync(
        string method,
        string path,
        int statusCode,
        long elapsedMilliseconds,
        string? clientId,
        CancellationToken cancellationToken = default)
    {
        if (!_interactionEnabled) return Task.CompletedTask;

        return WriteAsync("interactions", "interactions.jsonl", new
        {
            timestamp = DateTimeOffset.Now,
            method,
            path,
            statusCode,
            elapsedMilliseconds,
            clientId
        }, cancellationToken);
    }

    public async Task<string> ReadAsync(
        string category,
        DateOnly date,
        int maxBytes,
        CancellationToken cancellationToken = default)
    {
        if (category is not ("errors" or "interactions" or "service"))
            throw new ArgumentOutOfRangeException(nameof(category));

        var fileName = category switch
        {
            "errors" => "errors.jsonl",
            "interactions" => "interactions.jsonl",
            _ => "service.jsonl"
        };

        var path = BuildPath(category, fileName, date);
        if (!File.Exists(path)) return "";

        var info = new FileInfo(path);
        if (info.Length > maxBytes)
            throw new InvalidOperationException($"Log file exceeds the configured read limit of {maxBytes} bytes.");

        return await File.ReadAllTextAsync(path, cancellationToken);
    }

    private async Task WriteAsync(
        string category,
        string fileName,
        object entry,
        CancellationToken cancellationToken)
    {
        var now = DateTime.Now;
        var path = BuildPath(category, fileName, DateOnly.FromDateTime(now));
        var directory = Path.GetDirectoryName(path)!;

        var acquired = false;
        try
        {
            await _gate.WaitAsync(cancellationToken);
            acquired = true;
            Directory.CreateDirectory(directory);
            var json = JsonSerializer.Serialize(entry) + Environment.NewLine;
            await File.AppendAllTextAsync(path, json, cancellationToken);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            _logger.LogError(ex, "Unable to write {Category} log entry {EventName}", category,
                entry.GetType().GetProperty("eventName")?.GetValue(entry));
            if (category != "errors")
            {
                try
                {
                    var errorPath = BuildPath("errors", "errors.jsonl", DateOnly.FromDateTime(now));
                    Directory.CreateDirectory(Path.GetDirectoryName(errorPath)!);
                    await File.AppendAllTextAsync(errorPath, JsonSerializer.Serialize(new
                    {
                        timestamp = DateTimeOffset.Now,
                        level = "Critical",
                        eventName = "LOG_WRITE_FAILED",
                        category,
                        exceptionType = ex.GetType().FullName
                    }) + Environment.NewLine, cancellationToken);
                }
                catch
                {
                    _logger.LogCritical("File logging is unavailable. Check service log directory ACL and disk space.");
                }
            }
        }
        finally
        {
            if (acquired) _gate.Release();
        }
    }

    private string BuildPath(string category, string fileName, DateOnly date)
    {
        var configured = _configuration[$"{SigningServiceOptions.SectionName}:Logging:RootPath"];
        var root = string.IsNullOrWhiteSpace(configured)
            ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
                "Medialog", "SigningService", "logs")
            : Environment.ExpandEnvironmentVariables(configured);

        return Path.Combine(root, category, date.Year.ToString("D4"),
            date.Month.ToString("D2"), date.Day.ToString("D2"), fileName);
    }
}
