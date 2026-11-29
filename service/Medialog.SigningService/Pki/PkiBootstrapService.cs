using System.Net;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService.Pki;

/// <summary>
/// Creates the initial Medialog PKI in the current Windows identity certificate store.
/// This bootstrap is an initial implementation: production deployment must apply the
/// separate CA identity/ACL and offline-root controls documented in SERVICE_SECURITY_DESIGN.md.
/// </summary>
public sealed class PkiBootstrapService
{
    private const string ServerAuthOid = "1.3.6.1.5.5.7.3.1";
    private readonly PkiOptions _options;

    public PkiBootstrapService(PkiOptions options)
    {
        _options = options;
    }

    public PkiInitializationResult EnsureInitialized()
    {
        ValidateOptions();

        using var store = new X509Store(StoreName.My, StoreLocation.CurrentUser);
        store.Open(OpenFlags.ReadWrite);

        var root = GetOrCreateCertificate(
            store,
            _options.RootCaSubject,
            "Medialog.SigningService.RootCA",
            isCertificateAuthority: true,
            issuer: null,
            validity: TimeSpan.FromDays(3650),
            dnsNames: []);

        var issuing = GetOrCreateCertificate(
            store,
            _options.IssuingCaSubject,
            "Medialog.SigningService.IssuingCA",
            isCertificateAuthority: true,
            issuer: root.Certificate,
            validity: TimeSpan.FromDays(1825),
            dnsNames: []);

        var server = GetOrCreateCertificate(
            store,
            _options.ServerCertificateSubject,
            "Medialog.SigningService.ServerTLS",
            isCertificateAuthority: false,
            issuer: issuing.Certificate,
            validity: TimeSpan.FromDays(_options.ServerCertificateValidityDays),
            dnsNames: _options.ServerDnsNames);

        EnsureCertificateInStore(StoreName.Root, root.Certificate);
        EnsureCertificateInStore(StoreName.CertificateAuthority, issuing.Certificate);

        return new PkiInitializationResult(
            root.Certificate,
            issuing.Certificate,
            server.Certificate,
            root.Created,
            issuing.Created,
            server.Created);
    }

    private (X509Certificate2 Certificate, bool Created) GetOrCreateCertificate(
        X509Store store,
        string subject,
        string keyName,
        bool isCertificateAuthority,
        X509Certificate2? issuer,
        TimeSpan validity,
        string[] dnsNames)
    {
        var existing = store.Certificates
            .OfType<X509Certificate2>()
            .Where(c => string.Equals(c.Subject, subject, StringComparison.OrdinalIgnoreCase))
            .Where(c => c.HasPrivateKey)
            .Where(c => DateTime.UtcNow >= c.NotBefore.ToUniversalTime() &&
                        DateTime.UtcNow <= c.NotAfter.ToUniversalTime())
            .OrderByDescending(c => c.NotAfter)
            .FirstOrDefault();

        if (existing is not null)
        {
            ValidateCertificateRole(existing, isCertificateAuthority);
            return (existing, false);
        }

        using var key = OpenOrCreateKey(keyName);
        using var rsa = new RSACng(key);

        var request = new CertificateRequest(
            subject,
            rsa,
            HashAlgorithmName.SHA256,
            RSASignaturePadding.Pkcs1);

        request.CertificateExtensions.Add(
            new X509BasicConstraintsExtension(
                isCertificateAuthority,
                hasPathLengthConstraint: isCertificateAuthority,
                pathLengthConstraint: isCertificateAuthority && issuer is null ? 1 : 0,
                critical: true));

        request.CertificateExtensions.Add(
            new X509KeyUsageExtension(
                isCertificateAuthority
                    ? X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign
                    : X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment,
                critical: true));

        request.CertificateExtensions.Add(
            new X509SubjectKeyIdentifierExtension(request.PublicKey, critical: false));

        if (!isCertificateAuthority)
        {
            var eku = new OidCollection { new Oid(ServerAuthOid) };
            request.CertificateExtensions.Add(
                new X509EnhancedKeyUsageExtension(eku, critical: false));

            var san = new SubjectAlternativeNameBuilder();
            foreach (var dnsName in dnsNames.Distinct(StringComparer.OrdinalIgnoreCase))
            {
                if (IPAddress.TryParse(dnsName, out var address))
                    san.AddIpAddress(address);
                else
                    san.AddDnsName(dnsName);
            }
            request.CertificateExtensions.Add(san.Build(critical: false));
        }

        var notBefore = DateTimeOffset.UtcNow.AddMinutes(-5);
        var notAfter = notBefore.Add(validity);
        X509Certificate2 issued;

        if (issuer is null)
        {
            issued = request.CreateSelfSigned(notBefore, notAfter);
        }
        else
        {
            using var issuerKey = issuer.GetRSAPrivateKey()
                ?? throw new InvalidOperationException(
                    $"Issuer certificate '{issuer.Subject}' has no accessible RSA private key.");

            var signatureGenerator = X509SignatureGenerator.CreateForRSA(
                issuerKey,
                RSASignaturePadding.Pkcs1);

            var publicCertificate = request.Create(
                issuer.SubjectName,
                signatureGenerator,
                notBefore,
                notAfter,
                CreateSerialNumber());

            issued = publicCertificate.CopyWithPrivateKey(rsa);
            publicCertificate.Dispose();
        }

        var issuedThumbprint = issued.Thumbprint;
        store.Add(issued);
        issued.Dispose();

        var stored = store.Certificates
            .OfType<X509Certificate2>()
            .FirstOrDefault(c => c.Thumbprint == issuedThumbprint && c.HasPrivateKey);

        if (stored is null)
        {
            issued.Dispose();
            throw new InvalidOperationException(
                $"Certificate '{subject}' was created but could not be reopened from CurrentUser\\My.");
        }

        return (stored, true);
    }

