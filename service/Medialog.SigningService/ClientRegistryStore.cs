using System.Globalization;
using System.Text.Json;
using Microsoft.Data.Sqlite;
using Microsoft.Extensions.Options;

namespace Medialog.SigningService;

public sealed class ClientRegistryStore
{
    private readonly string _connectionString;

    public ClientRegistryStore(IOptions<SigningServiceOptions> options)
    {
        var configuredPath = Environment.ExpandEnvironmentVariables(
            options.Value.Registry.DatabasePath);
        if (string.IsNullOrWhiteSpace(configuredPath))
            throw new InvalidOperationException("SigningService:Registry:DatabasePath is required.");

        var fullPath = Path.GetFullPath(configuredPath);
        var directory = Path.GetDirectoryName(fullPath);
        if (string.IsNullOrWhiteSpace(directory))
            throw new InvalidOperationException("Client registry database path has no parent directory.");

        Directory.CreateDirectory(directory);
        _connectionString = new SqliteConnectionStringBuilder
        {
            DataSource = fullPath,
            Mode = SqliteOpenMode.ReadWriteCreate,
            Cache = SqliteCacheMode.Shared,
            Pooling = true,
            DefaultTimeout = 30
        }.ToString();
    }

    public async Task InitializeAsync(CancellationToken cancellationToken = default)
    {
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            PRAGMA journal_mode = WAL;

            CREATE TABLE IF NOT EXISTS Clients (
                ClientId TEXT NOT NULL PRIMARY KEY,
                DisplayName TEXT NOT NULL,
                Status TEXT NOT NULL CHECK (Status IN ('Active', 'Suspended', 'Revoked')),
                RolesJson TEXT NOT NULL,
                CreatedUtc TEXT NOT NULL,
                UpdatedUtc TEXT NOT NULL,
                CreatedBy TEXT NOT NULL
            );

            CREATE TABLE IF NOT EXISTS ClientCertificates (
                Thumbprint TEXT NOT NULL PRIMARY KEY COLLATE NOCASE,
                ClientId TEXT NOT NULL,
                SerialNumber TEXT NOT NULL,
                Subject TEXT NOT NULL,
                Issuer TEXT NOT NULL,
                NotBeforeUtc TEXT NOT NULL,
                NotAfterUtc TEXT NOT NULL,
                Status TEXT NOT NULL CHECK (Status IN ('Active', 'Revoked')),
                RegisteredUtc TEXT NOT NULL,
                RevokedUtc TEXT NULL,
                RevocationReason TEXT NULL,
                FOREIGN KEY (ClientId) REFERENCES Clients(ClientId)
            );

            CREATE INDEX IF NOT EXISTS IX_ClientCertificates_ClientId
                ON ClientCertificates(ClientId);
            CREATE INDEX IF NOT EXISTS IX_Clients_Status
                ON Clients(Status);

            CREATE TABLE IF NOT EXISTS RegistryAudit (
                AuditId INTEGER PRIMARY KEY AUTOINCREMENT,
                TimestampUtc TEXT NOT NULL,
                Actor TEXT NOT NULL,
                Action TEXT NOT NULL,
                TargetType TEXT NOT NULL,
                TargetId TEXT NOT NULL,
                DetailsJson TEXT NOT NULL
            );

            CREATE INDEX IF NOT EXISTS IX_RegistryAudit_TimestampUtc
                ON RegistryAudit(TimestampUtc DESC);
            """;
        await command.ExecuteNonQueryAsync(cancellationToken);
    }

    public async Task<IReadOnlyList<ClientRegistryEntry>> ListClientsAsync(
        CancellationToken cancellationToken = default)
    {
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT c.ClientId, c.DisplayName, c.Status, c.RolesJson,
                   c.CreatedUtc, c.UpdatedUtc, c.CreatedBy,
                   (SELECT COUNT(*) FROM ClientCertificates cc WHERE cc.ClientId = c.ClientId)
            FROM Clients c
            ORDER BY c.CreatedUtc DESC;
            """;

        var result = new List<ClientRegistryEntry>();
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        while (await reader.ReadAsync(cancellationToken))
        {
            result.Add(new ClientRegistryEntry(
                reader.GetString(0),
                reader.GetString(1),
                reader.GetString(2),
                DeserializeRoles(reader.GetString(3)),
                ParseTimestamp(reader.GetString(4)),
                ParseTimestamp(reader.GetString(5)),
                reader.GetString(6),
                reader.GetInt32(7)));
        }
        return result;
    }

