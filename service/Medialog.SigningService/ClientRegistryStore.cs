using System.Security.Cryptography;
using System.Globalization;
using System.Text.Json;
using Microsoft.Data.Sqlite;
using Microsoft.Extensions.Options;

namespace Medialog.SigningService;

public sealed class ClientRegistryStore
{
    private readonly string _connectionString;
    private readonly string _backupDirectory;

    public ClientRegistryStore(IOptions<SigningServiceOptions> options)
    {
        var configuredPath = Environment.ExpandEnvironmentVariables(
            options.Value.Registry.DatabasePath);
        if (string.IsNullOrWhiteSpace(configuredPath))
            throw new InvalidOperationException("SigningService:Registry:DatabasePath is required.");

        var fullPath = Path.GetFullPath(configuredPath);
        var configuredBackupDirectory = Environment.ExpandEnvironmentVariables(
            options.Value.Registry.BackupDirectoryPath);
        _backupDirectory = Path.GetFullPath(string.IsNullOrWhiteSpace(configuredBackupDirectory)
            ? Path.Combine(Path.GetDirectoryName(fullPath)!, "backups")
            : configuredBackupDirectory);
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

            CREATE TABLE IF NOT EXISTS EnrollmentInvitations (
                TokenHash TEXT NOT NULL PRIMARY KEY,
                ClientId TEXT NOT NULL,
                CreatedUtc TEXT NOT NULL,
                ExpiresUtc TEXT NOT NULL,
                CreatedBy TEXT NOT NULL,
                ConsumedUtc TEXT NULL,
                RevokedUtc TEXT NULL,
                FOREIGN KEY (ClientId) REFERENCES Clients(ClientId)
            );

            CREATE INDEX IF NOT EXISTS IX_EnrollmentInvitations_ClientId
                ON EnrollmentInvitations(ClientId);

            CREATE TABLE IF NOT EXISTS EnrollmentArtifacts (
                TokenHash TEXT NOT NULL PRIMARY KEY,
                ClientId TEXT NOT NULL,
                PasswordHash TEXT NOT NULL,
                CertificateDer BLOB NOT NULL,
                EncryptedPfx BLOB NOT NULL,
                EncryptedKey BLOB NOT NULL,
                Nonce BLOB NOT NULL,
                Tag BLOB NOT NULL,
                Thumbprint TEXT NOT NULL,
                SerialNumber TEXT NOT NULL,
                Subject TEXT NOT NULL,
                Issuer TEXT NOT NULL,
                NotBeforeUtc TEXT NOT NULL,
                NotAfterUtc TEXT NOT NULL,
                CreatedUtc TEXT NOT NULL,
                FOREIGN KEY (ClientId) REFERENCES Clients(ClientId)
            );

            CREATE TABLE IF NOT EXISTS FirstAdminBootstrap (
                BootstrapId INTEGER NOT NULL PRIMARY KEY CHECK (BootstrapId = 1),
                TokenHash TEXT NOT NULL,
                RequestId TEXT NOT NULL,
                CsrSha256 TEXT NOT NULL,
                ClientId TEXT NOT NULL,
                CertificateDer BLOB NOT NULL,
                CreatedUtc TEXT NOT NULL
            );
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

    /// <summary>
    /// Registers certificate metadata only after the enrollment flow has issued and validated
    /// the certificate. This method does not issue certificates or accept private key material.
    /// </summary>
    public async Task RegisterIssuedCertificateAsync(
        string clientId,
        string thumbprint,
        string serialNumber,
        string subject,
        string issuer,
        DateTimeOffset notBeforeUtc,
        DateTimeOffset notAfterUtc,
        string actor,
        CancellationToken cancellationToken = default)
    {
        var normalizedThumbprint = NormalizeThumbprint(thumbprint);
        if (string.IsNullOrWhiteSpace(clientId))
            throw new ArgumentException("ClientId is required.", nameof(clientId));
        if (string.IsNullOrWhiteSpace(serialNumber) || string.IsNullOrWhiteSpace(subject) ||
            string.IsNullOrWhiteSpace(issuer))
            throw new ArgumentException("Certificate serial number, subject and issuer are required.");
        if (notAfterUtc <= notBeforeUtc)
            throw new ArgumentException("Certificate NotAfter must be later than NotBefore.");

        var now = DateTimeOffset.UtcNow;
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        await using (var clientCommand = connection.CreateCommand())
        {
            clientCommand.Transaction = (SqliteTransaction)transaction;
            clientCommand.CommandText = "SELECT Status FROM Clients WHERE ClientId = $clientId LIMIT 1;";
            clientCommand.Parameters.AddWithValue("$clientId", clientId);
            var status = (string?)await clientCommand.ExecuteScalarAsync(cancellationToken);
            if (status is null)
                throw new InvalidOperationException("Client does not exist.");
            if (status != "Active")
                throw new InvalidOperationException("Certificates can only be registered for an Active client.");
        }

        await using (var command = connection.CreateCommand())
        {
            command.Transaction = (SqliteTransaction)transaction;
            command.CommandText = """
                INSERT INTO ClientCertificates
                    (Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc)
                VALUES
                    ($thumbprint, $clientId, $serialNumber, $subject, $issuer,
                     $notBefore, $notAfter, 'Active', $registered);
                """;
            command.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
            command.Parameters.AddWithValue("$clientId", clientId);
            command.Parameters.AddWithValue("$serialNumber", serialNumber.Trim());
            command.Parameters.AddWithValue("$subject", subject.Trim());
            command.Parameters.AddWithValue("$issuer", issuer.Trim());
            command.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            command.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            command.Parameters.AddWithValue("$registered", FormatTimestamp(now));
            await command.ExecuteNonQueryAsync(cancellationToken);
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "CLIENT_CERTIFICATE_REGISTERED", "Certificate", normalizedThumbprint,
            new { clientId, serialNumber, subject, issuer, notBeforeUtc, notAfterUtc },
            cancellationToken);

        await transaction.CommitAsync(cancellationToken);
    }

    public async Task<bool> RevokeClientCertificateAsync(
        string thumbprint,
        string reason,
        string actor,
        CancellationToken cancellationToken = default)
    {
        var normalizedThumbprint = NormalizeThumbprint(thumbprint);
        if (string.IsNullOrWhiteSpace(reason) || reason.Trim().Length > 500)
            throw new ArgumentException("Revocation reason must contain 1 to 500 characters.", nameof(reason));

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);
        var now = DateTimeOffset.UtcNow;

        await EnsureActiveAdministratorCertificateRemainsAsync(
            connection, (SqliteTransaction)transaction, normalizedThumbprint, cancellationToken);

        await using var command = connection.CreateCommand();
        command.Transaction = (SqliteTransaction)transaction;
        command.CommandText = """
            UPDATE ClientCertificates
            SET Status = 'Revoked', RevokedUtc = $now, RevocationReason = $reason
            WHERE Thumbprint = $thumbprint COLLATE NOCASE AND Status = 'Active';
            """;
        command.Parameters.AddWithValue("$now", FormatTimestamp(now));
        command.Parameters.AddWithValue("$reason", reason.Trim());
        command.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
        var changed = await command.ExecuteNonQueryAsync(cancellationToken);

        if (changed == 1)
        {
            await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
                "CLIENT_CERTIFICATE_REVOKED", "Certificate", normalizedThumbprint,
                new { reason = reason.Trim() }, cancellationToken);
        }

