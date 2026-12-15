using System.Data;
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
        await using var connection = CreateConnection();
        await connection.OpenAsync(cancellationToken);
        var schema = GetSchema();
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
            Server: connection.DataSource,
            Database: connection.Database,
            Schema: schema);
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

        var variableName = _options.ConnectionStringEnvironmentVariable?.Trim();
        if (string.IsNullOrWhiteSpace(variableName) ||
            !Regex.IsMatch(variableName, @"^[A-Za-z_][A-Za-z0-9_]*$"))
            throw new InvalidOperationException("Medialog SQL connection environment variable name is invalid.");

        string? connectionString = null;
        var protectedPath = Environment.ExpandEnvironmentVariables(
            _options.ConnectionStringProtectedFilePath);
        if (File.Exists(protectedPath))
        {
            byte[]? clearBytes = null;
            try
            {
                var protectedBytes = File.ReadAllBytes(protectedPath);
                clearBytes = ProtectedData.Unprotect(
                    protectedBytes, optionalEntropy: null, DataProtectionScope.LocalMachine);
                connectionString = Encoding.UTF8.GetString(clearBytes);
            }
            catch (CryptographicException)
            {
                throw new InvalidOperationException(
                    "The DPAPI-protected Medialog SQL connection file cannot be decrypted by this Windows machine.");
            }
            finally
            {
                if (clearBytes is not null)
                    CryptographicOperations.ZeroMemory(clearBytes);
            }
        }

        // Environment variable is a fallback intended primarily for Integrated Security.
        // A provisioned DPAPI file always takes precedence for SQL Authentication.
        if (string.IsNullOrWhiteSpace(connectionString))
            connectionString = Environment.GetEnvironmentVariable(variableName);
        if (string.IsNullOrWhiteSpace(connectionString))
            throw new InvalidOperationException(
                $"Medialog SQL connection is not configured. Set '{variableName}' or provision the DPAPI-protected connection file.");

        var builder = new SqlConnectionStringBuilder(connectionString)
        {
            Encrypt = true,
            TrustServerCertificate = false,
            PersistSecurityInfo = false,
            ApplicationIntent = ApplicationIntent.ReadOnly,
            ConnectTimeout = Math.Clamp(_options.ConnectTimeoutSeconds, 5, 60)
        };

        if (builder.InitialCatalog.Length == 0)
            throw new InvalidOperationException("Medialog SQL connection string must specify Initial Catalog.");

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
    string Server,
    string Database,
    string Schema);
