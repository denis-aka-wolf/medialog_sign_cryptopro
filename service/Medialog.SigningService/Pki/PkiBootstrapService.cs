using System.Formats.Asn1;
using System.Net;
using System.Net.NetworkInformation;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService.Pki;

/// <summary>
/// Creates and validates the initial Medialog PKI in the current Windows identity.
/// The Root CA key is still online in this bootstrap and must be moved to a separate
/// offline/admin identity before production deployment.
/// </summary>
public sealed class PkiBootstrapService : IServerCertificateIssuer
{
    private const string ServerAuthOid = "1.3.6.1.5.5.7.3.1";
    private const string Sha256WithRsaOid = "1.2.840.113549.1.1.11";
    private const string SubjectAltNameOid = "2.5.29.17";
    private const string CngProviderName = "Microsoft Software Key Storage Provider";

    private const string RootKeyName = "Medialog.SigningService.RootCA";
    private const string IssuingKeyName = "Medialog.SigningService.IssuingCA";
    private const string ServerKeyName = "Medialog.SigningService.ServerTLS";

    private readonly PkiOptions _options;

    public PkiBootstrapService(PkiOptions options)
    {
        _options = options ?? throw new ArgumentNullException(nameof(options));
    }

    public PkiInitializationResult EnsureInitialized()
    {
        RefreshServerDnsNames();
        ValidateOptions();

        using var store = new X509Store(StoreName.My, StoreLocation.CurrentUser);
        store.Open(OpenFlags.ReadWrite);

        var root = GetOrCreateCertificate(
            store, _options.RootCaSubject, RootKeyName,
            isCertificateAuthority: true, issuer: null, rootCertificate: null,
            validity: TimeSpan.FromDays(_options.RootCaValidityDays), dnsNames: []);
        var issuing = GetOrCreateCertificate(
            store, _options.IssuingCaSubject, IssuingKeyName,
            isCertificateAuthority: true, issuer: root.Certificate,
            rootCertificate: root.Certificate,
            validity: TimeSpan.FromDays(_options.IssuingCaValidityDays), dnsNames: []);
        PersistPublicCertificates(root.Certificate, issuing.Certificate);

        var server = GetOrCreateCertificate(
            store, _options.ServerCertificateSubject, ServerKeyName,
            isCertificateAuthority: false, issuer: issuing.Certificate,
            rootCertificate: root.Certificate,
            validity: TimeSpan.FromDays(_options.ServerCertificateValidityDays),
            dnsNames: _options.ServerDnsNames);

        return new PkiInitializationResult(
            root.Certificate, issuing.Certificate, server.Certificate,
            root.Created, issuing.Created, server.Created);
    }

