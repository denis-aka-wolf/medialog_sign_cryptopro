using System.Security.Cryptography.X509Certificates;

namespace Medialog.SigningService.Pki;

public interface IServerCertificateIssuer
{
    bool RequiresServerCertificateRefresh(X509Certificate2 certificate);

    X509Certificate2 IssueReplacementServerCertificate(
        X509Certificate2 issuingCa, X509Certificate2 rootCa);
}
