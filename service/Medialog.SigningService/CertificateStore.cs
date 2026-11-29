using System.Security.Cryptography;\nusing System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService;

public static class CertificateStore
{
    public static X509Certificate2 LoadServerCertificate(string thumbprint)
    {
        var normalized = NormalizeThumbprint(thumbprint);
        if (normalized.Length == 0)
            throw new InvalidOperationException(
                "SigningService:Https:ServerCertificateThumbprint must identify a certificate in the service account CurrentUser\\My store.");

        using var store = new X509Store(StoreName.My, StoreLocation.CurrentUser);
        store.Open(OpenFlags.ReadOnly | OpenFlags.OpenExistingOnly);

        var matches = store.Certificates.Find(
            X509FindType.FindByThumbprint, normalized, validOnly: false);

        var certificate = matches
            .OfType<X509Certificate2>()
            .FirstOrDefault(c => c.HasPrivateKey);

        if (certificate is null)
            throw new InvalidOperationException(
                $"Server TLS certificate {normalized} with a private key was not found in service identity CurrentUser\\My.");

        var now = DateTimeOffset.UtcNow;
        if (now < certificate.NotBefore.ToUniversalTime() ||
            now > certificate.NotAfter.ToUniversalTime())
        {
            throw new InvalidOperationException(
                $"Server TLS certificate {normalized} is outside its validity period.");
        }

        var eku = certificate.Extensions
            .OfType<X509EnhancedKeyUsageExtension>()
            .FirstOrDefault();
        var hasServerAuth = eku?.EnhancedKeyUsages
            .Cast<Oid>()
            .Any(oid => oid.Value == "1.3.6.1.5.5.7.3.1") == true;
        if (!hasServerAuth)
            throw new InvalidOperationException(
                $"Server TLS certificate {normalized} must contain the serverAuth EKU.");

        var keyUsage = certificate.Extensions
            .OfType<X509KeyUsageExtension>()
            .FirstOrDefault();
        if (keyUsage is null ||
            (keyUsage.KeyUsages & X509KeyUsageFlags.DigitalSignature) == 0)
            throw new InvalidOperationException(
                $"Server TLS certificate {normalized} must allow digital signatures.");

        return certificate;
    }

    public static string NormalizeThumbprint(string? value)
    {
        return new string((value ?? "").Where(Uri.IsHexDigit).ToArray()).ToUpperInvariant();
    }
}
