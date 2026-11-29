using System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService.Pki;

public sealed record PkiInitializationResult(
    X509Certificate2 RootCaCertificate,
    X509Certificate2 IssuingCaCertificate,
    X509Certificate2 ServerCertificate,
    bool RootCaCreated,
    bool IssuingCaCreated,
    bool ServerCertificateCreated);
