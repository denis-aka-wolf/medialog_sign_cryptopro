using Medialog.SigningService;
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
    Check("audit entries have actor and target", audit.All(item => item.Actor == "registry-test" && !string.IsNullOrWhiteSpace(item.TargetId)));
    Check("audit limit is bounded and returns available entries", (await store.ListAuditAsync(1)).Count == 1);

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
