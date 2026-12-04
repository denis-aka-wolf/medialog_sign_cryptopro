using Medialog.SigningService;
using Medialog.SigningService.Pki;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using Microsoft.Data.Sqlite;
using Microsoft.Extensions.Options;

var testRoot = Path.Combine(Path.GetTempPath(), "MedialogSigningServiceRegistryTests", Guid.NewGuid().ToString("N"));
var databasePath = Path.Combine(testRoot, "registry-test.db");
Directory.CreateDirectory(testRoot);

var passed = 0;
var failed = 0;

void Check(string name, bool condition)
{
    if (condition)
    {
        Console.WriteLine($"PASS: {name}");
        passed++;
    }
    else
    {
        Console.WriteLine($"FAIL: {name}");
        failed++;
    }
}

async Task CheckThrows<TException>(string name, Func<Task> action) where TException : Exception
{
    try
    {
        await action();
        Check(name, false);
    }
    catch (TException)
    {
        Check(name, true);
    }
}

try
{
    using (var caKey = RSA.Create(3072))
    {
        var caRequest = new CertificateRequest(
            "CN=Medialog CSR Test CA", caKey, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        caRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, true, 0, true));
        caRequest.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
        using var testCa = caRequest.CreateSelfSigned(
            DateTimeOffset.UtcNow.AddDays(-1), DateTimeOffset.UtcNow.AddDays(730));
        var issuer = new ClientCertificateIssuer(testCa, testCa);

        using var clientKey = RSA.Create(3072);
        var clientRequest = new CertificateRequest(
            "CN=Untrusted CSR Subject", clientKey, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        clientRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, true, 0, true));
        clientRequest.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
        var csrPem = clientRequest.CreateSigningRequestPem();
        var legacyCsrPem = csrPem
            .Replace("BEGIN CERTIFICATE REQUEST", "BEGIN NEW CERTIFICATE REQUEST", StringComparison.Ordinal)
            .Replace("END CERTIFICATE REQUEST", "END NEW CERTIFICATE REQUEST", StringComparison.Ordinal);
        using (var legacyIssued = issuer.IssueClientCertificate(Guid.NewGuid().ToString("N"), legacyCsrPem))
        {
            Check("legacy NEW CERTIFICATE REQUEST PEM from certreq.exe is accepted",
                legacyIssued.HasPrivateKey == false &&
                legacyIssued.Extensions.OfType<X509EnhancedKeyUsageExtension>()
                    .Single().EnhancedKeyUsages.Cast<Oid>().Any(oid => oid.Value == "1.3.6.1.5.5.7.3.2"));
        }

        var csrClientId = Guid.NewGuid().ToString("N");
        using var issuedClientCertificate = issuer.IssueClientCertificate(csrClientId, csrPem);
        var issuedConstraints = issuedClientCertificate.Extensions
            .OfType<X509BasicConstraintsExtension>().SingleOrDefault();
        var issuedUsage = issuedClientCertificate.Extensions
            .OfType<X509KeyUsageExtension>().SingleOrDefault();
        var issuedEku = issuedClientCertificate.Extensions
            .OfType<X509EnhancedKeyUsageExtension>().SingleOrDefault();
        Check("CSR issuance replaces caller subject with registry identity",
            issuedClientCertificate.Subject == $"CN=Medialog Client {csrClientId}");
        Check("CSR-supplied CA extensions are not copied",
            issuedConstraints?.CertificateAuthority == false &&
            issuedUsage?.KeyUsages == X509KeyUsageFlags.DigitalSignature);
        Check("issued client certificate has clientAuth EKU",
            issuedEku?.EnhancedKeyUsages.Cast<Oid>().Any(oid => oid.Value == "1.3.6.1.5.5.7.3.2") == true);
        using var issuedPublicKey = issuedClientCertificate.GetRSAPublicKey();
        Check("issued client certificate contains no private key",
            !issuedClientCertificate.HasPrivateKey && issuedPublicKey?.KeySize == 3072);

        var serverKeyClientId = Guid.NewGuid().ToString("N");
        using (var serverIssued = issuer.IssueClientCertificateWithPrivateKey(serverKeyClientId))
        {
            Check("server-generated client certificate includes its private key",
                serverIssued.HasPrivateKey &&
                serverIssued.Subject == $"CN=Medialog Client {serverKeyClientId}");

            const string pfxPassword = "test-password-with-more-than-32-characters";
            var pfx = serverIssued.Export(X509ContentType.Pkcs12, pfxPassword);
            using var restored = X509CertificateLoader.LoadPkcs12(
                pfx, pfxPassword, X509KeyStorageFlags.EphemeralKeySet);
            using var restoredPrivateKey = restored.GetRSAPrivateKey();
            using var restoredPublicKey = restored.GetRSAPublicKey();
            var challenge = RandomNumberGenerator.GetBytes(64);
            var signature = restoredPrivateKey!.SignData(
                challenge, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
            Check("server-generated PFX round-trips with a matching private key",
                restored.HasPrivateKey &&
                restoredPrivateKey.KeySize == 3072 &&
                restoredPublicKey!.VerifyData(
                    challenge, signature, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1));
        }

        using var weakKey = RSA.Create(2048);
        var weakRequest = new CertificateRequest(
            "CN=Weak", weakKey, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        await CheckThrows<ArgumentException>(
            "CSR with undersized RSA key is rejected",
            () => Task.Run(() =>
            {
                using var ignored = issuer.IssueClientCertificate(
                    Guid.NewGuid().ToString("N"), weakRequest.CreateSigningRequestPem());
            }));

        var tamperedCsr = csrPem.Replace("A", "B", StringComparison.Ordinal);
        await CheckThrows<ArgumentException>(
            "CSR with invalid proof-of-possession is rejected",
            () => Task.Run(() =>
            {
                using var ignored = issuer.IssueClientCertificate(
                    Guid.NewGuid().ToString("N"), tamperedCsr);
            }));
    }

    var options = Options.Create(new SigningServiceOptions
    {
        Registry = new SigningServiceOptions.RegistryOptions { DatabasePath = databasePath }
    });
    var store = new ClientRegistryStore(options);

    await store.InitializeAsync();
    Check("database file created in isolated temporary directory", File.Exists(databasePath));

    await using (var connection = new SqliteConnection(new SqliteConnectionStringBuilder
    {
        DataSource = databasePath,
        Mode = SqliteOpenMode.ReadWrite
    }.ToString()))
    {
        await connection.OpenAsync();
        await using var command = connection.CreateCommand();
        command.CommandText = "PRAGMA integrity_check;";
        var integrity = (string?)await command.ExecuteScalarAsync();
        Check("SQLite integrity_check returns ok", integrity == "ok");

        command.CommandText = "PRAGMA foreign_key_list('ClientCertificates');";
        await using var reader = await command.ExecuteReaderAsync();
        Check("ClientCertificates foreign key exists", await reader.ReadAsync());
    }

    var created = await store.CreateClientAsync("Registry integration test", ["Client"], "registry-test");
    Check("client creation returns Active client", created.Status == "Active" && created.DisplayName == "Registry integration test");
    Check("new client has generated identifier", Guid.TryParseExact(created.ClientId, "N", out _));

    var certificateThumbprint = new string('A', 40);
    var notBefore = DateTimeOffset.UtcNow.AddDays(-1);
    var notAfter = DateTimeOffset.UtcNow.AddDays(30);
    await store.RegisterIssuedCertificateAsync(
        created.ClientId, certificateThumbprint, "01AB23CD", "CN=Registry Test Client",
        "CN=Medialog Issuing CA", notBefore, notAfter, "registry-test");
    var registeredCertificates = await store.ListCertificatesAsync(created.ClientId);
    Check("issued certificate metadata is registered", registeredCertificates.Count == 1 &&
        registeredCertificates[0].Thumbprint == certificateThumbprint &&
        registeredCertificates[0].Status == "Active");
    var certificateAuthorization = await store.FindCertificateAsync(certificateThumbprint.ToLowerInvariant());
    Check("registered certificate authorizes active client", certificateAuthorization?.IsActive == true);

    await CheckThrows<ArgumentException>(
        "malformed certificate thumbprint is rejected",
        () => store.RegisterIssuedCertificateAsync(
            created.ClientId, "NOT-A-THUMBPRINT", "01", "CN=Bad", "CN=CA",
            notBefore, notAfter, "registry-test"));

    var clients = await store.ListClientsAsync();
    Check("client appears in list", clients.Count == 1 && clients[0].ClientId == created.ClientId);

    var rolesUpdated = await store.UpdateClientRolesAsync(created.ClientId, ["Client", "SigningOperator"], "registry-test");
    var afterRoles = await store.ListClientsAsync();
    Check("role update persists", rolesUpdated && afterRoles.Single(client => client.ClientId == created.ClientId).Roles.SequenceEqual(["Client", "SigningOperator"]));

    var suspended = await store.UpdateClientStatusAsync(created.ClientId, "Suspended", "registry-test");
    var afterSuspend = await store.ListClientsAsync();
    Check("status changes to Suspended", suspended && afterSuspend.Single(client => client.ClientId == created.ClientId).Status == "Suspended");

    var reactivated = await store.UpdateClientStatusAsync(created.ClientId, "Active", "registry-test");
    Check("suspended client can be reactivated", reactivated);

    var revoked = await store.UpdateClientStatusAsync(created.ClientId, "Revoked", "registry-test");
    Check("client can be revoked", revoked);

    var cascadeCertificate = await store.FindCertificateAsync(certificateThumbprint);
    var cascadeRows = await store.ListCertificatesAsync(created.ClientId);
    Check("revoking client also revokes its active certificates",
        cascadeCertificate is { CertificateStatus: "Revoked", IsActive: false } &&
        cascadeRows.Single().RevocationReason == "Client account revoked" &&
        cascadeRows.Single().RevokedUtc is not null);

    var secondClient = await store.CreateClientAsync("Certificate revocation test", ["Client"], "registry-test");
    var firstInvitation = await store.CreateEnrollmentInvitationAsync(
        secondClient.ClientId, "registry-test", 15);
    Check("one-time enrollment invitation is created", firstInvitation is not null &&
        firstInvitation.ClientId == secondClient.ClientId && firstInvitation.Token.Length >= 40);

    if (firstInvitation is not null)
    {
        await using var invitationConnection = new SqliteConnection(
            new SqliteConnectionStringBuilder { DataSource = databasePath, Mode = SqliteOpenMode.ReadWrite }.ToString());
        await invitationConnection.OpenAsync();
        await using var rawTokenCommand = invitationConnection.CreateCommand();
        rawTokenCommand.CommandText = "SELECT COUNT(*) FROM EnrollmentInvitations WHERE TokenHash = $rawToken;";
        rawTokenCommand.Parameters.AddWithValue("$rawToken", firstInvitation.Token);
        var rawTokenStored = Convert.ToInt32(await rawTokenCommand.ExecuteScalarAsync());
        Check("raw invitation token is not stored in SQLite", rawTokenStored == 0);
    }
    Check("invitation token resolves to its client",
        firstInvitation is not null &&
        await store.FindEnrollmentClientIdAsync(firstInvitation.Token) == secondClient.ClientId);

    var replacementInvitation = await store.CreateEnrollmentInvitationAsync(
        secondClient.ClientId, "registry-test", 15);
    Check("new invitation revokes previous unused invitation",
        firstInvitation is not null && replacementInvitation is not null &&
        await store.FindEnrollmentClientIdAsync(firstInvitation.Token) is null &&
        await store.FindEnrollmentClientIdAsync(replacementInvitation.Token) == secondClient.ClientId);

    if (replacementInvitation is not null)
    {
        var enrolledThumbprint = new string('C', 40);
        var enrolled = await store.CompleteEnrollmentAsync(
            replacementInvitation.Token, enrolledThumbprint, "03CD45EF",
            $"CN=Medialog Client {secondClient.ClientId}", "CN=Medialog Issuing CA",
            notBefore, notAfter);
        Check("enrollment atomically consumes invitation and registers certificate", enrolled &&
            (await store.FindCertificateAsync(enrolledThumbprint))?.IsActive == true);
        Check("consumed invitation cannot enroll a second certificate",
            !await store.CompleteEnrollmentAsync(
                replacementInvitation.Token, new string('D', 40), "04DE56FA",
                $"CN=Medialog Client {secondClient.ClientId}", "CN=Medialog Issuing CA",
                notBefore, notAfter));
    }

    var serverEnrollmentClient = await store.CreateClientAsync(
        "Server key enrollment recovery test", ["Client"], "registry-test");
    var serverEnrollmentInvitation = await store.CreateEnrollmentInvitationAsync(
        serverEnrollmentClient.ClientId, "registry-test", 15);
    if (serverEnrollmentInvitation is not null)
    {
        const string retryPassword = "a-stable-random-password-used-for-retry-123456";
        var serverEnrollmentThumbprint = new string('F', 40);
        var completed = await store.CompleteServerEnrollmentAsync(
            serverEnrollmentInvitation.Token, retryPassword,
            serverEnrollmentThumbprint, "AABBCCDD",
            $"CN=Medialog Client {serverEnrollmentClient.ClientId}",
            "CN=Medialog Issuing CA", notBefore, notAfter,
            [1, 2, 3], [4, 5, 6], [7, 8, 9], new byte[12], new byte[16]);
        var recovered = await store.FindServerEnrollmentArtifactAsync(
            serverEnrollmentInvitation.Token, retryPassword);
        Check("server-generated enrollment stores a recoverable encrypted artifact",
            completed && recovered is not null &&
            recovered.ClientId == serverEnrollmentClient.ClientId &&
            recovered.EncryptedPfx.SequenceEqual(new byte[] { 4, 5, 6 }));
        await CheckThrows<InvalidOperationException>(
            "server-generated enrollment recovery rejects a different PFX password",
            async () =>
            {
                _ = await store.FindServerEnrollmentArtifactAsync(
                    serverEnrollmentInvitation.Token, retryPassword + "-wrong");
            });
    }

    var renewedOldThumbprint = new string('C', 40);
    var renewedNewThumbprint = new string('E', 40);
    var renewalSucceeded = await store.RenewCertificateAsync(
        secondClient.ClientId, renewedOldThumbprint, renewedNewThumbprint,
        "05EF67AB", $"CN=Medialog Client {secondClient.ClientId}",
        "CN=Medialog Issuing CA", notBefore, notAfter);
    Check("certificate renewal registers replacement for the same client and revokes old certificate",
        renewalSucceeded &&
        (await store.FindCertificateAsync(renewedOldThumbprint)) is { CertificateStatus: "Revoked", IsActive: false } &&
        (await store.FindCertificateAsync(renewedNewThumbprint)) is { ClientId: var renewedClientId, IsActive: true } &&
        renewedClientId == secondClient.ClientId);
    var revokedFeed = await store.ListRevokedCertificatesAsync();
    Check("revocation feed contains the superseded certificate",
        revokedFeed.Any(item => item.Thumbprint == renewedOldThumbprint &&
            item.Reason == "Superseded by certificate renewal"));

    var thirdClient = await store.CreateClientAsync("Revoked invitation test", ["Client"], "registry-test");
    var revokedInvitation = await store.CreateEnrollmentInvitationAsync(
        thirdClient.ClientId, "registry-test", 15);
    await store.UpdateClientStatusAsync(thirdClient.ClientId, "Revoked", "registry-test");
    Check("revoking client invalidates unused enrollment invitation",
        revokedInvitation is not null &&
        await store.FindEnrollmentClientIdAsync(revokedInvitation.Token) is null);

    var secondThumbprint = new string('B', 40);
    await store.RegisterIssuedCertificateAsync(
        secondClient.ClientId, secondThumbprint, "02BC34DE", "CN=Second Test Client",
        "CN=Medialog Issuing CA", notBefore, notAfter, "registry-test");
    var directlyRevoked = await store.RevokeClientCertificateAsync(
        secondThumbprint, "Test revocation", "registry-test");
    var directRevocation = await store.FindCertificateAsync(secondThumbprint);
    Check("certificate can be individually revoked", directlyRevoked &&
        directRevocation is { CertificateStatus: "Revoked", IsActive: false });
    Check("already revoked certificate cannot be revoked twice",
        !await store.RevokeClientCertificateAsync(secondThumbprint, "Duplicate", "registry-test"));

    var reactivateRevoked = await store.UpdateClientStatusAsync(created.ClientId, "Active", "registry-test");
    var changeRevokedRoles = await store.UpdateClientRolesAsync(created.ClientId, ["Admin"], "registry-test");
    Check("revoked client cannot be reactivated", !reactivateRevoked);
    Check("revoked client roles cannot be changed", !changeRevokedRoles);

    var missingStatus = await store.UpdateClientStatusAsync("missing-client", "Active", "registry-test");
    var missingRoles = await store.UpdateClientRolesAsync("missing-client", ["Client"], "registry-test");
    Check("unknown client status update returns false", !missingStatus);
    Check("unknown client role update returns false", !missingRoles);

    await CheckThrows<ArgumentException>(
        "unsupported role is rejected",
        () => store.UpdateClientRolesAsync(created.ClientId, ["Root"], "registry-test"));

    var audit = await store.ListAuditAsync(500);
    var actions = audit.Select(item => item.Action).ToHashSet(StringComparer.Ordinal);
    Check("audit records client creation", actions.Contains("CLIENT_CREATED"));
    Check("audit records role changes", actions.Contains("CLIENT_ROLES_CHANGED"));
    Check("audit records status changes", actions.Contains("CLIENT_STATUS_CHANGED"));
    Check("audit records certificate registration", actions.Contains("CLIENT_CERTIFICATE_REGISTERED"));
    Check("audit records individual certificate revocation", actions.Contains("CLIENT_CERTIFICATE_REVOKED"));
    Check("audit records invitation creation", actions.Contains("CLIENT_ENROLLMENT_INVITATION_CREATED"));
    Check("audit records successful enrollment", actions.Contains("CLIENT_CERTIFICATE_ENROLLED"));
    Check("enrollment audit identifies client and invitation creator",
        audit.Any(item => item.Action == "CLIENT_CERTIFICATE_ENROLLED" &&
            item.Actor == $"client:{secondClient.ClientId}" &&
            item.DetailsJson.Contains("invitationCreatedBy", StringComparison.Ordinal)));
    Check("audit entries have actor and target", audit.All(item => !string.IsNullOrWhiteSpace(item.Actor) && !string.IsNullOrWhiteSpace(item.TargetId)));
    Check("audit limit is bounded and returns available entries", (await store.ListAuditAsync(1)).Count == 1);

    var bootstrapDatabasePath = Path.Combine(testRoot, "first-admin-registry.db");
    var bootstrapStore = new ClientRegistryStore(Options.Create(new SigningServiceOptions
    {
        Registry = new SigningServiceOptions.RegistryOptions
        {
            DatabasePath = bootstrapDatabasePath,
            BackupDirectoryPath = Path.Combine(testRoot, "backups")
        }
    }));
    await bootstrapStore.InitializeAsync();

    using (var bootstrapCaKey = RSA.Create(3072))
    {
        var bootstrapCaRequest = new CertificateRequest(
            "CN=Medialog Bootstrap Test CA", bootstrapCaKey,
            HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        bootstrapCaRequest.CertificateExtensions.Add(
            new X509BasicConstraintsExtension(true, true, 0, true));
        bootstrapCaRequest.CertificateExtensions.Add(
            new X509KeyUsageExtension(
                X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
        using var bootstrapCa = bootstrapCaRequest.CreateSelfSigned(
            DateTimeOffset.UtcNow.AddDays(-1), DateTimeOffset.UtcNow.AddDays(60));
        var bootstrapIssuer = new ClientCertificateIssuer(bootstrapCa, bootstrapCa);

        using var adminKey = RSA.Create(3072);
        var adminRequest = new CertificateRequest(
            "CN=Local Bootstrap Administrator", adminKey,
            HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        var adminCsr = adminRequest.CreateSigningRequestPem();
        var adminClientId = Guid.NewGuid().ToString("N");
        using var adminCertificate = bootstrapIssuer.IssueClientCertificate(adminClientId, adminCsr);

        var retryDatabasePath = Path.Combine(testRoot, "first-admin-retry-registry.db");
        var retryStore = new ClientRegistryStore(Options.Create(new SigningServiceOptions
        {
            Registry = new SigningServiceOptions.RegistryOptions
            {
                DatabasePath = retryDatabasePath,
                BackupDirectoryPath = Path.Combine(testRoot, "retry-backups")
            }
        }));
        await retryStore.InitializeAsync();
        var bootstrapTokenHash = new string('A', 64);
        var bootstrapRequestId = Guid.NewGuid().ToString("N");
        var bootstrapCsrHash = new string('B', 64);
        var publicCertificateDer = adminCertificate.Export(X509ContentType.Cert);
        await retryStore.BootstrapFirstAdministratorWithTokenAsync(
            adminClientId, "Retry-safe First Administrator",
            adminCertificate.Thumbprint ?? string.Empty,
            adminCertificate.SerialNumber, adminCertificate.Subject, adminCertificate.Issuer,
            new DateTimeOffset(adminCertificate.NotBefore.ToUniversalTime()),
            new DateTimeOffset(adminCertificate.NotAfter.ToUniversalTime()),
            bootstrapTokenHash, bootstrapRequestId, bootstrapCsrHash, publicCertificateDer);
        var retryRecord = await retryStore.FindFirstAdminBootstrapAsync();
        Check("first-admin bootstrap stores idempotency proof and public certificate for retry",
            retryRecord is not null &&
            retryRecord.TokenHash == bootstrapTokenHash &&
            retryRecord.RequestId == bootstrapRequestId &&
            retryRecord.CsrSha256 == bootstrapCsrHash &&
            retryRecord.CertificateDer.SequenceEqual(publicCertificateDer) &&
            (await retryStore.ListClientsAsync()).Single().Roles.Contains("Admin"));

        await bootstrapStore.BootstrapFirstAdministratorAsync(
            adminClientId, "First Administrator",
            adminCertificate.Thumbprint ?? string.Empty,
            adminCertificate.SerialNumber, adminCertificate.Subject, adminCertificate.Issuer,
            new DateTimeOffset(adminCertificate.NotBefore.ToUniversalTime()),
            new DateTimeOffset(adminCertificate.NotAfter.ToUniversalTime()));

        var bootstrappedClients = await bootstrapStore.ListClientsAsync();
        var bootstrappedAuthorization = await bootstrapStore.FindCertificateAsync(
            adminCertificate.Thumbprint ?? string.Empty);
        Check("first administrator bootstrap creates Admin client and registers certificate",
            bootstrappedClients.Count == 1 &&
            bootstrappedClients[0].ClientId == adminClientId &&
            bootstrappedClients[0].Roles.Contains("Admin") &&
            bootstrappedAuthorization is { IsActive: true });

        await CheckThrows<InvalidOperationException>(
            "first administrator bootstrap is permanently closed after first client",
            () => bootstrapStore.BootstrapFirstAdministratorAsync(
                Guid.NewGuid().ToString("N"), "Second Administrator",
                adminCertificate.Thumbprint ?? string.Empty,
                adminCertificate.SerialNumber, adminCertificate.Subject, adminCertificate.Issuer,
                new DateTimeOffset(adminCertificate.NotBefore.ToUniversalTime()),
                new DateTimeOffset(adminCertificate.NotAfter.ToUniversalTime())));

        Check("rejected second bootstrap does not add another administrator",
            (await bootstrapStore.ListClientsAsync()).Count == 1);

        await CheckThrows<InvalidOperationException>(
            "sole active administrator cannot be suspended",
            () => bootstrapStore.UpdateClientStatusAsync(adminClientId, "Suspended", "registry-test"));

        await CheckThrows<InvalidOperationException>(
            "sole active administrator cannot lose Admin role",
            () => bootstrapStore.UpdateClientRolesAsync(adminClientId, ["Client"], "registry-test"));

        await CheckThrows<InvalidOperationException>(
            "sole active administrator certificate cannot be revoked",
            () => bootstrapStore.RevokeClientCertificateAsync(
                adminCertificate.Thumbprint ?? string.Empty, "Lockout test", "registry-test"));
        Check("rejected administrator certificate revocation leaves certificate active",
            (await bootstrapStore.FindCertificateAsync(
                adminCertificate.Thumbprint ?? string.Empty)) is { IsActive: true });

        var backupAdmin = await bootstrapStore.CreateClientAsync(
            "Backup Administrator", ["Admin", "Client"], "registry-test");
        var backupAdminThumbprint = new string('F', 40);
        await bootstrapStore.RegisterIssuedCertificateAsync(
            backupAdmin.ClientId, backupAdminThumbprint, "06FA78BC",
            $"CN=Medialog Client {backupAdmin.ClientId}", "CN=Medialog Issuing CA",
            notBefore, notAfter, "registry-test");
        Check("administrator certificate can be revoked when another active administrator certificate exists",
            await bootstrapStore.RevokeClientCertificateAsync(
                adminCertificate.Thumbprint ?? string.Empty, "Replacement administrator ready", "registry-test"));

        var protectedAdmin = (await bootstrapStore.ListClientsAsync())
            .Single(client => client.ClientId == adminClientId);
        Check("rejected lockout operations leave administrator unchanged",
            protectedAdmin.Status == "Active" && protectedAdmin.Roles.Contains("Admin"));

        var backup = await bootstrapStore.CreateBackupAsync();
        Check("registry backup is created and passes SQLite integrity_check",
            File.Exists(Path.Combine(Path.Combine(testRoot, "backups"), backup.FileName)) &&
            !Path.IsPathRooted(backup.FileName) && backup.SizeBytes > 0 &&
            backup.IntegrityCheck == "ok");
    }

    Console.WriteLine();
    Console.WriteLine($"Registry test result: {passed} passed, {failed} failed.");
    Console.WriteLine($"Isolated database: {databasePath}");
    return failed == 0 ? 0 : 1;
}
catch (Exception exception)
{
    Console.Error.WriteLine("FATAL: " + exception);
    return 2;
}
finally
{
    SqliteConnection.ClearAllPools();
    try
    {
        if (Directory.Exists(testRoot))
            Directory.Delete(testRoot, recursive: true);
    }
    catch (Exception cleanupException)
    {
        Console.Error.WriteLine($"WARNING: could not remove temporary test directory: {cleanupException.Message}");
    }
}
