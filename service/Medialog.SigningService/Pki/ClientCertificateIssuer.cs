using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService.Pki;

/// <summary>
/// Issues a narrowly-scoped TLS client certificate from a PKCS#10 request.
/// CSR-supplied subject names and extensions are deliberately ignored.
/// </summary>
public sealed class ClientCertificateIssuer
{
    private const string RsaEncryptionOid = "1.2.840.113549.1.1.1";
    private const string ClientAuthOid = "1.3.6.1.5.5.7.3.2";
    private const string Sha256WithRsaOid = "1.2.840.113549.1.1.11";
    private readonly X509Certificate2 _issuingCa;
    private readonly X509Certificate2 _rootCa;
    private readonly int _validityDays;
    private readonly int _minimumRsaKeySize;

    public ClientCertificateIssuer(
        X509Certificate2 issuingCa,
        X509Certificate2 rootCa,
        int validityDays = 365,
        int minimumRsaKeySize = 3072)
    {
        _issuingCa = issuingCa ?? throw new ArgumentNullException(nameof(issuingCa));
        _rootCa = rootCa ?? throw new ArgumentNullException(nameof(rootCa));

        if (validityDays is < 30 or > 397)
            throw new ArgumentOutOfRangeException(nameof(validityDays), "Client certificate validity must be 30..397 days.");
        if (minimumRsaKeySize is < 2048 or > 4096 || minimumRsaKeySize % 256 != 0)
            throw new ArgumentOutOfRangeException(nameof(minimumRsaKeySize));

        _validityDays = validityDays;
        _minimumRsaKeySize = minimumRsaKeySize;
        ValidateIssuingCa();
    }

