# First administrator bootstrap

This utility creates the first Medialog Signing Service administrator from a PKCS#10 CSR generated on the administrator's own Windows machine. The administrator private key is generated locally by Windows CNG and is never sent to the server.

## Security boundary

- Run the bootstrap utility locally on the Signing Service host, under the same Windows identity that owns the Medialog Issuing CA private key and has write access to the configured SQLite registry.
- The utility is not an HTTP endpoint and does not expose a remote bootstrap route.
- Bootstrap succeeds only while the SQLite `Clients` table is empty. The registry checks and inserts the first administrator and certificate in one transaction. Once any client exists, this bootstrap path is permanently closed.
- The client key is RSA 3072, created in the current user's Microsoft Software Key Storage Provider with `Exportable=FALSE`.
- The issued certificate is client-authentication-only. It is not a document-signing or message-encryption certificate.
- The utility writes public DER certificates only. It never exports a private key or PFX.
- Root CA and Issuing CA keys remain in the Windows CNG store of the service identity. This is still a bootstrap deployment model, not the final offline Root CA design.

## 1. Generate the administrator CSR

On the Windows machine and user account that will hold the administrator client certificate:

```powershell
.\\scripts\\create-admin-csr.ps1 -OutputDirectory C:\\MedialogAdminEnrollment -DisplayName "Medialog Signing Administrator"
```

The script uses `certreq.exe` to create a non-exportable RSA 3072 CNG key in the current user's key store and writes:

- `medialog-admin.csr` — public PKCS#10 request; copy this file to the Signing Service host.
- `medialog-admin.inf` — request parameters; contains no private key.

Do not copy or export the private key.

## 2. Issue and register the first administrator

Copy the CSR to the Signing Service host. Run the following from the repository root, under the Windows identity that owns the Medialog Issuing CA key and the SQLite database:

```powershell
dotnet run --project .\\service\\Medialog.SigningService.AdminBootstrap\\Medialog.SigningService.AdminBootstrap.csproj --configuration Release -- --config .\\service\\Medialog.SigningService\\appsettings.json --csr .\\transfer\\medialog-admin.csr --display-name "Medialog Signing Administrator" --certificate-out .\\transfer\\medialog-admin.cer --issuing-ca-out .\\transfer\\medialog-issuing-ca.cer --root-ca-out .\\transfer\\medialog-root-ca.cer
```

The tool initializes/validates the local PKI, validates CSR proof-of-possession and the supported RSA profile, issues a clientAuth-only certificate, and atomically inserts the first Admin client and its certificate metadata into SQLite.

If the registry is not empty, the operation fails without creating another administrator. Do not clear the registry to bypass this protection.

The command produces three public DER certificates:

- `medialog-admin.cer`
- `medialog-issuing-ca.cer`
- `medialog-root-ca.cer`

Copy these files back to the administrator machine through a trusted channel.

## 3. Establish trust and accept the issued certificate

Before installing the Root CA, compare its certificate thumbprint from:

```powershell
certutil.exe -dump .\\medialog-root-ca.cer
```

with the Root CA SHA-1 thumbprint communicated through an independent trusted channel. Do not trust a root certificate merely because it arrived with the enrollment response or in the same file transfer.

After the fingerprint has been independently verified, install the public chain in the current user's stores and accept the issued certificate:

```powershell
certutil.exe -user -addstore Root .\\medialog-root-ca.cer
certutil.exe -user -addstore CA .\\medialog-issuing-ca.cer
certreq.exe -accept -user .\\medialog-admin.cer
```

The `certreq -accept` command associates the issued public certificate with the pending non-exportable CNG private key created in step 1.

## 4. Verify the administrator identity

The administrator certificate must be present in `CurrentUser\\My`, chain to the verified Medialog Root CA, and contain the clientAuth EKU. Its thumbprint must be registered in SQLite with an active client record containing the `Admin` role.

Once installed, the administrator can present this certificate to the Signing Service's mTLS Admin API. The temporary static thumbprint allowlists are not required for this first administrator.

## Current limitations

- The initial Root CA private key is still online under the service identity. Offline Root CA custody, key backup/recovery, and ACL hardening remain production gates.
- Client certificate revocation is currently enforced by the SQLite registry. CRL/OCSP publication and online revocation interoperability are not implemented.
- This bootstrap issues only the initial RSA client TLS identity. Client-side CNG adapter integration with Flutter/Dart, message-signing certificates, and message-encryption certificates remain separate tasks.