    /// <summary>Issues a replacement Server TLS certificate using the existing non-exportable CNG key.</summary>
    public X509Certificate2 IssueReplacementServerCertificate(
        X509Certificate2 issuingCa, X509Certificate2 rootCa)
    {
        ArgumentNullException.ThrowIfNull(issuingCa);
        ArgumentNullException.ThrowIfNull(rootCa);
        RefreshServerDnsNames();
        ValidateOptions();
        if (!issuingCa.HasPrivateKey)
            throw new InvalidOperationException("Medialog Issuing CA private key is unavailable.");

        using var store = new X509Store(StoreName.My, StoreLocation.CurrentUser);
        store.Open(OpenFlags.ReadWrite);
        using var key = OpenOrCreateKey(ServerKeyName);
        using var rsa = new RSACng(key);
        var request = new CertificateRequest(
            _options.ServerCertificateSubject, rsa,
            HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);

        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(false, false, 0, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment, true));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(request.PublicKey, false));
        request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(
            new OidCollection { new Oid(ServerAuthOid) }, false));

        var san = new SubjectAlternativeNameBuilder();
        foreach (var name in _options.ServerDnsNames.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            if (IPAddress.TryParse(name, out var address)) san.AddIpAddress(address);
            else san.AddDnsName(name);
        }
        request.CertificateExtensions.Add(san.Build(false));

        var notBefore = DateTimeOffset.UtcNow.AddMinutes(-5);
        var requestedNotAfter = notBefore.AddDays(_options.ServerCertificateValidityDays);
        var issuerNotAfter = new DateTimeOffset(issuingCa.NotAfter.ToUniversalTime());
        var notAfter = requestedNotAfter < issuerNotAfter ? requestedNotAfter : issuerNotAfter;
        if (notAfter <= DateTimeOffset.UtcNow.AddDays(30))
            throw new InvalidOperationException("Issuing CA expires too soon to issue a Server TLS certificate with at least 30 days of validity.");

        using var issuerKey = issuingCa.GetRSAPrivateKey()
            ?? throw new InvalidOperationException("Medialog Issuing CA has no accessible RSA private key.");
        var generator = X509SignatureGenerator.CreateForRSA(issuerKey, RSASignaturePadding.Pkcs1);
        using var publicCertificate = request.Create(
            issuingCa.SubjectName, generator, notBefore, notAfter, CreateSerialNumber());
        using var withKey = publicCertificate.CopyWithPrivateKey(rsa);
        store.Add(withKey);

        var stored = store.Certificates.OfType<X509Certificate2>().FirstOrDefault(c =>
            string.Equals(c.Thumbprint, withKey.Thumbprint, StringComparison.OrdinalIgnoreCase) &&
            c.HasPrivateKey);
        if (stored is null)
            throw new InvalidOperationException("Replacement Server TLS certificate could not be reopened from CurrentUser\\My.");

        ValidateCertificate(stored, _options.ServerCertificateSubject, ServerKeyName,
            false, issuingCa, rootCa, _options.ServerDnsNames);
        return stored;
    }

    public bool RequiresServerCertificateRefresh(X509Certificate2 certificate)
    {
        ArgumentNullException.ThrowIfNull(certificate);
        RefreshServerDnsNames();
        return !HasExpectedSubjectAlternativeNames(certificate, _options.ServerDnsNames);
    }

    private static void PersistPublicCertificates(
        X509Certificate2 rootCertificate, X509Certificate2 issuingCertificate)
    {
        var directory = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
            "Medialog", "SigningService", "pki");
        Directory.CreateDirectory(directory);

        WritePublicCertificate(Path.Combine(directory, "root-ca.cer"), rootCertificate);
        WritePublicCertificate(Path.Combine(directory, "issuing-ca.cer"), issuingCertificate);
    }

    private static void WritePublicCertificate(string path, X509Certificate2 certificate)
    {
        var temporaryPath = path + ".tmp";
        File.WriteAllBytes(temporaryPath, certificate.Export(X509ContentType.Cert));
        File.Move(temporaryPath, path, overwrite: true);
    }

    private void RefreshServerDnsNames()
    {
        var names = new HashSet<string>(
            _options.ServerDnsNames.Where(value => !string.IsNullOrWhiteSpace(value))
                .Select(value => value.Trim().TrimEnd('.')),
            StringComparer.OrdinalIgnoreCase);

        // The installer stores the canonical client-facing endpoint separately from
        // the SAN collection. Always fold it into the runtime SAN set so an older,
        // partially migrated, or manually restored configuration cannot leave the
        // advertised HTTPS hostname out of the server certificate.
        var advertisedServerName = _options.AdvertisedServerName?.Trim().TrimEnd('.');
        if (!string.IsNullOrWhiteSpace(advertisedServerName))
            names.Add(advertisedServerName);

        names.Add("localhost");
        names.Add(IPAddress.Loopback.ToString());
        names.Add(Environment.MachineName);

        var hostName = Dns.GetHostName();
        if (!string.IsNullOrWhiteSpace(hostName))
            names.Add(hostName.Trim().TrimEnd('.'));

        try
        {
            var hostEntry = Dns.GetHostEntry(hostName);
            if (!string.IsNullOrWhiteSpace(hostEntry.HostName))
                names.Add(hostEntry.HostName.Trim().TrimEnd('.'));
            foreach (var alias in hostEntry.Aliases)
                if (!string.IsNullOrWhiteSpace(alias))
                    names.Add(alias.Trim().TrimEnd('.'));
        }
        catch (System.Net.Sockets.SocketException)
        {
            // DNS suffix lookup is optional; the machine name and interface IPs remain usable.
        }

        foreach (var networkInterface in NetworkInterface.GetAllNetworkInterfaces())
        {
            if (networkInterface.OperationalStatus != OperationalStatus.Up ||
                networkInterface.NetworkInterfaceType == NetworkInterfaceType.Loopback)
                continue;

            try
            {
                foreach (var unicast in networkInterface.GetIPProperties().UnicastAddresses)
                {
                    var address = unicast.Address;
                    if (address.AddressFamily != System.Net.Sockets.AddressFamily.InterNetwork ||
                        IPAddress.IsLoopback(address))
                        continue;

                    var bytes = address.GetAddressBytes();
                    if (bytes[0] == 0 || bytes[0] == 127 || bytes[0] == 169 && bytes[1] == 254 ||
                        bytes[0] >= 224)
                        continue;

                    names.Add(address.ToString());
                }
            }
            catch (NetworkInformationException)
            {
                // A network adapter may disappear while the interface list is being inspected.
            }
        }

        _options.ServerDnsNames = names.OrderBy(value => value, StringComparer.OrdinalIgnoreCase).ToArray();
    }

    private (X509Certificate2 Certificate, bool Created) GetOrCreateCertificate(
        X509Store store,
        string subject,
        string keyName,
        bool isCertificateAuthority,
        X509Certificate2? issuer,
        X509Certificate2? rootCertificate,
        TimeSpan validity,
        string[] dnsNames)
    {
        var matches = store.Certificates
            .OfType<X509Certificate2>()
            .Where(c => string.Equals(c.Subject, subject, StringComparison.OrdinalIgnoreCase))
            .OrderByDescending(c => c.NotAfter)
            .ToArray();

        if (matches.Length > 1 && isCertificateAuthority)
            throw new InvalidOperationException(
                $"More than one CA certificate with subject '{subject}' exists in CurrentUser\\My. Resolve the ambiguity manually.");

        foreach (var existing in matches)
        {
            // An existing leaf certificate may predate a newly discovered network interface.
            // Keep the non-exportable key, but issue a replacement leaf with the complete SAN set.
            if (!isCertificateAuthority &&
                DateTime.UtcNow > existing.NotAfter.ToUniversalTime())
                continue;

            try
            {
                ValidateCertificate(
                    existing, subject, keyName, isCertificateAuthority,
                    issuer, rootCertificate, dnsNames);
                return (existing, false);
            }
            catch (InvalidOperationException ex) when (
                !isCertificateAuthority &&
                ex.Message.StartsWith("Server certificate SAN does not match",
                    StringComparison.Ordinal))
            {
                // All other certificate properties were validated before the SAN check.
                // Continue below and issue a new leaf certificate using the same CNG key.
            }
        }

        using var key = OpenOrCreateKey(keyName);
        using var rsa = new RSACng(key);

        var request = new CertificateRequest(
            subject, rsa, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);

        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(
            isCertificateAuthority,
            hasPathLengthConstraint: isCertificateAuthority,
            pathLengthConstraint: isCertificateAuthority ? (issuer is null ? 1 : 0) : 0,
            critical: true));

        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            isCertificateAuthority
                ? X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign
                : X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment,
            critical: true));

        request.CertificateExtensions.Add(
            new X509SubjectKeyIdentifierExtension(request.PublicKey, critical: false));

        if (!isCertificateAuthority)
        {
            request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(
                new OidCollection { new Oid(ServerAuthOid) }, critical: false));

            var san = new SubjectAlternativeNameBuilder();
            foreach (var name in dnsNames.Distinct(StringComparer.OrdinalIgnoreCase))
            {
                if (IPAddress.TryParse(name, out var address))
                    san.AddIpAddress(address);
                else
                    san.AddDnsName(name);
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
                issuerKey, RSASignaturePadding.Pkcs1);

            using var publicCertificate = request.Create(
                issuer.SubjectName, signatureGenerator,
                notBefore, notAfter, CreateSerialNumber());

            issued = publicCertificate.CopyWithPrivateKey(rsa);
        }

        using (issued)
        {
            store.Add(issued);
            var thumbprint = issued.Thumbprint;
            var stored = store.Certificates
                .OfType<X509Certificate2>()
                .FirstOrDefault(c =>
                    string.Equals(c.Thumbprint, thumbprint, StringComparison.OrdinalIgnoreCase)
                    && c.HasPrivateKey);

            if (stored is null)
                throw new InvalidOperationException(
                    $"Certificate '{subject}' was created but could not be reopened from CurrentUser\\My.");

            ValidateCertificate(
                stored, subject, keyName, isCertificateAuthority,
                issuer, rootCertificate, dnsNames);
            return (stored, true);
        }
    }

    private void ValidateCertificate(
        X509Certificate2 certificate,
        string expectedSubject,
        string expectedKeyName,
        bool isCa,
        X509Certificate2? issuer,
        X509Certificate2? rootCertificate,
        string[] expectedDnsNames)
    {
        var now = DateTime.UtcNow;
        if (now < certificate.NotBefore.ToUniversalTime() ||
            now > certificate.NotAfter.ToUniversalTime())
            throw new InvalidOperationException(
                $"Existing certificate '{certificate.Subject}' is outside its validity period. Automatic CA or server certificate rotation is intentionally disabled.");

        if (!string.Equals(certificate.Subject, expectedSubject, StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException($"Certificate subject mismatch. Expected '{expectedSubject}'.");

        if (!certificate.HasPrivateKey)
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' has no private key. Refusing to generate a replacement automatically.");

        if (!string.Equals(certificate.SignatureAlgorithm.Value, Sha256WithRsaOid, StringComparison.Ordinal))
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' must use SHA-256 with RSA.");

        var constraints = certificate.Extensions
            .OfType<X509BasicConstraintsExtension>()
            .FirstOrDefault();

        var expectedPathLength = isCa ? (issuer is null ? 1 : 0) : 0;
        if (constraints is null ||
            constraints.CertificateAuthority != isCa ||
            (isCa && (!constraints.HasPathLengthConstraint ||
                      constraints.PathLengthConstraint != expectedPathLength)) ||
            (!isCa && constraints.HasPathLengthConstraint))
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' has invalid Basic Constraints.");

        var keyUsage = certificate.Extensions
            .OfType<X509KeyUsageExtension>()
            .FirstOrDefault();

        var requiredUsage = isCa
            ? X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign
            : X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment;

        if (keyUsage is null || (keyUsage.KeyUsages & requiredUsage) != requiredUsage)
            throw new InvalidOperationException($"Certificate '{expectedSubject}' has invalid Key Usage.");

        using var publicKey = certificate.GetRSAPublicKey()
            ?? throw new InvalidOperationException($"Certificate '{expectedSubject}' does not contain an RSA public key.");

        if (publicKey.KeySize != _options.RsaKeySize)
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' has RSA key size {publicKey.KeySize}; expected {_options.RsaKeySize}.");

        using var privateKey = certificate.GetRSAPrivateKey();
        if (privateKey is not RSACng cngPrivateKey)
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' must use a Windows CNG RSA private key.");

        if (!string.Equals(cngPrivateKey.Key.KeyName, expectedKeyName, StringComparison.Ordinal))
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' is bound to an unexpected CNG key. Expected key name '{expectedKeyName}'.");

        if (!string.Equals(cngPrivateKey.Key.Provider?.Provider, CngProviderName, StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                $"Certificate '{expectedSubject}' is not stored by the Microsoft Software KSP.");

        if (cngPrivateKey.Key.ExportPolicy != CngExportPolicies.None)
            throw new InvalidOperationException(
                $"Private key '{expectedKeyName}' is exportable. Medialog CA and server keys must be non-exportable.");

        if (issuer is null)
        {
            if (!certificate.SubjectName.RawData.SequenceEqual(certificate.IssuerName.RawData))
                throw new InvalidOperationException("Medialog Root CA must be self-issued.");
            ValidateChain(certificate, certificate, expectedChain: [certificate.Thumbprint],
                requireServerAuth: false, additionalCertificates: []);
        }
        else
        {
            if (!certificate.IssuerName.RawData.SequenceEqual(issuer.SubjectName.RawData))
                throw new InvalidOperationException(
                    $"Certificate '{expectedSubject}' has an unexpected issuer. Expected '{issuer.Subject}'.");

            var root = rootCertificate
                ?? throw new InvalidOperationException("Root CA certificate is required to validate the Medialog chain.");

            var expectedChain = isCa
                ? new[] { certificate.Thumbprint, root.Thumbprint }
                : new[] { certificate.Thumbprint, issuer.Thumbprint, root.Thumbprint };

            ValidateChain(certificate, root, expectedChain,
                requireServerAuth: !isCa, additionalCertificates: [issuer]);
        }

        if (!isCa)
        {
            var eku = certificate.Extensions
                .OfType<X509EnhancedKeyUsageExtension>()
                .FirstOrDefault();
            var hasServerAuth = eku?.EnhancedKeyUsages
                .Cast<Oid>()
                .Any(oid => oid.Value == ServerAuthOid) == true;

            if (!hasServerAuth)
                throw new InvalidOperationException("Medialog server certificate does not contain serverAuth EKU.");

            ValidateSubjectAlternativeNames(certificate, expectedDnsNames);
        }
    }

    private static void ValidateChain(
        X509Certificate2 certificate,
        X509Certificate2 rootCertificate,
        string[] expectedChain,
        bool requireServerAuth,
        IEnumerable<X509Certificate2> additionalCertificates)
    {
        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(rootCertificate);
        foreach (var additionalCertificate in additionalCertificates)
            chain.ChainPolicy.ExtraStore.Add(additionalCertificate);
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
        chain.ChainPolicy.VerificationFlags = X509VerificationFlags.NoFlag;
        chain.ChainPolicy.DisableCertificateDownloads = true;
        chain.ChainPolicy.VerificationTime = DateTime.UtcNow;

        if (requireServerAuth)
            chain.ChainPolicy.ApplicationPolicy.Add(new Oid(ServerAuthOid));

        if (!ReferenceEquals(certificate, rootCertificate))
            chain.ChainPolicy.ExtraStore.Add(rootCertificate);

        if (!chain.Build(certificate))
        {
            var statuses = string.Join("; ", chain.ChainStatus.Select(s =>
                $"{s.Status}: {s.StatusInformation.Trim()}"));
            throw new InvalidOperationException(
                $"Certificate chain validation failed for '{certificate.Subject}': {statuses}");
        }

        var actual = chain.ChainElements
            .Cast<X509ChainElement>()
            .Select(element => element.Certificate.Thumbprint)
            .ToArray();

        if (actual.Length != expectedChain.Length ||
            !actual.SequenceEqual(expectedChain, StringComparer.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                $"Certificate '{certificate.Subject}' does not chain directly to the expected Medialog Root CA.");
    }

    private static bool HasExpectedSubjectAlternativeNames(
        X509Certificate2 certificate,
        IEnumerable<string> expectedNames)
    {
        var extension = certificate.Extensions
            .Cast<X509Extension>()
            .FirstOrDefault(item => item.Oid?.Value == SubjectAltNameOid);
        if (extension is null)
            return false;

        var actualNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var reader = new AsnReader(extension.RawData, AsnEncodingRules.DER);
        var sequence = reader.ReadSequence();

        while (sequence.HasData)
        {
            var tag = sequence.PeekTag();
            if (tag.TagClass != TagClass.ContextSpecific)
            {
                sequence.ReadEncodedValue();
                continue;
            }

            if (tag.TagValue == 2)
            {
                actualNames.Add(sequence.ReadCharacterString(
                    UniversalTagNumber.IA5String, new Asn1Tag(TagClass.ContextSpecific, 2)));
            }
            else if (tag.TagValue == 7)
            {
                actualNames.Add(new IPAddress(sequence.ReadOctetString(
                    new Asn1Tag(TagClass.ContextSpecific, 7))).ToString());
            }
            else
            {
                sequence.ReadEncodedValue();
            }
        }

        var expected = new HashSet<string>(expectedNames, StringComparer.OrdinalIgnoreCase);
        return actualNames.SetEquals(expected);
    }

    private static void ValidateSubjectAlternativeNames(
        X509Certificate2 certificate,
        IEnumerable<string> expectedNames)
    {
        if (!HasExpectedSubjectAlternativeNames(certificate, expectedNames))
            throw new InvalidOperationException(
                $"Server certificate SAN does not match SigningService:Pki:ServerDnsNames. Expected [{string.Join(", ", expectedNames)}].");
    }

    private CngKey OpenOrCreateKey(string keyName)
    {
        var provider = CngProvider.MicrosoftSoftwareKeyStorageProvider;
        if (CngKey.Exists(keyName, provider))
            return CngKey.Open(keyName, provider);

        var parameters = new CngKeyCreationParameters
        {
            Provider = provider,
            KeyUsage = CngKeyUsages.AllUsages,
            ExportPolicy = CngExportPolicies.None,
            KeyCreationOptions = CngKeyCreationOptions.None
        };
        parameters.Parameters.Add(new CngProperty(
            "Length", BitConverter.GetBytes(_options.RsaKeySize), CngPropertyOptions.None));

        try
        {
            return CngKey.Create(CngAlgorithm.Rsa, keyName, parameters);
        }
        catch (CryptographicException) when (CngKey.Exists(keyName, provider))
        {
            // Another service start may have created the named key concurrently.
            return CngKey.Open(keyName, provider);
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

    private void ValidateOptions()
    {
        if (_options.RsaKeySize < 2048 || _options.RsaKeySize > 8192 || _options.RsaKeySize % 256 != 0)
            throw new InvalidOperationException("SigningService:Pki:RsaKeySize must be 2048..8192 and divisible by 256.");

        if (_options.ServerCertificateValidityDays is < 30 or > 10950)
            throw new InvalidOperationException("SigningService:Pki:ServerCertificateValidityDays must be between 30 and 10950.");

        if (_options.RootCaValidityDays is < 365 or > 10950)
            throw new InvalidOperationException("SigningService:Pki:RootCaValidityDays must be between 365 and 10950.");

        if (_options.IssuingCaValidityDays is < 365 or > 7300)
            throw new InvalidOperationException("SigningService:Pki:IssuingCaValidityDays must be between 365 and 7300.");

        if (_options.ClientCertificateValidityDays is < 30 or > 397)
            throw new InvalidOperationException("SigningService:Pki:ClientCertificateValidityDays must be between 30 and 397.");

        if (_options.ServerDnsNames.Length == 0 ||
            _options.ServerDnsNames.Any(string.IsNullOrWhiteSpace))
            throw new InvalidOperationException("SigningService:Pki:ServerDnsNames must contain at least one DNS name or IP address.");
    }
}
