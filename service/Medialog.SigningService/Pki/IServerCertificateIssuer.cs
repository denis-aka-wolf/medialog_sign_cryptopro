using System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService.Pki;

public interface IServerCertificateIssuer
{
    X509Certificate2 IssueReplacementServerCertificate(
        X509Certificate2 issuingCa, X509Certificate2 rootCa);
}