    public async Task<IReadOnlyList<ClientCertificateEntry>> ListCertificatesAsync(
        string clientId,
        CancellationToken cancellationToken = default)
    {
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                   NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc,
                   RevokedUtc, RevocationReason
            FROM ClientCertificates
            WHERE ClientId = $clientId
            ORDER BY RegisteredUtc DESC;
            """;
        command.Parameters.AddWithValue("$clientId", clientId);

        var result = new List<ClientCertificateEntry>();
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        while (await reader.ReadAsync(cancellationToken))
        {
            result.Add(new ClientCertificateEntry(
                reader.GetString(0), reader.GetString(1), reader.GetString(2),
                reader.GetString(3), reader.GetString(4),
                ParseTimestamp(reader.GetString(5)), ParseTimestamp(reader.GetString(6)),
                reader.GetString(7), ParseTimestamp(reader.GetString(8)),
                reader.IsDBNull(9) ? null : ParseTimestamp(reader.GetString(9)),
                reader.IsDBNull(10) ? null : reader.GetString(10)));
        }
        return result;
    }

    public async Task<ClientCertificateAuthorization?> FindCertificateAsync(
        string thumbprint,
        CancellationToken cancellationToken = default)
    {
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT c.ClientId, c.DisplayName, c.Status, c.RolesJson,
                   cc.Status, cc.NotAfterUtc
            FROM ClientCertificates cc
            INNER JOIN Clients c ON c.ClientId = cc.ClientId
            WHERE cc.Thumbprint = $thumbprint COLLATE NOCASE
            LIMIT 1;
            """;
        command.Parameters.AddWithValue("$thumbprint", thumbprint);

        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        if (!await reader.ReadAsync(cancellationToken))
            return null;

        var clientStatus = reader.GetString(2);
        var certificateStatus = reader.GetString(4);
        var notAfter = ParseTimestamp(reader.GetString(5));
        var active = string.Equals(clientStatus, "Active", StringComparison.Ordinal) &&
                     string.Equals(certificateStatus, "Active", StringComparison.Ordinal) &&
                     notAfter > DateTimeOffset.UtcNow;

        return new ClientCertificateAuthorization(
            reader.GetString(0), reader.GetString(1), clientStatus,
            DeserializeRoles(reader.GetString(3)), certificateStatus, notAfter, active);
    }

    public async Task<ClientRegistryEntry> CreateClientAsync(
        string displayName,
        IReadOnlyCollection<string>? roles,
        string actor,
        CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrWhiteSpace(displayName) || displayName.Trim().Length > 200)
            throw new ArgumentException("DisplayName must contain 1 to 200 characters.", nameof(displayName));

        var normalizedRoles = NormalizeRoles(roles);
        var clientId = Guid.NewGuid().ToString("N");
        var now = DateTimeOffset.UtcNow;
        var timestamp = FormatTimestamp(now);

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        await using (var command = connection.CreateCommand())
        {
            command.Transaction = (SqliteTransaction)transaction;
            command.CommandText = """
                INSERT INTO Clients
                    (ClientId, DisplayName, Status, RolesJson, CreatedUtc, UpdatedUtc, CreatedBy)
                VALUES
                    ($clientId, $displayName, 'Active', $roles, $now, $now, $actor);
                """;
            command.Parameters.AddWithValue("$clientId", clientId);
            command.Parameters.AddWithValue("$displayName", displayName.Trim());
            command.Parameters.AddWithValue("$roles", JsonSerializer.Serialize(normalizedRoles));
            command.Parameters.AddWithValue("$now", timestamp);
            command.Parameters.AddWithValue("$actor", actor);
            await command.ExecuteNonQueryAsync(cancellationToken);
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "CLIENT_CREATED", "Client", clientId,
            new { displayName = displayName.Trim(), roles = normalizedRoles }, cancellationToken);

