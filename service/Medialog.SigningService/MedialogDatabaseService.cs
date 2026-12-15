using System.Data;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.Data.SqlClient;
using Microsoft.AspNetCore.DataProtection;
using Microsoft.Extensions.Options;

namespace Medialog.SigningService;

public sealed record MedialogSnapshot(
    DateTimeOffset FetchedAtUtc,
    IReadOnlyList<Dictionary<string, object?>> Doctors,
    IReadOnlyList<Dictionary<string, object?>> Certificates);

/// <summary>
/// Read-only adapter for the Medialog SQL Server database.
/// Connection secrets are read from a process environment variable or a machine-DPAPI-protected file.
/// </summary>
public sealed class MedialogDatabaseService
{
    private static readonly Regex SafeIdentifier = new(
        @"^[A-Za-z_][A-Za-z0-9_]*$",
        RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private readonly SigningServiceOptions.MedialogDatabaseOptions _options;
    private readonly IDataProtector _identifierProtector;

    public MedialogDatabaseService(
        IOptions<SigningServiceOptions> options,
        IDataProtectionProvider protectionProvider)
    {
        _options = options.Value.MedialogDatabase;
        _identifierProtector = protectionProvider.CreateProtector(
            "Medialog.SigningService.MedicalIdentifiers.v1");
    }

    public async Task<MedialogDatabaseStatus> CheckConnectionAsync(
        CancellationToken cancellationToken)
    {
        if (!_options.Enabled)
            throw new InvalidOperationException("Medialog SQL integration is disabled in SigningService configuration.");

        var server = _options.Server?.Trim() ?? string.Empty;
        var port = _options.Port;
        var database = _options.Database?.Trim() ?? string.Empty;
        var schema = GetSchema();
        var authenticationMode = _options.AuthenticationMode?.Trim() ?? string.Empty;

        using (var tcpTimeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken))
        {
            tcpTimeout.CancelAfter(TimeSpan.FromSeconds(Math.Clamp(_options.ConnectTimeoutSeconds, 5, 60)));
            try
            {
                using var tcpClient = new TcpClient();
                await tcpClient.ConnectAsync(server, port, tcpTimeout.Token);
            }
            catch (SocketException exception)
            {
                return new MedialogDatabaseStatus(
                    Connected: false,
                    TcpReachable: false,
                    Server: server,
                    Port: port,
                    Database: database,
                    Schema: schema,
                    AuthenticationMode: authenticationMode,
                    SqlErrorNumber: null,
                    Diagnostic: $"TCP connection failed ({exception.SocketErrorCode}).");
            }
            catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested)
            {
                return new MedialogDatabaseStatus(
                    Connected: false,
                    TcpReachable: false,
                    Server: server,
                    Port: port,
                    Database: database,
                    Schema: schema,
                    AuthenticationMode: authenticationMode,
                    SqlErrorNumber: null,
                    Diagnostic: "TCP connection timed out.");
            }
        }

