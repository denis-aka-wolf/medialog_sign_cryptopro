using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using Medialog.SigningService.Pki;
using Microsoft.Extensions.Logging;

internal static class Program
{
    private static int _passed;
    private static int _failed;

    private static async Task<int> Main()
    {
        var testRoot = Path.Combine(Path.GetTempPath(), "MedialogPkiLifecycleTests", Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(testRoot);

        using var loggerFactory = LoggerFactory.Create(_ => { });
        using var rootCa = CreateRootCa();
        using var issuingCa = CreateIssuingCa(rootCa);
        using var initialServer = CreateServerCertificate(issuingCa, "CN=Medialog Signing Service");
        var initialization = new PkiInitializationResult(
            rootCa, issuingCa, initialServer, false, false, false);
        X509Certificate2? rotatedCertificate = null;

        try
        {
            var statePath = Path.Combine(testRoot, "lifecycle-state.json");
            var options = CreateOptions(statePath);

            var issuer = new TestCertificateIssuer();
            using (var manager = new PkiLifecycleManager(
                options, initialization, issuer, loggerFactory.CreateLogger<PkiLifecycleManager>()))
            {
                var before = manager.CurrentServerCertificate.Thumbprint;
                var result = await manager.RotateServerCertificateAsync("pki-test", force: true);
                rotatedCertificate = manager.CurrentServerCertificate;

                Check("forced rotation returns ROTATED", result.Rotated && result.Code == "ROTATED");
                Check("rotation changes active Server TLS thumbprint",
                    !string.Equals(before, result.Thumbprint, StringComparison.OrdinalIgnoreCase));
                Check("replacement certificate is signed by the test Issuing CA",
                    VerifyChain(rotatedCertificate, issuingCa, rootCa));
                Check("rotation history records previous and new thumbprints",
                    manager.GetStatus().History.Count == 1 &&
                    manager.GetStatus().History[0].PreviousThumbprint == before &&
                    manager.GetStatus().History[0].NewThumbprint == result.Thumbprint);
                Check("lifecycle state is persisted", File.Exists(statePath));
            }

            using (var restoredManager = new PkiLifecycleManager(
                options, initialization, new TestCertificateIssuer(),
                loggerFactory.CreateLogger<PkiLifecycleManager>()))
            {
                Check("rotation history is restored after manager recreation",
                    restoredManager.GetStatus().History.Count == 1 &&
                    restoredManager.GetStatus().History[0].NewThumbprint == rotatedCertificate!.Thumbprint);
            }

            var noOpIssuer = new TestCertificateIssuer();
            using (var noOpManager = new PkiLifecycleManager(
                options, initialization, noOpIssuer, loggerFactory.CreateLogger<PkiLifecycleManager>()))
            {
                var result = await noOpManager.RotateServerCertificateAsync("pki-test", force: false);
                Check("rotation outside renewal window returns NOT_DUE",
                    !result.Rotated && result.Code == "NOT_DUE");
                Check("NOT_DUE does not issue a replacement certificate", noOpIssuer.CallCount == 0);
            }

            using var expiringServer = CreateServerCertificate(
                issuingCa, "CN=Medialog Signing Service", validityDays: 10);
            var expiringInitialization = new PkiInitializationResult(
                rootCa, issuingCa, expiringServer, false, false, false);
            var automaticOptions = CreateOptions(Path.Combine(testRoot, "automatic-state.json"));
            automaticOptions.Lifecycle.Enabled = true;
            var automaticIssuer = new TestCertificateIssuer();
            using (var automaticManager = new PkiLifecycleManager(
                automaticOptions, expiringInitialization, automaticIssuer,
                loggerFactory.CreateLogger<PkiLifecycleManager>()))
            {
                await automaticManager.StartAsync(CancellationToken.None);
                await WaitUntilAsync(
                    () => automaticManager.GetStatus().History.Count == 1 &&
                          automaticManager.CurrentServerCertificate.Thumbprint != expiringServer.Thumbprint,
                    TimeSpan.FromSeconds(5));
                var automaticStatus = automaticManager.GetStatus();
                Check("background lifecycle rotates an expiring certificate at startup",
                    automaticStatus.History.Count == 1 &&
                    automaticStatus.ServerTlsThumbprint != expiringServer.Thumbprint);
                Check("automatic rotation updates the active certificate reference",
                    automaticManager.CurrentServerCertificate.Thumbprint == automaticStatus.ServerTlsThumbprint);
                await automaticManager.StopAsync(CancellationToken.None);
            }

            var sanRefreshIssuer = new TestCertificateIssuer(refreshRequired: true);
            using (var sanRefreshManager = new PkiLifecycleManager(
                options, initialization, sanRefreshIssuer,
                loggerFactory.CreateLogger<PkiLifecycleManager>()))
            {
                var before = sanRefreshManager.CurrentServerCertificate.Thumbprint;
                var result = await sanRefreshManager.RotateServerCertificateAsync(
                    "network-change-test", force: false);
                Check("SAN change rotates a certificate before its expiry window",
                    result.Rotated && result.Code == "ROTATED");
                Check("SAN refresh invokes the certificate issuer",
                    sanRefreshIssuer.CallCount == 1);
                Check("SAN refresh replaces the active certificate",
                    sanRefreshManager.CurrentServerCertificate.Thumbprint != before);
            }

            var failingIssuer = new TestCertificateIssuer(throwOnIssue: true);
            using (var failingManager = new PkiLifecycleManager(
                options, initialization, failingIssuer, loggerFactory.CreateLogger<PkiLifecycleManager>()))
            {
                var before = failingManager.CurrentServerCertificate.Thumbprint;
                try
                {
                    await failingManager.RotateServerCertificateAsync("pki-test", force: true);
                    Check("issuer failure propagates as an error", false);
                }
                catch (InvalidOperationException)
                {
                    Check("issuer failure propagates as an error", true);
                }

                Check("issuer failure leaves active certificate unchanged",
                    failingManager.CurrentServerCertificate.Thumbprint == before);
                Check("issuer failure is exposed in lifecycle status",
                    !string.IsNullOrWhiteSpace(failingManager.GetStatus().LastError));
            }

            Console.WriteLine();
            Console.WriteLine($"PKI lifecycle test result: {_passed} passed, {_failed} failed.");
            Console.WriteLine($"Isolated test directory: {testRoot}");
            return _failed == 0 ? 0 : 1;
        }
        catch (Exception exception)
        {
            Console.Error.WriteLine("FATAL: " + exception);
            return 2;
        }
        finally
        {
            rotatedCertificate?.Dispose();
            try
            {
                if (Directory.Exists(testRoot))
                    Directory.Delete(testRoot, recursive: true);
            }
            catch (Exception exception)
            {
                Console.Error.WriteLine($"WARNING: test directory cleanup failed: {exception.Message}");
            }
        }
    }

    private static PkiOptions CreateOptions(string statePath) => new()
    {
        ServerCertificateValidityDays = 365,
        ServerDnsNames = ["localhost"],
        Lifecycle = new PkiOptions.PkiLifecycleOptions
        {
            Enabled = false,
            RenewalLeadTimeDays = 30,
            CheckIntervalHours = 6,
            StatePath = statePath
        }
    };

    private static X509Certificate2 CreateRootCa()
    {
        using var key = RSA.Create(2048);
        var request = new CertificateRequest(
            "CN=Medialog PKI Lifecycle Test Root", key,
            HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, true, 1, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(request.PublicKey, false));
        return request.CreateSelfSigned(DateTimeOffset.UtcNow.AddDays(-1), DateTimeOffset.UtcNow.AddDays(730));
    }

    private static X509Certificate2 CreateIssuingCa(X509Certificate2 rootCa)
    {
        using var key = RSA.Create(2048);
        var request = new CertificateRequest(
            "CN=Medialog PKI Lifecycle Test Issuing", key,
            HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, true, 0, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(request.PublicKey, false));

        using var issuerKey = rootCa.GetRSAPrivateKey()!;
        var generator = X509SignatureGenerator.CreateForRSA(issuerKey, RSASignaturePadding.Pkcs1);
        using var publicCertificate = request.Create(
            rootCa.SubjectName, generator, DateTimeOffset.UtcNow.AddMinutes(-5),
            DateTimeOffset.UtcNow.AddDays(365), RandomNumberGenerator.GetBytes(16));
        return publicCertificate.CopyWithPrivateKey(key);
    }

    private static X509Certificate2 CreateServerCertificate(
        X509Certificate2 issuingCa, string subject, int validityDays = 365)
    {
        using var key = RSA.Create(2048);
        var request = new CertificateRequest(
            subject, key, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(false, false, 0, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment, true));
        request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(
            new OidCollection { new("1.3.6.1.5.5.7.3.1") }, false));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(request.PublicKey, false));
        var san = new SubjectAlternativeNameBuilder();
        san.AddDnsName("localhost");
        request.CertificateExtensions.Add(san.Build());