    private static void EnsureCertificateInStore(StoreName storeName, X509Certificate2 certificate)
    {
        using var trustStore = new X509Store(storeName, StoreLocation.CurrentUser);
        trustStore.Open(OpenFlags.ReadWrite);

        var exists = trustStore.Certificates
            .OfType<X509Certificate2>()
            .Any(item => string.Equals(item.Thumbprint, certificate.Thumbprint, StringComparison.OrdinalIgnoreCase));

        if (!exists)
            trustStore.Add(X509CertificateLoader.LoadCertificate(certificate.RawData));
    }

    private CngKey OpenOrCreateKey(string keyName)
    {
        try
        {
            return CngKey.Open(keyName, CngProvider.MicrosoftSoftwareKeyStorageProvider);
        }
        catch (CryptographicException)
        {
            var parameters = new CngKeyCreationParameters
            {
                Provider = CngProvider.MicrosoftSoftwareKeyStorageProvider,
                KeyUsage = CngKeyUsages.AllUsages,
                ExportPolicy = CngExportPolicies.None,
                KeyCreationOptions = CngKeyCreationOptions.None
            };

            parameters.Parameters.Add(
                new CngProperty("Length", BitConverter.GetBytes(_options.RsaKeySize), CngPropertyOptions.None));

            return CngKey.Create(CngAlgorithm.Rsa, keyName, parameters);
        }
    }

    private static byte[] CreateSerialNumber()
    {
        var serial = RandomNumberGenerator.GetBytes(16);
        serial[0] &= 0x7F;
        if (serial.All(value => value == 0))
            serial[^1] = 1;
        return serial;
    }

    private static void ValidateCertificateRole(X509Certificate2 certificate, bool isCa)
    {
        var constraints = certificate.Extensions
            .OfType<X509BasicConstraintsExtension>()
            .FirstOrDefault();

        if (constraints is null || constraints.CertificateAuthority != isCa)
            throw new InvalidOperationException(
                $"Existing certificate '{certificate.Subject}' has an unexpected Basic Constraints role.");

        var keyUsage = certificate.Extensions
            .OfType<X509KeyUsageExtension>()
            .FirstOrDefault();

        if (keyUsage is null ||
            (isCa && (keyUsage.KeyUsages & X509KeyUsageFlags.KeyCertSign) == 0) ||
            (!isCa && (keyUsage.KeyUsages & X509KeyUsageFlags.DigitalSignature) == 0))
            throw new InvalidOperationException(
                $"Existing certificate '{certificate.Subject}' has an invalid Key Usage extension.");

        if (!isCa)
        {
            var eku = certificate.Extensions
                .OfType<X509EnhancedKeyUsageExtension>()
                .FirstOrDefault();
            var hasServerAuth = eku?.EnhancedKeyUsages
                .Cast<Oid>()
                .Any(oid => oid.Value == ServerAuthOid) == true;

            if (!hasServerAuth)
                throw new InvalidOperationException(
                    "Existing Medialog server certificate does not contain serverAuth EKU.");
        }
    }

    private void ValidateOptions()
    {
        if (_options.RsaKeySize < 2048 || _options.RsaKeySize > 8192 || _options.RsaKeySize % 256 != 0)
            throw new InvalidOperationException("SigningService:Pki:RsaKeySize must be 2048..8192 and divisible by 256.");

        if (_options.ServerCertificateValidityDays is < 30 or > 825)
            throw new InvalidOperationException("SigningService:Pki:ServerCertificateValidityDays must be between 30 and 825.");

        if (_options.ServerDnsNames.Length == 0 ||
            _options.ServerDnsNames.Any(string.IsNullOrWhiteSpace))
            throw new InvalidOperationException("SigningService:Pki:ServerDnsNames must contain at least one DNS name or IP address.");
    }
}