    public X509Certificate2 IssueClientCertificate(string clientId, string csrPem)
    {
        if (!Guid.TryParseExact(clientId, "N", out _))
            throw new ArgumentException("ClientId must be a 32-character registry identifier.", nameof(clientId));
        if (string.IsNullOrWhiteSpace(csrPem) || csrPem.Length > 64 * 1024)
            throw new ArgumentException("CSR must contain 1..65536 characters.", nameof(csrPem));

        var csr = LoadSigningRequest(csrPem);

        if (!string.Equals(csr.PublicKey.Oid.Value, RsaEncryptionOid, StringComparison.Ordinal))
            throw new ArgumentException("The initial client certificate profile accepts RSA public keys only.", nameof(csrPem));

        using var publicKey = csr.PublicKey.GetRSAPublicKey()
            ?? throw new ArgumentException("CSR does not contain a valid RSA public key.", nameof(csrPem));
        if (publicKey.KeySize < _minimumRsaKeySize || publicKey.KeySize > 4096)
            throw new ArgumentException(
                $"Client RSA key size must be {_minimumRsaKeySize}..4096 bits.", nameof(csrPem));

        // Do not copy CSR subject, SAN, Basic Constraints, Key Usage or EKU.
        // The server assigns the subject and all certificate extensions from policy.
        var request = new CertificateRequest(
            new X500DistinguishedName($"CN=Medialog Client {clientId}"),
            csr.PublicKey,
            HashAlgorithmName.SHA256,
            RSASignaturePadding.Pkcs1);

        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(
            certificateAuthority: false, hasPathLengthConstraint: false,
            pathLengthConstraint: 0, critical: true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.DigitalSignature, critical: true));
        request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(
            new OidCollection { new Oid(ClientAuthOid) }, critical: true));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(
            request.PublicKey, critical: false));

        using var issuerKey = _issuingCa.GetRSAPrivateKey()
            ?? throw new InvalidOperationException("Medialog Issuing CA has no accessible RSA private key.");
        var signatureGenerator = X509SignatureGenerator.CreateForRSA(
            issuerKey, RSASignaturePadding.Pkcs1);

        var notBefore = DateTimeOffset.UtcNow.AddMinutes(-5);
        var requestedNotAfter = notBefore.AddDays(_validityDays);
        var issuerNotAfter = new DateTimeOffset(_issuingCa.NotAfter.ToUniversalTime());
        var notAfter = requestedNotAfter < issuerNotAfter ? requestedNotAfter : issuerNotAfter;
        if (notAfter <= DateTimeOffset.UtcNow.AddDays(30))
            throw new InvalidOperationException("Issuing CA expires too soon to issue a client certificate with at least 30 days of validity.");
        var certificate = request.Create(
            _issuingCa.SubjectName, signatureGenerator,
            notBefore, notAfter, CreateSerialNumber());

        try
        {
            ValidateIssuedCertificate(certificate, clientId);
            return certificate;
        }
        catch
        {
            certificate.Dispose();
            throw;
        }
    }

    /// <summary>
    /// Issues a client certificate and creates its RSA key pair on the service.
    /// The returned certificate includes the private key and is intended to be exported
    /// immediately into a password-protected PKCS#12 container for client enrollment.
    /// </summary>
    public X509Certificate2 IssueClientCertificateWithPrivateKey(string clientId)
    {
        if (!Guid.TryParseExact(clientId, "N", out _))
            throw new ArgumentException("ClientId must be a 32-character registry identifier.", nameof(clientId));

        using var clientKey = RSA.Create(3072);
        var request = new CertificateRequest(
            new X500DistinguishedName($"CN=Medialog Client {clientId}"),
            clientKey,
            HashAlgorithmName.SHA256,
            RSASignaturePadding.Pkcs1);

        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(
            certificateAuthority: false, hasPathLengthConstraint: false,
            pathLengthConstraint: 0, critical: true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.DigitalSignature, critical: true));
        request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(
            new OidCollection { new Oid(ClientAuthOid) }, critical: true));
        request.CertificateExtensions.Add(new X509SubjectKeyIdentifierExtension(
            request.PublicKey, critical: false));

        using var issuerKey = _issuingCa.GetRSAPrivateKey()
            ?? throw new InvalidOperationException("Medialog Issuing CA has no accessible RSA private key.");
        var signatureGenerator = X509SignatureGenerator.CreateForRSA(
            issuerKey, RSASignaturePadding.Pkcs1);

        var notBefore = DateTimeOffset.UtcNow.AddMinutes(-5);
        var requestedNotAfter = notBefore.AddDays(_validityDays);
        var issuerNotAfter = new DateTimeOffset(_issuingCa.NotAfter.ToUniversalTime());
        var notAfter = requestedNotAfter < issuerNotAfter ? requestedNotAfter : issuerNotAfter;
        if (notAfter <= DateTimeOffset.UtcNow.AddDays(30))
            throw new InvalidOperationException("Issuing CA expires too soon to issue a client certificate with at least 30 days of validity.");

        using var publicCertificate = request.Create(
            _issuingCa.SubjectName, signatureGenerator,
            notBefore, notAfter, CreateSerialNumber());
        var certificate = publicCertificate.CopyWithPrivateKey(clientKey);
        try
        {
            ValidateIssuedCertificate(certificate, clientId);
            if (!certificate.HasPrivateKey)
                throw new InvalidOperationException("Generated client certificate does not contain its private key.");
            return certificate;
        }
        catch
        {
            certificate.Dispose();
            throw;
        }
    }

    private static CertificateRequest LoadSigningRequest(string csrText)
    {
        const string standardLabel = "CERTIFICATE REQUEST";
        const string legacyLabel = "NEW CERTIFICATE REQUEST";

        Exception? pemError = null;
        try
        {
            return CertificateRequest.LoadSigningRequestPem(
                csrText, HashAlgorithmName.SHA256,
                CertificateRequestLoadOptions.Default, RSASignaturePadding.Pkcs1);
        }
        catch (Exception exception) when (exception is CryptographicException or ArgumentException)
        {
            pemError = exception;
        }

        // certreq.exe commonly emits the legacy NEW CERTIFICATE REQUEST PEM label.
        // If PEM loading fails, decode its Base64 body and retry as ASN.1 DER.
        if (PemEncoding.TryFind(csrText.AsSpan(), out var fields))
        {
            var label = csrText[fields.Label];
            if (label is standardLabel or legacyLabel)
            {
                try
                {
                    var base64 = csrText[fields.Base64Data];
                    var der = Convert.FromBase64String(base64);
                    return CertificateRequest.LoadSigningRequest(
                        der, HashAlgorithmName.SHA256,
                        CertificateRequestLoadOptions.Default, RSASignaturePadding.Pkcs1);
                }
                catch (Exception exception) when (exception is CryptographicException or ArgumentException or FormatException)
                {
                    throw new ArgumentException(
                        "CSR could not be loaded as PEM or DER, or its proof-of-possession signature is invalid.",
                        nameof(csrText), new AggregateException(pemError!, exception));
                }
            }
        }

        // Also accept a raw DER CSR supplied as UTF-8 text is not meaningful;
        // the public API receives text, so binary DER must be transported as PEM.
        throw new ArgumentException(
            "CSR is not a supported PEM-encoded PKCS#10 request.",
            nameof(csrText), pemError);
    }

    private void ValidateIssuingCa()
    {
        if (!_issuingCa.HasPrivateKey)
            throw new InvalidOperationException("Medialog Issuing CA private key is unavailable.");
        if (!string.Equals(_issuingCa.SignatureAlgorithm.Value, Sha256WithRsaOid, StringComparison.Ordinal))
            throw new InvalidOperationException("Medialog Issuing CA must use SHA-256 with RSA.");

        var constraints = _issuingCa.Extensions.OfType<X509BasicConstraintsExtension>().FirstOrDefault();
        var usage = _issuingCa.Extensions.OfType<X509KeyUsageExtension>().FirstOrDefault();
        if (constraints?.CertificateAuthority != true ||
            usage is null || (usage.KeyUsages & X509KeyUsageFlags.KeyCertSign) == 0)
            throw new InvalidOperationException("Configured issuer is not a valid certificate-signing CA.");

        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(_rootCa);
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
        chain.ChainPolicy.DisableCertificateDownloads = true;
        if (!chain.Build(_issuingCa))
            throw new InvalidOperationException("Medialog Issuing CA does not chain to the configured Medialog Root CA.");
    }

    private void ValidateIssuedCertificate(X509Certificate2 certificate, string clientId)
    {
        if (!string.Equals(certificate.Subject, $"CN=Medialog Client {clientId}", StringComparison.Ordinal))
            throw new InvalidOperationException("Issued client certificate subject validation failed.");
        if (!string.Equals(certificate.Issuer, _issuingCa.Subject, StringComparison.Ordinal))
            throw new InvalidOperationException("Issued client certificate issuer validation failed.");

        var constraints = certificate.Extensions.OfType<X509BasicConstraintsExtension>().SingleOrDefault();
        var usage = certificate.Extensions.OfType<X509KeyUsageExtension>().SingleOrDefault();
        var eku = certificate.Extensions.OfType<X509EnhancedKeyUsageExtension>().SingleOrDefault();
        if (constraints?.CertificateAuthority != false ||
            usage?.KeyUsages != X509KeyUsageFlags.DigitalSignature ||
            eku?.EnhancedKeyUsages.Cast<Oid>().Count(oid => oid.Value == ClientAuthOid) != 1)
            throw new InvalidOperationException("Issued client certificate extensions do not match the client TLS profile.");

        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(_rootCa);
        chain.ChainPolicy.ExtraStore.Add(_issuingCa);
        chain.ChainPolicy.ApplicationPolicy.Add(new Oid(ClientAuthOid));
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
        chain.ChainPolicy.DisableCertificateDownloads = true;
        if (!chain.Build(certificate))
            throw new InvalidOperationException("Issued client certificate does not chain to Medialog Root CA with clientAuth EKU.");
    }

    private static byte[] CreateSerialNumber()
    {
        var serial = RandomNumberGenerator.GetBytes(16);
        serial[0] &= 0x7F;
        if (serial.All(value => value == 0))
            serial[^1] = 1;
        return serial;
    }
}
