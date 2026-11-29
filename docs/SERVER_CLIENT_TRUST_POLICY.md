# Server client-certificate trust policy

The HTTPS listener validates client certificate chain, validity period and EKU before the
application trust policy runs. The application trust policy is selected by
`SigningService:Https:ClientTrustMode`.

## Modes

### CertificateAndRegistry (default)

A certificate is accepted only when its thumbprint is registered in the local client
registry and both the certificate and client account are active. The configured
`TrustedClientThumbprints` / `AdminClientThumbprints` remain a temporary bootstrap
allowlist for the initial administrator workflow. This is the recommended production mode.

### CertificateOnly

Any client certificate that passes the ASP.NET Core certificate authentication checks
(chain to a Windows-trusted root, validity period and client-auth usage) is accepted as a
Client. The thumbprint becomes the caller identity. A thumbprint explicitly listed in
`AdminClientThumbprints` receives the Admin role; no other certificate receives elevated
roles.

This mode does not prove that the certificate was issued by Medialog PKI, does not bind it
to a registry client, and does not consult the registry's suspension/revocation state.
It must therefore only be enabled when the Windows trust store and certificate issuance
process are controlled by the deployment administrator. It is not the recommended default.

## Configuration

```json
{
  "SigningService": {
    "Https": {
      "ClientTrustMode": "CertificateAndRegistry"
    }
  }
}
```

Allowed values are exactly `CertificateAndRegistry` and `CertificateOnly`. An unknown
value prevents service startup rather than silently selecting a weaker policy.

## Security boundary and remaining work

The current implementation uses the OS certificate chain validation and SQLite registry.
CRL/OCSP publication and chain revocation checking are not implemented. Registry revocation
is authoritative only in CertificateAndRegistry mode. CertificateOnly mode intentionally
does not provide per-client revocation; remove the certificate from trusted Windows roots
or switch back to CertificateAndRegistry to restrict access.

This policy setting does not implement enrollment without a CSR, server-generated client
private keys, client renewal orchestration, CA rollover, signed trust-update manifests,
or Root CA isolation. Those are separate security-sensitive changes and must not be
represented as available until implemented and tested on Windows.