        await transaction.CommitAsync(cancellationToken);
        return new ClientRegistryEntry(clientId, displayName.Trim(), "Active",
            normalizedRoles, now, now, actor, 0);
    }

    public async Task<bool> UpdateClientStatusAsync(
        string clientId,
        string status,
        string actor,
        CancellationToken cancellationToken = default)
    {
        if (status is not ("Active" or "Suspended" or "Revoked"))
            throw new ArgumentException("Status must be Active, Suspended or Revoked.", nameof(status));

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);
        var now = DateTimeOffset.UtcNow;

        await using var command = connection.CreateCommand();
        command.Transaction = (SqliteTransaction)transaction;
        command.CommandText = """
            UPDATE Clients SET Status = $status, UpdatedUtc = $now
            WHERE ClientId = $clientId AND Status <> 'Revoked';
            """;
        command.Parameters.AddWithValue("$status", status);
        command.Parameters.AddWithValue("$now", FormatTimestamp(now));
        command.Parameters.AddWithValue("$clientId", clientId);
        var changed = await command.ExecuteNonQueryAsync(cancellationToken);

        if (changed == 1)
        {
            await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
                "CLIENT_STATUS_CHANGED", "Client", clientId, new { status }, cancellationToken);
        }

        await transaction.CommitAsync(cancellationToken);
        return changed == 1;
    }

    public async Task<bool> UpdateClientRolesAsync(
        string clientId,
        IReadOnlyCollection<string>? roles,
        string actor,
        CancellationToken cancellationToken = default)
    {
        var normalizedRoles = NormalizeRoles(roles);
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);
        var now = DateTimeOffset.UtcNow;

        await using var command = connection.CreateCommand();
        command.Transaction = (SqliteTransaction)transaction;
        command.CommandText = """
            UPDATE Clients SET RolesJson = $roles, UpdatedUtc = $now
            WHERE ClientId = $clientId AND Status <> 'Revoked';
            """;
        command.Parameters.AddWithValue("$roles", JsonSerializer.Serialize(normalizedRoles));
        command.Parameters.AddWithValue("$now", FormatTimestamp(now));
        command.Parameters.AddWithValue("$clientId", clientId);
        var changed = await command.ExecuteNonQueryAsync(cancellationToken);

        if (changed == 1)
        {
            await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
                "CLIENT_ROLES_CHANGED", "Client", clientId,
                new { roles = normalizedRoles }, cancellationToken);
        }

        await transaction.CommitAsync(cancellationToken);
        return changed == 1;
    }

    public async Task<IReadOnlyList<RegistryAuditEntry>> ListAuditAsync(
        int limit = 100,
        CancellationToken cancellationToken = default)
    {
        var boundedLimit = Math.Clamp(limit, 1, 500);
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT AuditId, TimestampUtc, Actor, Action, TargetType, TargetId, DetailsJson
            FROM RegistryAudit
            ORDER BY AuditId DESC
            LIMIT $limit;
            """;
        command.Parameters.AddWithValue("$limit", boundedLimit);

        var result = new List<RegistryAuditEntry>();
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        while (await reader.ReadAsync(cancellationToken))
        {
            result.Add(new RegistryAuditEntry(
                reader.GetInt64(0), ParseTimestamp(reader.GetString(1)),
                reader.GetString(2), reader.GetString(3), reader.GetString(4),
                reader.GetString(5), reader.GetString(6)));
        }
        return result;
    }

    private async Task<SqliteConnection> OpenConnectionAsync(CancellationToken cancellationToken)
    {
        var connection = new SqliteConnection(_connectionString);
        await connection.OpenAsync(cancellationToken);
        await using var pragma = connection.CreateCommand();
        pragma.CommandText = "PRAGMA foreign_keys = ON; PRAGMA synchronous = FULL;";
        await pragma.ExecuteNonQueryAsync(cancellationToken);
        return connection;
    }

    private static async Task InsertAuditAsync(
        SqliteConnection connection,
        SqliteTransaction transaction,
        DateTimeOffset timestamp,
        string actor,
        string action,
        string targetType,
        string targetId,
        object details,
        CancellationToken cancellationToken)
    {
        await using var command = connection.CreateCommand();
        command.Transaction = transaction;
        command.CommandText = """
            INSERT INTO RegistryAudit
                (TimestampUtc, Actor, Action, TargetType, TargetId, DetailsJson)
            VALUES
                ($timestamp, $actor, $action, $targetType, $targetId, $details);
            """;
        command.Parameters.AddWithValue("$timestamp", FormatTimestamp(timestamp));
        command.Parameters.AddWithValue("$actor", actor);
        command.Parameters.AddWithValue("$action", action);
        command.Parameters.AddWithValue("$targetType", targetType);
        command.Parameters.AddWithValue("$targetId", targetId);
        command.Parameters.AddWithValue("$details", JsonSerializer.Serialize(details));
        await command.ExecuteNonQueryAsync(cancellationToken);
    }

    private static string[] NormalizeRoles(IReadOnlyCollection<string>? roles)
    {
        IEnumerable<string> requested = roles is { Count: > 0 } ? roles : new[] { "Client" };
        var allowed = new HashSet<string>(["Client", "SigningOperator", "Admin"], StringComparer.Ordinal);
        var normalized = requested
            .Where(role => !string.IsNullOrWhiteSpace(role))
            .Select(role => role.Trim())
            .Distinct(StringComparer.Ordinal)
            .ToArray();

        if (normalized.Length == 0 || normalized.Any(role => !allowed.Contains(role)))
            throw new ArgumentException("Roles must contain Client, SigningOperator and/or Admin only.", nameof(roles));

        return normalized;
    }

    private static string[] DeserializeRoles(string json) =>
        JsonSerializer.Deserialize<string[]>(json) ?? ["Client"];

    private static string FormatTimestamp(DateTimeOffset value) =>
        value.ToUniversalTime().ToString("O", CultureInfo.InvariantCulture);

    private static DateTimeOffset ParseTimestamp(string value) =>
        DateTimeOffset.Parse(value, CultureInfo.InvariantCulture, DateTimeStyles.None);
}

public sealed record ClientRegistryEntry(
    string ClientId,
    string DisplayName,
    string Status,
    string[] Roles,
    DateTimeOffset CreatedUtc,
    DateTimeOffset UpdatedUtc,
    string CreatedBy,
    int CertificateCount);

public sealed record ClientCertificateEntry(
    string Thumbprint,
    string ClientId,
    string SerialNumber,
    string Subject,
    string Issuer,
    DateTimeOffset NotBeforeUtc,
    DateTimeOffset NotAfterUtc,
    string Status,
    DateTimeOffset RegisteredUtc,
    DateTimeOffset? RevokedUtc,
    string? RevocationReason);

public sealed record ClientCertificateAuthorization(
    string ClientId,
    string DisplayName,
    string ClientStatus,
    string[] Roles,
    string CertificateStatus,
    DateTimeOffset NotAfterUtc,
    bool IsActive);

public sealed record RegistryAuditEntry(
    long AuditId,
    DateTimeOffset TimestampUtc,
    string Actor,
    string Action,
    string TargetType,
    string TargetId,
    string DetailsJson);

public sealed record CreateClientRequest(string DisplayName, string[]? Roles);
public sealed record UpdateClientStatusRequest(string Status);
public sealed record UpdateClientRolesRequest(string[]? Roles);
