using System.Security.Cryptography.X509Certificates;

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

        return certificate;
    }

    public static string NormalizeThumbprint(string? value)
    {
        return new string((value ?? "").Where(Uri.IsHexDigit).ToArray()).ToUpperInvariant();
    }
}