        using var issuerKey = issuingCa.GetRSAPrivateKey()!;
        var generator = X509SignatureGenerator.CreateForRSA(issuerKey, RSASignaturePadding.Pkcs1);
        using var publicCertificate = request.Create(
            issuingCa.SubjectName, generator, DateTimeOffset.UtcNow.AddMinutes(-5),
            DateTimeOffset.UtcNow.AddDays(validityDays), RandomNumberGenerator.GetBytes(16));
        return publicCertificate.CopyWithPrivateKey(key);
    }

    private static bool VerifyChain(
        X509Certificate2 certificate, X509Certificate2 issuingCa, X509Certificate2 rootCa)
    {
        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(rootCa);
        chain.ChainPolicy.ExtraStore.Add(issuingCa);
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
        chain.ChainPolicy.VerificationFlags = X509VerificationFlags.NoFlag;
        return chain.Build(certificate) &&
               chain.ChainElements.Count == 3 &&
               chain.ChainElements[1].Certificate.Thumbprint == issuingCa.Thumbprint &&
               chain.ChainElements[2].Certificate.Thumbprint == rootCa.Thumbprint;
    }

    private static async Task WaitUntilAsync(Func<bool> condition, TimeSpan timeout)
    {
        var deadline = DateTime.UtcNow + timeout;
        while (!condition())
        {
            if (DateTime.UtcNow >= deadline)
                break;

            await Task.Delay(TimeSpan.FromMilliseconds(25));
        }
    }

    private static void Check(string name, bool condition)
    {
        if (condition)
        {
            Console.WriteLine($"PASS: {name}");
            _passed++;
        }
        else
        {
            Console.WriteLine($"FAIL: {name}");
            _failed++;
        }
    }
}