        await transaction.CommitAsync(cancellationToken);
        return changed == 1;
    }

    public async Task<EnrollmentInvitationResult?> CreateEnrollmentInvitationAsync(
        string clientId,
        string actor,
        int lifetimeMinutes = 15,
        CancellationToken cancellationToken = default)
    {
        if (lifetimeMinutes is < 5 or > 60)
            throw new ArgumentOutOfRangeException(nameof(lifetimeMinutes), "Invitation lifetime must be 5..60 minutes.");

        var token = Convert.ToBase64String(RandomNumberGenerator.GetBytes(32))
            .TrimEnd('=').Replace('+', '-').Replace('/', '_');
        var tokenHash = Convert.ToHexString(SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(token)));
        var now = DateTimeOffset.UtcNow;
        var expires = now.AddMinutes(lifetimeMinutes);

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        await using (var clientCommand = connection.CreateCommand())
        {
            clientCommand.Transaction = (SqliteTransaction)transaction;
            clientCommand.CommandText = "SELECT Status FROM Clients WHERE ClientId = $clientId LIMIT 1;";
            clientCommand.Parameters.AddWithValue("$clientId", clientId);
            var status = (string?)await clientCommand.ExecuteScalarAsync(cancellationToken);
            if (status is null)
                return null;
            if (status != "Active")
                throw new InvalidOperationException("Enrollment invitations can only be created for Active clients.");
        }

        await using (var revokePrevious = connection.CreateCommand())
        {
            revokePrevious.Transaction = (SqliteTransaction)transaction;
            revokePrevious.CommandText = """
                UPDATE EnrollmentInvitations SET RevokedUtc = $now
                WHERE ClientId = $clientId AND ConsumedUtc IS NULL AND RevokedUtc IS NULL;
                """;
            revokePrevious.Parameters.AddWithValue("$now", FormatTimestamp(now));
            revokePrevious.Parameters.AddWithValue("$clientId", clientId);
            await revokePrevious.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var insert = connection.CreateCommand())
        {
            insert.Transaction = (SqliteTransaction)transaction;
            insert.CommandText = """
                INSERT INTO EnrollmentInvitations
                    (TokenHash, ClientId, CreatedUtc, ExpiresUtc, CreatedBy)
                VALUES ($hash, $clientId, $created, $expires, $actor);
                """;
            insert.Parameters.AddWithValue("$hash", tokenHash);
            insert.Parameters.AddWithValue("$clientId", clientId);
            insert.Parameters.AddWithValue("$created", FormatTimestamp(now));
            insert.Parameters.AddWithValue("$expires", FormatTimestamp(expires));
            insert.Parameters.AddWithValue("$actor", actor);
            await insert.ExecuteNonQueryAsync(cancellationToken);
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "CLIENT_ENROLLMENT_INVITATION_CREATED", "Client", clientId,
            new { expiresUtc = expires, lifetimeMinutes }, cancellationToken);
        await transaction.CommitAsync(cancellationToken);

        return new EnrollmentInvitationResult(token, clientId, expires);
    }

    public async Task<string?> FindEnrollmentClientIdAsync(
        string invitationToken,
        CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrWhiteSpace(invitationToken) || invitationToken.Length > 128)
            return null;

        var tokenHash = Convert.ToHexString(SHA256.HashData(
            System.Text.Encoding.UTF8.GetBytes(invitationToken)));
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT i.ClientId
            FROM EnrollmentInvitations i
            INNER JOIN Clients c ON c.ClientId = i.ClientId
            WHERE i.TokenHash = $hash
              AND i.ConsumedUtc IS NULL
              AND i.RevokedUtc IS NULL
              AND i.ExpiresUtc > $now
              AND c.Status = 'Active'
            LIMIT 1;
            """;
        command.Parameters.AddWithValue("$hash", tokenHash);
        command.Parameters.AddWithValue("$now", FormatTimestamp(DateTimeOffset.UtcNow));
        return (string?)await command.ExecuteScalarAsync(cancellationToken);
    }

    /// <summary>
    /// Atomically consumes a one-time invitation, registers the issued public certificate,
    /// and writes the audit event. The raw invitation token is never persisted.
    /// </summary>
    public async Task<bool> CompleteEnrollmentAsync(
        string invitationToken,
        string thumbprint,
        string serialNumber,
        string subject,
        string issuer,
        DateTimeOffset notBeforeUtc,
        DateTimeOffset notAfterUtc,
        CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrWhiteSpace(invitationToken) || invitationToken.Length > 128)
            return false;

        var normalizedThumbprint = NormalizeThumbprint(thumbprint);
        if (string.IsNullOrWhiteSpace(serialNumber) || string.IsNullOrWhiteSpace(subject) ||
            string.IsNullOrWhiteSpace(issuer) || notAfterUtc <= notBeforeUtc)
            throw new ArgumentException("Issued certificate metadata is invalid.");

        var tokenHash = Convert.ToHexString(SHA256.HashData(
            System.Text.Encoding.UTF8.GetBytes(invitationToken)));
        var now = DateTimeOffset.UtcNow;

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        string clientId;
        string createdBy;
        await using (var lookup = connection.CreateCommand())
        {
            lookup.Transaction = (SqliteTransaction)transaction;
            lookup.CommandText = """
                SELECT i.ClientId, i.CreatedBy, i.ExpiresUtc, c.Status
                FROM EnrollmentInvitations i
                INNER JOIN Clients c ON c.ClientId = i.ClientId
                WHERE i.TokenHash = $hash
                  AND i.ConsumedUtc IS NULL
                  AND i.RevokedUtc IS NULL
                LIMIT 1;
                """;
            lookup.Parameters.AddWithValue("$hash", tokenHash);
            await using var reader = await lookup.ExecuteReaderAsync(cancellationToken);
            if (!await reader.ReadAsync(cancellationToken))
                return false;
            clientId = reader.GetString(0);
            createdBy = reader.GetString(1);
            var expires = ParseTimestamp(reader.GetString(2));
            var status = reader.GetString(3);
            if (expires <= now || status != "Active")
                return false;
        }

        await using (var insert = connection.CreateCommand())
        {
            insert.Transaction = (SqliteTransaction)transaction;
            insert.CommandText = """
                INSERT INTO ClientCertificates
                    (Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc)
                VALUES
                    ($thumbprint, $clientId, $serialNumber, $subject, $issuer,
                     $notBefore, $notAfter, 'Active', $registered);
                """;
            insert.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
            insert.Parameters.AddWithValue("$clientId", clientId);
            insert.Parameters.AddWithValue("$serialNumber", serialNumber.Trim());
            insert.Parameters.AddWithValue("$subject", subject.Trim());
            insert.Parameters.AddWithValue("$issuer", issuer.Trim());
            insert.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            insert.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            insert.Parameters.AddWithValue("$registered", FormatTimestamp(now));
            await insert.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var consume = connection.CreateCommand())
        {
            consume.Transaction = (SqliteTransaction)transaction;
            consume.CommandText = """
                UPDATE EnrollmentInvitations SET ConsumedUtc = $now
                WHERE TokenHash = $hash AND ConsumedUtc IS NULL AND RevokedUtc IS NULL;
                """;
            consume.Parameters.AddWithValue("$now", FormatTimestamp(now));
            consume.Parameters.AddWithValue("$hash", tokenHash);
            if (await consume.ExecuteNonQueryAsync(cancellationToken) != 1)
                throw new InvalidOperationException("Enrollment invitation was consumed concurrently.");
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, $"client:{clientId}",
            "CLIENT_CERTIFICATE_ENROLLED", "Certificate", normalizedThumbprint,
            new { clientId, serialNumber, subject, issuer, invitationCreatedBy = createdBy, invitationConsumed = true },
            cancellationToken);
        await transaction.CommitAsync(cancellationToken);
        return true;
    }

    /// <summary>
    /// Returns a previously completed server-generated enrollment artifact. The PFX is
    /// encrypted at rest with an AES key wrapped by the Issuing CA public key.
    /// </summary>
    public async Task<ServerEnrollmentArtifact?> FindServerEnrollmentArtifactAsync(
        string invitationToken,
        string pfxPassword,
        CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrWhiteSpace(invitationToken) || invitationToken.Length > 128 ||
            string.IsNullOrWhiteSpace(pfxPassword))
            return null;

        var tokenHash = Convert.ToHexString(SHA256.HashData(
            System.Text.Encoding.UTF8.GetBytes(invitationToken)));
        var suppliedPasswordHash = Convert.ToHexString(SHA256.HashData(
            System.Text.Encoding.UTF8.GetBytes(pfxPassword)));

        await using var connection = await OpenConnectionAsync(cancellationToken);
        var now = DateTimeOffset.UtcNow;
        await using (var cleanup = connection.CreateCommand())
        {
            cleanup.CommandText = """
                DELETE FROM EnrollmentArtifacts
                WHERE CreatedUtc <= $recoveryCutoff;
                """;
            cleanup.Parameters.AddWithValue("$recoveryCutoff", FormatTimestamp(now.AddDays(-30)));
            await cleanup.ExecuteNonQueryAsync(cancellationToken);
        }

        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT a.ClientId, a.PasswordHash, a.CertificateDer, a.EncryptedPfx, a.EncryptedKey,
                   a.Nonce, a.Tag, a.Thumbprint, a.SerialNumber, a.Subject, a.Issuer,
                   a.NotBeforeUtc, a.NotAfterUtc
            FROM EnrollmentArtifacts a
            INNER JOIN Clients c ON c.ClientId = a.ClientId
            INNER JOIN ClientCertificates cc ON cc.Thumbprint = a.Thumbprint
            WHERE a.TokenHash = $hash
              AND c.Status = 'Active'
              AND cc.Status = 'Active'
              AND cc.NotAfterUtc > $now
            LIMIT 1;
            """;
        command.Parameters.AddWithValue("$hash", tokenHash);
        command.Parameters.AddWithValue("$now", FormatTimestamp(now));
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        if (!await reader.ReadAsync(cancellationToken))
            return null;

        var storedPasswordHash = reader.GetString(1);
        var suppliedBytes = Convert.FromHexString(suppliedPasswordHash);
        var storedBytes = Convert.FromHexString(storedPasswordHash);
        if (!CryptographicOperations.FixedTimeEquals(suppliedBytes, storedBytes))
            throw new InvalidOperationException("The enrollment retry does not match the original PFX password.");

        return new ServerEnrollmentArtifact(
            reader.GetString(0),
            (byte[])reader["CertificateDer"],
            (byte[])reader["EncryptedPfx"],
            (byte[])reader["EncryptedKey"],
            (byte[])reader["Nonce"],
            (byte[])reader["Tag"],
            reader.GetString(7),
            reader.GetString(8),
            reader.GetString(9),
            reader.GetString(10),
            ParseTimestamp(reader.GetString(11)),
            ParseTimestamp(reader.GetString(12)));
    }

    /// <summary>
    /// Atomically registers a server-generated client certificate, stores its encrypted
    /// recovery artifact, and consumes the invitation. A lost HTTP response can be retried
    /// with the same invitation token and PFX password.
    /// </summary>
    public async Task<bool> CompleteServerEnrollmentAsync(
        string invitationToken,
        string pfxPassword,
        string thumbprint,
        string serialNumber,
        string subject,
        string issuer,
        DateTimeOffset notBeforeUtc,
        DateTimeOffset notAfterUtc,
        byte[] certificateDer,
        byte[] encryptedPfx,
        byte[] encryptedKey,
        byte[] nonce,
        byte[] tag,
        CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrWhiteSpace(invitationToken) || invitationToken.Length > 128 ||
            string.IsNullOrWhiteSpace(pfxPassword))
            return false;
        if (certificateDer.Length == 0 || encryptedPfx.Length == 0 ||
            encryptedKey.Length == 0 || nonce.Length != 12 || tag.Length != 16)
            throw new ArgumentException("Encrypted enrollment artifact is invalid.");

        var normalizedThumbprint = NormalizeThumbprint(thumbprint);
        if (normalizedThumbprint.Length != 40 || normalizedThumbprint.Any(value => !Uri.IsHexDigit(value)) ||
            string.IsNullOrWhiteSpace(serialNumber) || string.IsNullOrWhiteSpace(subject) ||
            string.IsNullOrWhiteSpace(issuer) || notAfterUtc <= notBeforeUtc)
            throw new ArgumentException("Server-generated certificate metadata is invalid.");

        var tokenHash = Convert.ToHexString(SHA256.HashData(
            System.Text.Encoding.UTF8.GetBytes(invitationToken)));
        var passwordHash = Convert.ToHexString(SHA256.HashData(
            System.Text.Encoding.UTF8.GetBytes(pfxPassword)));
        var now = DateTimeOffset.UtcNow;

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        string clientId;
        string createdBy;
        await using (var lookup = connection.CreateCommand())
        {
            lookup.Transaction = (SqliteTransaction)transaction;
            lookup.CommandText = """
                SELECT i.ClientId, i.CreatedBy, i.ExpiresUtc, c.Status
                FROM EnrollmentInvitations i
                INNER JOIN Clients c ON c.ClientId = i.ClientId
                WHERE i.TokenHash = $hash
                  AND i.ConsumedUtc IS NULL
                  AND i.RevokedUtc IS NULL
                LIMIT 1;
                """;
            lookup.Parameters.AddWithValue("$hash", tokenHash);
            await using var reader = await lookup.ExecuteReaderAsync(cancellationToken);
            if (!await reader.ReadAsync(cancellationToken))
                return false;
            clientId = reader.GetString(0);
            createdBy = reader.GetString(1);
            if (ParseTimestamp(reader.GetString(2)) <= now || reader.GetString(3) != "Active")
                return false;
        }

        await using (var insertCertificate = connection.CreateCommand())
        {
            insertCertificate.Transaction = (SqliteTransaction)transaction;
            insertCertificate.CommandText = """
                INSERT INTO ClientCertificates
                    (Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc)
                VALUES
                    ($thumbprint, $clientId, $serial, $subject, $issuer,
                     $notBefore, $notAfter, 'Active', $registered);
                """;
            insertCertificate.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
            insertCertificate.Parameters.AddWithValue("$clientId", clientId);
            insertCertificate.Parameters.AddWithValue("$serial", serialNumber.Trim());
            insertCertificate.Parameters.AddWithValue("$subject", subject.Trim());
            insertCertificate.Parameters.AddWithValue("$issuer", issuer.Trim());
            insertCertificate.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            insertCertificate.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            insertCertificate.Parameters.AddWithValue("$registered", FormatTimestamp(now));
            await insertCertificate.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var insertArtifact = connection.CreateCommand())
        {
            insertArtifact.Transaction = (SqliteTransaction)transaction;
            insertArtifact.CommandText = """
                INSERT INTO EnrollmentArtifacts
                    (TokenHash, ClientId, PasswordHash, CertificateDer, EncryptedPfx,
                     EncryptedKey, Nonce, Tag, Thumbprint, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, CreatedUtc)
                VALUES
                    ($hash, $clientId, $passwordHash, $certificateDer, $encryptedPfx,
                     $encryptedKey, $nonce, $tag, $thumbprint, $serial, $subject, $issuer,
                     $notBefore, $notAfter, $created);
                """;
            insertArtifact.Parameters.AddWithValue("$hash", tokenHash);
            insertArtifact.Parameters.AddWithValue("$clientId", clientId);
            insertArtifact.Parameters.AddWithValue("$passwordHash", passwordHash);
            insertArtifact.Parameters.AddWithValue("$certificateDer", certificateDer);
            insertArtifact.Parameters.AddWithValue("$encryptedPfx", encryptedPfx);
            insertArtifact.Parameters.AddWithValue("$encryptedKey", encryptedKey);
            insertArtifact.Parameters.AddWithValue("$nonce", nonce);
            insertArtifact.Parameters.AddWithValue("$tag", tag);
            insertArtifact.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
            insertArtifact.Parameters.AddWithValue("$serial", serialNumber.Trim());
            insertArtifact.Parameters.AddWithValue("$subject", subject.Trim());
            insertArtifact.Parameters.AddWithValue("$issuer", issuer.Trim());
            insertArtifact.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            insertArtifact.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            insertArtifact.Parameters.AddWithValue("$created", FormatTimestamp(now));
            await insertArtifact.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var consume = connection.CreateCommand())
        {
            consume.Transaction = (SqliteTransaction)transaction;
            consume.CommandText = """
                UPDATE EnrollmentInvitations SET ConsumedUtc = $now
                WHERE TokenHash = $hash AND ConsumedUtc IS NULL AND RevokedUtc IS NULL;
                """;
            consume.Parameters.AddWithValue("$now", FormatTimestamp(now));
            consume.Parameters.AddWithValue("$hash", tokenHash);
            if (await consume.ExecuteNonQueryAsync(cancellationToken) != 1)
                throw new InvalidOperationException("Enrollment invitation was consumed concurrently.");
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, $"client:{clientId}",
            "CLIENT_CERTIFICATE_ENROLLED_SERVER_KEY", "Certificate", normalizedThumbprint,
            new { clientId, serialNumber, invitationCreatedBy = createdBy, recoveryArtifactStored = true },
            cancellationToken);
        await transaction.CommitAsync(cancellationToken);
        return true;
    }

    /// <summary>
    /// Atomically registers a replacement certificate and revokes the previous certificate.
    /// The previous certificate remains active unless the replacement is committed.
    /// </summary>
    public async Task<bool> RenewCertificateAsync(
        string clientId, string previousThumbprint, string newThumbprint,
        string serialNumber, string subject, string issuer,
        DateTimeOffset notBeforeUtc, DateTimeOffset notAfterUtc,
        CancellationToken cancellationToken = default)
    {
        if (!Guid.TryParseExact(clientId, "N", out _))
            throw new ArgumentException("ClientId is invalid.", nameof(clientId));
        var oldThumbprint = NormalizeThumbprint(previousThumbprint);
        var nextThumbprint = NormalizeThumbprint(newThumbprint);
        if (string.Equals(oldThumbprint, nextThumbprint, StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Replacement certificate must have a different thumbprint.");
        if (string.IsNullOrWhiteSpace(serialNumber) || string.IsNullOrWhiteSpace(subject) ||
            string.IsNullOrWhiteSpace(issuer) || notAfterUtc <= notBeforeUtc)
            throw new ArgumentException("Replacement certificate metadata is invalid.");

        var now = DateTimeOffset.UtcNow;
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);
        await using (var verify = connection.CreateCommand())
        {
            verify.Transaction = (SqliteTransaction)transaction;
            verify.CommandText = """
                SELECT COUNT(*) FROM ClientCertificates cc
                INNER JOIN Clients c ON c.ClientId = cc.ClientId
                WHERE cc.Thumbprint = $old COLLATE NOCASE
                  AND cc.ClientId = $clientId AND cc.Status = 'Active'
                  AND c.Status = 'Active' AND cc.NotAfterUtc > $now;
                """;
            verify.Parameters.AddWithValue("$old", oldThumbprint);
            verify.Parameters.AddWithValue("$clientId", clientId);
            verify.Parameters.AddWithValue("$now", FormatTimestamp(now));
            if (Convert.ToInt32(await verify.ExecuteScalarAsync(cancellationToken), CultureInfo.InvariantCulture) != 1)
                return false;
        }

        await using (var add = connection.CreateCommand())
        {
            add.Transaction = (SqliteTransaction)transaction;
            add.CommandText = """
                INSERT INTO ClientCertificates
                    (Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc)
                VALUES
                    ($thumbprint, $clientId, $serial, $subject, $issuer,
                     $notBefore, $notAfter, 'Active', $registered);
                """;
            add.Parameters.AddWithValue("$thumbprint", nextThumbprint);
            add.Parameters.AddWithValue("$clientId", clientId);
            add.Parameters.AddWithValue("$serial", serialNumber.Trim());
            add.Parameters.AddWithValue("$subject", subject.Trim());
            add.Parameters.AddWithValue("$issuer", issuer.Trim());
            add.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            add.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            add.Parameters.AddWithValue("$registered", FormatTimestamp(now));
            await add.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var revoke = connection.CreateCommand())
        {
            revoke.Transaction = (SqliteTransaction)transaction;
            revoke.CommandText = """
                UPDATE ClientCertificates SET Status = 'Revoked',
                    RevokedUtc = $now, RevocationReason = 'Superseded by certificate renewal'
                WHERE Thumbprint = $old COLLATE NOCASE
                  AND ClientId = $clientId AND Status = 'Active';
                """;
            revoke.Parameters.AddWithValue("$now", FormatTimestamp(now));
            revoke.Parameters.AddWithValue("$old", oldThumbprint);
            revoke.Parameters.AddWithValue("$clientId", clientId);
            if (await revoke.ExecuteNonQueryAsync(cancellationToken) != 1)
                throw new InvalidOperationException("Previous certificate changed during renewal.");
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, $"client:{clientId}",
            "CLIENT_CERTIFICATE_RENEWED", "Certificate", nextThumbprint,
            new { clientId, previousThumbprint = oldThumbprint, newThumbprint = nextThumbprint },
            cancellationToken);
        await transaction.CommitAsync(cancellationToken);
        return true;
    }

    public async Task<IReadOnlyList<RevokedCertificateEntry>> ListRevokedCertificatesAsync(
        CancellationToken cancellationToken = default)
    {
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT Thumbprint, SerialNumber, Subject, Issuer, RevokedUtc, RevocationReason
            FROM ClientCertificates
            WHERE Status = 'Revoked' AND RevokedUtc IS NOT NULL
            ORDER BY RevokedUtc DESC;
            """;
        var entries = new List<RevokedCertificateEntry>();
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        while (await reader.ReadAsync(cancellationToken))
        {
            entries.Add(new RevokedCertificateEntry(
                reader.GetString(0), reader.GetString(1), reader.GetString(2),
                reader.GetString(3), ParseTimestamp(reader.GetString(4)),
                reader.IsDBNull(5) ? null : reader.GetString(5)));
        }
        return entries;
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

    /// <summary>
    /// Atomically creates the first administrator and registers its already-issued
    /// client-auth certificate. This operation is permanently closed once any client exists.
    /// </summary>
    public async Task BootstrapFirstAdministratorAsync(
        string clientId,
        string displayName,
        string thumbprint,
        string serialNumber,
        string subject,
        string issuer,
        DateTimeOffset notBeforeUtc,
        DateTimeOffset notAfterUtc,
        CancellationToken cancellationToken = default)
    {
        if (!Guid.TryParseExact(clientId, "N", out _))
            throw new ArgumentException("ClientId must be a 32-character registry identifier.", nameof(clientId));
        if (string.IsNullOrWhiteSpace(displayName) || displayName.Trim().Length > 200)
            throw new ArgumentException("DisplayName must contain 1 to 200 characters.", nameof(displayName));

        var normalizedThumbprint = NormalizeThumbprint(thumbprint);
        if (string.IsNullOrWhiteSpace(serialNumber) ||
            string.IsNullOrWhiteSpace(subject) ||
            string.IsNullOrWhiteSpace(issuer))
            throw new ArgumentException("Certificate serial number, subject and issuer are required.");
        if (notAfterUtc <= notBeforeUtc || notAfterUtc <= DateTimeOffset.UtcNow)
            throw new ArgumentException("Administrator certificate validity period is invalid.");

        var now = DateTimeOffset.UtcNow;
        var timestamp = FormatTimestamp(now);
        const string actor = "local-first-admin-bootstrap";

        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        await using (var countCommand = connection.CreateCommand())
        {
            countCommand.Transaction = (SqliteTransaction)transaction;
            countCommand.CommandText = "SELECT COUNT(*) FROM Clients;";
            var clientCount = Convert.ToInt64(
                await countCommand.ExecuteScalarAsync(cancellationToken),
                CultureInfo.InvariantCulture);
            if (clientCount != 0)
                throw new InvalidOperationException(
                    "First administrator bootstrap is permanently closed because the client registry is not empty.");
        }

        await using (var clientCommand = connection.CreateCommand())
        {
            clientCommand.Transaction = (SqliteTransaction)transaction;
            clientCommand.CommandText = """
                INSERT INTO Clients
                    (ClientId, DisplayName, Status, RolesJson, CreatedUtc, UpdatedUtc, CreatedBy)
                VALUES
                    ($clientId, $displayName, 'Active', $roles, $now, $now, $actor);
                """;
            clientCommand.Parameters.AddWithValue("$clientId", clientId);
            clientCommand.Parameters.AddWithValue("$displayName", displayName.Trim());
            clientCommand.Parameters.AddWithValue("$roles", JsonSerializer.Serialize(new[] { "Admin", "Client" }));
            clientCommand.Parameters.AddWithValue("$now", timestamp);
            clientCommand.Parameters.AddWithValue("$actor", actor);
            await clientCommand.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var certificateCommand = connection.CreateCommand())
        {
            certificateCommand.Transaction = (SqliteTransaction)transaction;
            certificateCommand.CommandText = """
                INSERT INTO ClientCertificates
                    (Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc)
                VALUES
                    ($thumbprint, $clientId, $serialNumber, $subject, $issuer,
                     $notBefore, $notAfter, 'Active', $registered);
                """;
            certificateCommand.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
            certificateCommand.Parameters.AddWithValue("$clientId", clientId);
            certificateCommand.Parameters.AddWithValue("$serialNumber", serialNumber);
            certificateCommand.Parameters.AddWithValue("$subject", subject);
            certificateCommand.Parameters.AddWithValue("$issuer", issuer);
            certificateCommand.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            certificateCommand.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            certificateCommand.Parameters.AddWithValue("$registered", timestamp);
            await certificateCommand.ExecuteNonQueryAsync(cancellationToken);
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "FIRST_ADMINISTRATOR_BOOTSTRAPPED", "Client", clientId,
            new { displayName = displayName.Trim(), roles = new[] { "Admin", "Client" } },
            cancellationToken);
        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "ADMINISTRATOR_CERTIFICATE_REGISTERED", "ClientCertificate", normalizedThumbprint,
            new { clientId, subject, issuer, notAfterUtc },
            cancellationToken);

        await transaction.CommitAsync(cancellationToken);
    }

    /// <summary>
    /// Returns the durable first-admin response record. It contains only the public certificate
    /// and hashes, allowing the client to retry after a lost HTTP response without issuing a
    /// second administrator certificate.
    /// </summary>
    public async Task<FirstAdminBootstrapRecord?> FindFirstAdminBootstrapAsync(
        CancellationToken cancellationToken = default)
    {
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var command = connection.CreateCommand();
        command.CommandText = """
            SELECT TokenHash, RequestId, CsrSha256, ClientId, CertificateDer, CreatedUtc
            FROM FirstAdminBootstrap WHERE BootstrapId = 1 LIMIT 1;
            """;
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        if (!await reader.ReadAsync(cancellationToken))
            return null;
        return new FirstAdminBootstrapRecord(
            reader.GetString(0), reader.GetString(1), reader.GetString(2),
            reader.GetString(3), (byte[])reader[4], ParseTimestamp(reader.GetString(5)));
    }

    /// <summary>
    /// Atomically creates the first administrator and stores an idempotent public response.
    /// The caller supplies SHA-256 hashes, never the raw bootstrap token.
    /// </summary>
    public async Task BootstrapFirstAdministratorWithTokenAsync(
        string clientId,
        string displayName,
        string thumbprint,
        string serialNumber,
        string subject,
        string issuer,
        DateTimeOffset notBeforeUtc,
        DateTimeOffset notAfterUtc,
        string tokenHash,
        string requestId,
        string csrSha256,
        byte[] certificateDer,
        CancellationToken cancellationToken = default)
    {
        if (!Guid.TryParseExact(clientId, "N", out _) ||
            !Guid.TryParseExact(requestId, "N", out _))
            throw new ArgumentException("ClientId and RequestId must be 32-character registry identifiers.");
        if (string.IsNullOrWhiteSpace(displayName) || displayName.Trim().Length > 200)
            throw new ArgumentException("DisplayName must contain 1 to 200 characters.", nameof(displayName));
        if (tokenHash.Length != 64 || csrSha256.Length != 64 || certificateDer.Length is < 1 or > 32768)
            throw new ArgumentException("First administrator bootstrap proof or certificate is invalid.");

        var normalizedThumbprint = NormalizeThumbprint(thumbprint);
        if (string.IsNullOrWhiteSpace(serialNumber) || string.IsNullOrWhiteSpace(subject) ||
            string.IsNullOrWhiteSpace(issuer) || notAfterUtc <= notBeforeUtc ||
            notAfterUtc <= DateTimeOffset.UtcNow)
            throw new ArgumentException("Administrator certificate metadata is invalid.");

        var now = DateTimeOffset.UtcNow;
        var timestamp = FormatTimestamp(now);
        const string actor = "client-first-admin-bootstrap";
        await using var connection = await OpenConnectionAsync(cancellationToken);
        await using var transaction = await connection.BeginTransactionAsync(cancellationToken);

        await using (var countCommand = connection.CreateCommand())
        {
            countCommand.Transaction = (SqliteTransaction)transaction;
            countCommand.CommandText = "SELECT COUNT(*) FROM Clients;";
            var clientCount = Convert.ToInt64(
                await countCommand.ExecuteScalarAsync(cancellationToken), CultureInfo.InvariantCulture);
            if (clientCount != 0)
                throw new InvalidOperationException("First administrator bootstrap is permanently closed.");
        }

        await using (var clientCommand = connection.CreateCommand())
        {
            clientCommand.Transaction = (SqliteTransaction)transaction;
            clientCommand.CommandText = """
                INSERT INTO Clients
                    (ClientId, DisplayName, Status, RolesJson, CreatedUtc, UpdatedUtc, CreatedBy)
                VALUES
                    ($clientId, $displayName, 'Active', $roles, $now, $now, $actor);
                """;
            clientCommand.Parameters.AddWithValue("$clientId", clientId);
            clientCommand.Parameters.AddWithValue("$displayName", displayName.Trim());
            clientCommand.Parameters.AddWithValue("$roles", JsonSerializer.Serialize(new[] { "Admin", "Client" }));
            clientCommand.Parameters.AddWithValue("$now", timestamp);
            clientCommand.Parameters.AddWithValue("$actor", actor);
            await clientCommand.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var certificateCommand = connection.CreateCommand())
        {
            certificateCommand.Transaction = (SqliteTransaction)transaction;
            certificateCommand.CommandText = """
                INSERT INTO ClientCertificates
                    (Thumbprint, ClientId, SerialNumber, Subject, Issuer,
                     NotBeforeUtc, NotAfterUtc, Status, RegisteredUtc)
                VALUES
                    ($thumbprint, $clientId, $serialNumber, $subject, $issuer,
                     $notBefore, $notAfter, 'Active', $registered);
                """;
            certificateCommand.Parameters.AddWithValue("$thumbprint", normalizedThumbprint);
            certificateCommand.Parameters.AddWithValue("$clientId", clientId);
            certificateCommand.Parameters.AddWithValue("$serialNumber", serialNumber);
            certificateCommand.Parameters.AddWithValue("$subject", subject);
            certificateCommand.Parameters.AddWithValue("$issuer", issuer);
            certificateCommand.Parameters.AddWithValue("$notBefore", FormatTimestamp(notBeforeUtc));
            certificateCommand.Parameters.AddWithValue("$notAfter", FormatTimestamp(notAfterUtc));
            certificateCommand.Parameters.AddWithValue("$registered", timestamp);
            await certificateCommand.ExecuteNonQueryAsync(cancellationToken);
        }

        await using (var bootstrapCommand = connection.CreateCommand())
        {
            bootstrapCommand.Transaction = (SqliteTransaction)transaction;
            bootstrapCommand.CommandText = """
                INSERT INTO FirstAdminBootstrap
                    (BootstrapId, TokenHash, RequestId, CsrSha256, ClientId, CertificateDer, CreatedUtc)
                VALUES (1, $tokenHash, $requestId, $csrSha256, $clientId, $certificateDer, $createdUtc);
                """;
            bootstrapCommand.Parameters.AddWithValue("$tokenHash", tokenHash);
            bootstrapCommand.Parameters.AddWithValue("$requestId", requestId);
            bootstrapCommand.Parameters.AddWithValue("$csrSha256", csrSha256);
            bootstrapCommand.Parameters.AddWithValue("$clientId", clientId);
            bootstrapCommand.Parameters.Add("$certificateDer", SqliteType.Blob).Value = certificateDer;
            bootstrapCommand.Parameters.AddWithValue("$createdUtc", timestamp);
            await bootstrapCommand.ExecuteNonQueryAsync(cancellationToken);
        }

        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "FIRST_ADMINISTRATOR_BOOTSTRAPPED", "Client", clientId,
            new { displayName = displayName.Trim(), roles = new[] { "Admin", "Client" }, requestId },
            cancellationToken);
        await InsertAuditAsync(connection, (SqliteTransaction)transaction, now, actor,
            "ADMINISTRATOR_CERTIFICATE_REGISTERED", "ClientCertificate", normalizedThumbprint,
            new { clientId, subject, issuer, notAfterUtc },
            cancellationToken);
        await transaction.CommitAsync(cancellationToken);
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

        if (status != "Active")
            await EnsureActiveAdministratorRemainsAsync(
                connection, (SqliteTransaction)transaction, clientId, cancellationToken);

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
            if (status == "Revoked")
            {
                await using (var revokeInvitations = connection.CreateCommand())
                {
                    revokeInvitations.Transaction = (SqliteTransaction)transaction;
                    revokeInvitations.CommandText = """
                        UPDATE EnrollmentInvitations SET RevokedUtc = $now
                        WHERE ClientId = $clientId AND ConsumedUtc IS NULL AND RevokedUtc IS NULL;
                        """;
                    revokeInvitations.Parameters.AddWithValue("$now", FormatTimestamp(now));
                    revokeInvitations.Parameters.AddWithValue("$clientId", clientId);
                    await revokeInvitations.ExecuteNonQueryAsync(cancellationToken);
                }

                await using var revokeCertificates = connection.CreateCommand();
                revokeCertificates.Transaction = (SqliteTransaction)transaction;
                revokeCertificates.CommandText = """
                    UPDATE ClientCertificates
                    SET Status = 'Revoked',
                        RevokedUtc = $now,
                        RevocationReason = 'Client account revoked'
                    WHERE ClientId = $clientId AND Status = 'Active';
                    """;
                revokeCertificates.Parameters.AddWithValue("$now", FormatTimestamp(now));
                revokeCertificates.Parameters.AddWithValue("$clientId", clientId);
                await revokeCertificates.ExecuteNonQueryAsync(cancellationToken);
            }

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

        if (!normalizedRoles.Contains("Admin", StringComparer.Ordinal))
            await EnsureActiveAdministratorRemainsAsync(
                connection, (SqliteTransaction)transaction, clientId, cancellationToken);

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

    public async Task<RegistryBackupResult> CreateBackupAsync(
        CancellationToken cancellationToken = default)
    {
        Directory.CreateDirectory(_backupDirectory);
        var timestamp = DateTimeOffset.UtcNow;
        var fileName = $"client-registry-{timestamp:yyyyMMdd-HHmmssfff}.db";
        var backupPath = Path.Combine(_backupDirectory, fileName);
        var backupConnectionString = new SqliteConnectionStringBuilder
        {
            DataSource = backupPath,
            Mode = SqliteOpenMode.ReadWriteCreate,
            Pooling = false,
            DefaultTimeout = 30
        }.ToString();

        try
        {
            await using var source = await OpenConnectionAsync(cancellationToken);
            await using var destination = new SqliteConnection(backupConnectionString);
            await destination.OpenAsync(cancellationToken);
            source.BackupDatabase(destination);

            await using var integrity = destination.CreateCommand();
            integrity.CommandText = "PRAGMA integrity_check;";
            var result = (string?)await integrity.ExecuteScalarAsync(cancellationToken);
            if (!string.Equals(result, "ok", StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException(
                    $"SQLite backup integrity check failed: {result ?? "no result"}.");

            var info = new FileInfo(backupPath);
            return new RegistryBackupResult(fileName, info.Length, timestamp, "ok");
        }
        catch
        {
            try { if (File.Exists(backupPath)) File.Delete(backupPath); } catch { }
            throw;
        }
    }

    private static async Task EnsureActiveAdministratorCertificateRemainsAsync(
        SqliteConnection connection,
        SqliteTransaction transaction,
        string thumbprint,
        CancellationToken cancellationToken)
    {
        var now = FormatTimestamp(DateTimeOffset.UtcNow);
        await using var command = connection.CreateCommand();
        command.Transaction = transaction;
        command.CommandText = """
            SELECT COUNT(*)
            FROM ClientCertificates targetCertificate
            JOIN Clients targetClient ON targetClient.ClientId = targetCertificate.ClientId
            WHERE targetCertificate.Thumbprint = $thumbprint COLLATE NOCASE
              AND targetCertificate.Status = 'Active'
              AND targetClient.Status = 'Active'
              AND targetClient.RolesJson LIKE '%"Admin"%'
              AND (
                  SELECT COUNT(*) FROM ClientCertificates ownCertificate
                  WHERE ownCertificate.ClientId = targetClient.ClientId
                    AND ownCertificate.Status = 'Active'
                    AND ownCertificate.NotAfterUtc > $now
              ) = 1
              AND NOT EXISTS (
                  SELECT 1
                  FROM Clients otherAdmin
                  JOIN ClientCertificates otherCertificate
                    ON otherCertificate.ClientId = otherAdmin.ClientId
                  WHERE otherAdmin.ClientId <> targetClient.ClientId
                    AND otherAdmin.Status = 'Active'
                    AND otherAdmin.RolesJson LIKE '%"Admin"%'
                    AND otherCertificate.Status = 'Active'
                    AND otherCertificate.NotAfterUtc > $now
              );
            """;
        command.Parameters.AddWithValue("$thumbprint", thumbprint);
        command.Parameters.AddWithValue("$now", now);
        var wouldLockOut = Convert.ToInt32(
            await command.ExecuteScalarAsync(cancellationToken), CultureInfo.InvariantCulture) > 0;
        if (wouldLockOut)
            throw new InvalidOperationException(
                "The operation would revoke the last active administrator certificate. Register another active administrator certificate first.");
    }

    private static async Task EnsureActiveAdministratorRemainsAsync(
        SqliteConnection connection,
        SqliteTransaction transaction,
        string clientId,
        CancellationToken cancellationToken)
    {
        await using var target = connection.CreateCommand();
        target.Transaction = transaction;
        target.CommandText = """
            SELECT COUNT(*) FROM Clients
            WHERE ClientId = $clientId AND Status = 'Active'
              AND RolesJson LIKE '%"Admin"%';
            """;
        target.Parameters.AddWithValue("$clientId", clientId);
        if (Convert.ToInt32(
            await target.ExecuteScalarAsync(cancellationToken), CultureInfo.InvariantCulture) == 0)
            return;

        await using var remaining = connection.CreateCommand();
        remaining.Transaction = transaction;
        remaining.CommandText = """
            SELECT COUNT(*) FROM Clients
            WHERE ClientId <> $clientId AND Status = 'Active'
              AND RolesJson LIKE '%"Admin"%';
            """;
        remaining.Parameters.AddWithValue("$clientId", clientId);
        var count = Convert.ToInt32(
            await remaining.ExecuteScalarAsync(cancellationToken), CultureInfo.InvariantCulture);
        if (count == 0)
            throw new InvalidOperationException(
                "The operation would leave the registry without an active administrator. Create or activate another administrator first.");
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

    private static string NormalizeThumbprint(string thumbprint)
    {
        var normalized = new string((thumbprint ?? string.Empty)
            .Where(Uri.IsHexDigit)
            .ToArray())
            .ToUpperInvariant();
        if (normalized.Length != 40)
            throw new ArgumentException("Certificate thumbprint must contain exactly 40 hexadecimal characters.", nameof(thumbprint));
        return normalized;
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

public sealed record FirstAdminBootstrapRecord(
    string TokenHash, string RequestId, string CsrSha256, string ClientId,
    byte[] CertificateDer, DateTimeOffset CreatedUtc);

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

public sealed record RegistryBackupResult(
    string FileName, long SizeBytes, DateTimeOffset CreatedUtc, string IntegrityCheck);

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

public sealed record EnrollmentInvitationResult(string Token, string ClientId, DateTimeOffset ExpiresUtc);

public sealed record RevokedCertificateEntry(string Thumbprint, string SerialNumber, string Subject, string Issuer, DateTimeOffset RevokedUtc, string? Reason);

public sealed record ServerEnrollmentArtifact(
    string ClientId,
    byte[] CertificateDer,
    byte[] EncryptedPfx,
    byte[] EncryptedKey,
    byte[] Nonce,
    byte[] Tag,
    string Thumbprint,
    string SerialNumber,
    string Subject,
    string Issuer,
    DateTimeOffset NotBeforeUtc,
    DateTimeOffset NotAfterUtc);