        try
        {
            await using var connection = CreateConnection();
            await connection.OpenAsync(cancellationToken);

            await using var command = connection.CreateCommand();
            command.CommandText = $"""
                SELECT TOP (0) [MEDECINS_ID], [SURNAME_IO], [NOM], [PRENOM],
                    [SPECIALISATION], [DATA_ROGDENIQ], [SNILS], [SYS_SNILS],
                    [CRT_ID], [CRT_PROVIDER_CODE], [CRT_ALG_ID], [CRT_STORAGE_CODE]
                FROM [{schema}].[MEDECINS];
                SELECT TOP (0) [crypto_data_id], [certificate], [owner], [date_to],
                    [date_from], [KRN_CREATE_DATE], [KRN_CREATE_USER_ID],
                    [KRN_MODIFY_DATE], [KRN_MODIFY_USER_ID], [KRN_CREATE_DATABASE_ID],
                    [KRN_MODIFY_DATABASE_ID], [KRN_GUID], [doctor_id], [active], [fio]
                FROM [{schema}].[CRYPTO_DATA];
                """;
            command.CommandTimeout = Math.Clamp(_options.CommandTimeoutSeconds, 5, 120);
            await using var reader = await command.ExecuteReaderAsync(cancellationToken);
            if (!await reader.NextResultAsync(cancellationToken))
                throw new InvalidOperationException("The Medialog SQL schema validation query did not return both expected result sets.");

            return new MedialogDatabaseStatus(
                Connected: true,
                TcpReachable: true,
                Server: connection.DataSource,
                Port: port,
                Database: connection.Database,
                Schema: schema,
                AuthenticationMode: authenticationMode,
                SqlErrorNumber: null,
                Diagnostic: "TCP and SQL schema checks passed.");
        }
        catch (SqlException exception)
        {
            return new MedialogDatabaseStatus(
                Connected: false,
                TcpReachable: true,
                Server: server,
                Port: port,
                Database: database,
                Schema: schema,
                AuthenticationMode: authenticationMode,
                SqlErrorNumber: exception.Number,
                Diagnostic: $"TCP is reachable, but SQL connection or schema validation failed (SQL error {exception.Number}).");
        }
    }

    public async Task<MedialogSnapshot> ReadSnapshotAsync(
        CancellationToken cancellationToken)
    {
        await using var connection = CreateConnection();
        await connection.OpenAsync(cancellationToken);

        var schema = GetSchema();
        var timeout = Math.Clamp(_options.CommandTimeoutSeconds, 5, 300);
        var maxRows = Math.Clamp(_options.MaxSnapshotRows, 100, 50000);

        var doctorsSql = $"""
            SELECT TOP (@maxRowsPlusOne)
                [MEDECINS_ID], [SURNAME_IO], [NOM], [PRENOM], [SPECIALISATION],
                [DATA_ROGDENIQ], [SNILS], [SYS_SNILS], [CRT_ID],
                [CRT_PROVIDER_CODE], [CRT_ALG_ID], [CRT_STORAGE_CODE]
            FROM [{schema}].[MEDECINS]
            ORDER BY [MEDECINS_ID];
            """;

        var certificatesSql = $"""
            SELECT TOP (@maxRowsPlusOne)
                [crypto_data_id], [certificate], [owner], [date_to], [date_from],
                [KRN_CREATE_DATE], [KRN_CREATE_USER_ID], [KRN_MODIFY_DATE],
                [KRN_MODIFY_USER_ID], [KRN_CREATE_DATABASE_ID],
                [KRN_MODIFY_DATABASE_ID], [KRN_GUID], [doctor_id], [active], [fio]
            FROM [{schema}].[CRYPTO_DATA]
            ORDER BY [crypto_data_id];
            """;

        var doctors = await ReadRowsAsync(
            connection, doctorsSql, timeout, maxRows,
            reader => new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase)
            {
                ["MEDECINS_ID"] = Value(reader, "MEDECINS_ID"),
                ["SURNAME_IO"] = Value(reader, "SURNAME_IO"),
                ["NOM"] = Value(reader, "NOM"),
                ["PRENOM"] = Value(reader, "PRENOM"),
                ["SPECIALISATION"] = Value(reader, "SPECIALISATION"),
                ["DATA_ROGDENIQ"] = Value(reader, "DATA_ROGDENIQ"),
                ["SNILS_ENCRYPTED"] = ProtectIdentifier(Value(reader, "SNILS")),
                ["SYS_SNILS_ENCRYPTED"] = ProtectIdentifier(Value(reader, "SYS_SNILS")),
                ["CRT_ID"] = Value(reader, "CRT_ID")?.ToString(),
                ["CRT_PROVIDER_CODE"] = Value(reader, "CRT_PROVIDER_CODE")?.ToString(),
                ["CRT_ALG_ID"] = Value(reader, "CRT_ALG_ID")?.ToString(),
                ["CRT_STORAGE_CODE"] = Value(reader, "CRT_STORAGE_CODE")?.ToString(),
                ["SOURCE_UPDATED_AT"] = null
            },
            cancellationToken);

        var certificates = await ReadRowsAsync(
            connection, certificatesSql, timeout, maxRows,
            reader => new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase)
            {
                ["CRYPTO_DATA_ID"] = Value(reader, "crypto_data_id"),
                ["CERTIFICATE"] = Value(reader, "certificate")?.ToString(),
                ["OWNER"] = Value(reader, "owner")?.ToString(),
                ["DATE_TO"] = Value(reader, "date_to"),
                ["DATE_FROM"] = Value(reader, "date_from"),
                ["KRN_CREATE_DATE"] = Value(reader, "KRN_CREATE_DATE"),
                ["KRN_CREATE_USER_ID"] = Value(reader, "KRN_CREATE_USER_ID"),
                ["KRN_MODIFY_DATE"] = Value(reader, "KRN_MODIFY_DATE"),
                ["KRN_MODIFY_USER_ID"] = Value(reader, "KRN_MODIFY_USER_ID"),
                ["KRN_CREATE_DATABASE_ID"] = Value(reader, "KRN_CREATE_DATABASE_ID"),
                ["KRN_MODIFY_DATABASE_ID"] = Value(reader, "KRN_MODIFY_DATABASE_ID"),
                ["KRN_GUID"] = Value(reader, "KRN_GUID")?.ToString(),
                ["DOCTOR_ID"] = Value(reader, "doctor_id"),
                ["ACTIVE"] = Value(reader, "active"),
                ["FIO"] = Value(reader, "fio")?.ToString()
            },
            cancellationToken);

        return new MedialogSnapshot(DateTimeOffset.UtcNow, doctors, certificates);
    }

    private static async Task<List<Dictionary<string, object?>>> ReadRowsAsync(
        SqlConnection connection,
        string sql,
        int timeout,
        int maxRows,
        Func<SqlDataReader, Dictionary<string, object?>> map,
        CancellationToken cancellationToken)
    {
        await using var command = connection.CreateCommand();
        command.CommandText = sql;
        command.CommandTimeout = timeout;
        command.Parameters.Add(new SqlParameter("@maxRowsPlusOne", SqlDbType.Int)
        {
            Value = maxRows + 1
        });

        var rows = new List<Dictionary<string, object?>>();
        await using var reader = await command.ExecuteReaderAsync(
            CommandBehavior.SequentialAccess, cancellationToken);
        while (await reader.ReadAsync(cancellationToken))
        {
            if (rows.Count >= maxRows)
                throw new InvalidOperationException(
                    $"Medialog snapshot exceeds configured MaxSnapshotRows ({maxRows}). No partial snapshot was returned.");
            rows.Add(map(reader));
        }
        return rows;
    }

    private SqlConnection CreateConnection()
    {
        if (!_options.Enabled)
            throw new InvalidOperationException("Medialog SQL integration is disabled in SigningService configuration.");

        var server = _options.Server?.Trim();
        if (string.IsNullOrWhiteSpace(server) ||
            server.Contains(';') || server.Contains(',') || server.Contains('\\'))
            throw new InvalidOperationException("Medialog SQL Server must be a host name or IP address without instance or port suffix.");

        var port = _options.Port;
        if (port is < 1 or > 65535)
            throw new InvalidOperationException("Medialog SQL TCP port must be between 1 and 65535.");

        var database = _options.Database?.Trim();
        if (string.IsNullOrWhiteSpace(database))
            throw new InvalidOperationException("Medialog SQL database name is not configured.");

        var builder = new SqlConnectionStringBuilder
        {
            DataSource = $"tcp:{server},{port}",
            InitialCatalog = database,
            Encrypt = true,
            TrustServerCertificate = false,
            PersistSecurityInfo = false,
            ApplicationIntent = ApplicationIntent.ReadOnly,
            ConnectTimeout = Math.Clamp(_options.ConnectTimeoutSeconds, 5, 60),
            ApplicationName = "Medialog Signing Service"
        };

        var authenticationMode = _options.AuthenticationMode?.Trim();
        if (string.Equals(authenticationMode, "WindowsIntegrated", StringComparison.OrdinalIgnoreCase))
        {
            builder.IntegratedSecurity = true;
        }
        else if (string.Equals(authenticationMode, "SqlServer", StringComparison.OrdinalIgnoreCase))
        {
            var username = _options.Username?.Trim();
            if (string.IsNullOrWhiteSpace(username))
                throw new InvalidOperationException("Medialog SQL username is required for SQL Server authentication.");

            var protectedPath = Environment.ExpandEnvironmentVariables(
                _options.PasswordProtectedFilePath);
            if (!File.Exists(protectedPath))
                throw new InvalidOperationException(
                    "The DPAPI-protected Medialog SQL password file is missing. Run scripts/set-medialog-sql-connection.ps1.");

            byte[]? clearBytes = null;
            try
            {
                var protectedBytes = File.ReadAllBytes(protectedPath);
                clearBytes = ProtectedData.Unprotect(
                    protectedBytes, optionalEntropy: null, DataProtectionScope.LocalMachine);
                var password = Encoding.UTF8.GetString(clearBytes);
                if (string.IsNullOrEmpty(password))
                    throw new InvalidOperationException("The protected Medialog SQL password is empty.");

                builder.UserID = username;
                builder.Password = password;
            }
            catch (CryptographicException)
            {
                throw new InvalidOperationException(
                    "The DPAPI-protected Medialog SQL password file cannot be decrypted by this Windows machine.");
            }
            finally
            {
                if (clearBytes is not null)
                    CryptographicOperations.ZeroMemory(clearBytes);
            }
        }
        else
        {
            throw new InvalidOperationException(
                "Medialog SQL AuthenticationMode must be WindowsIntegrated or SqlServer.");
        }

        return new SqlConnection(builder.ConnectionString);
    }

    private string GetSchema()
    {
        var schema = _options.Schema?.Trim();
        if (string.IsNullOrWhiteSpace(schema) || !SafeIdentifier.IsMatch(schema))
            throw new InvalidOperationException("Medialog SQL schema must be a simple SQL identifier.");
        return schema;
    }

    private string? ProtectIdentifier(object? value)
    {
        var plainText = value?.ToString()?.Trim();
        if (string.IsNullOrEmpty(plainText)) return null;
        return "enc:v1:" + _identifierProtector.Protect(plainText);
    }

    private static object? Value(SqlDataReader reader, string column)
    {
        var ordinal = reader.GetOrdinal(column);
        return reader.IsDBNull(ordinal) ? null : reader.GetValue(ordinal);
    }
}

public sealed record MedialogDatabaseStatus(
    bool Connected,
    bool TcpReachable,
    string Server,
    int Port,
    string Database,
    string Schema,
    string AuthenticationMode,
    int? SqlErrorNumber,
    string Diagnostic);