internal sealed class TestCertificateIssuer(bool throwOnIssue = false, bool refreshRequired = false) : IServerCertificateIssuer
{
    public int CallCount { get; private set; }

    public bool RequiresServerCertificateRefresh(X509Certificate2 certificate) => refreshRequired;

    public X509Certificate2 IssueReplacementServerCertificate(
        X509Certificate2 issuingCa, X509Certificate2 rootCa)
    {
        CallCount++;
        if (throwOnIssue)
            throw new InvalidOperationException("Simulated test issuer failure.");

        return ProgramTestCertificateFactory.Create(issuingCa);
    }
}

internal static class ProgramTestCertificateFactory
{
    public static X509Certificate2 Create(X509Certificate2 issuingCa)
    {
        using var key = RSA.Create(2048);
        var request = new CertificateRequest(
            "CN=Medialog Signing Service", key,
            HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(false, false, 0, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment, true));
        request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(
            new OidCollection { new("1.3.6.1.5.5.7.3.1") }, false));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(request.PublicKey, false));
        var san = new SubjectAlternativeNameBuilder();
        san.AddDnsName("localhost");
        request.CertificateExtensions.Add(san.Build());

        using var issuerKey = issuingCa.GetRSAPrivateKey()!;
        var generator = X509SignatureGenerator.CreateForRSA(issuerKey, RSASignaturePadding.Pkcs1);
        using var publicCertificate = request.Create(
            issuingCa.SubjectName, generator, DateTimeOffset.UtcNow.AddMinutes(-5),
            DateTimeOffset.UtcNow.AddDays(365), RandomNumberGenerator.GetBytes(16));
        return publicCertificate.CopyWithPrivateKey(key);
    }
}
