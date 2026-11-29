# Windows Installer Design

Status: implementation baseline, not a production deployment claim.

## 1. Goals

Deliver two Windows x64 setup packages:

- `Medialog-Server-Setup.exe`: elevated server deployment. Installs the Signing Service as a Windows Service and then launches the Client setup in per-user mode for the interactive user who started the installer.
- `Medialog-Client-Setup.exe`: supports per-machine installation in Program Files and per-user installation under the user's local application programs directory.

CryptoPro CSP and CAdES Runtime remain separately licensed prerequisites. The setup detects and validates them; it does not redistribute vendor installers unless redistribution rights are explicitly established.

## 2. Fixed defaults

| Setting | Default | User/admin override |
|---|---|---|
| Service listen address | `0.0.0.0` | Yes |
| Windows service identity | A separately specified user account | Yes: current interactive account or another specified account; `LocalSystem` is prohibited |
| Client install scope when launched by Server Setup | Current user only | Yes, by rerunning Client Setup in machine-wide mode |
| HTTPS port | No assumed fixed value | Required selection; suggest the currently documented default only if available, and reject occupied ports |

The listen address and the advertised server identity are different settings. `0.0.0.0` is a bind wildcard and must never be placed in a TLS certificate SAN or advertised to clients. The wizard separately collects/chooses the DNS name or IP address clients will use. That name/IP is placed in the server certificate SAN and written to the client endpoint configuration. For a localhost-only deployment, use loopback binding and a localhost SAN.

## 3. Server setup flow

1. Elevation and OS/architecture checks.
2. Detect .NET runtime requirements (prefer self-contained service publish), CryptoPro CSP x64, CAdES Runtime x64, and Native Bridge prerequisites. Show exact missing prerequisites and vendor installation guidance.
3. Collect:
   - bind address (default `0.0.0.0`);
   - advertised DNS name or server IP for TLS SAN and client connection;
   - HTTPS port (mandatory, validate range and availability);
   - service identity: another user account (default), or current interactive user. `LocalSystem` is not an available or supported option.
4. Collect credentials only through a secure Windows credential UI/secure buffer; never place the password in command-line arguments, MSI properties that are logged, config files, response files, or logs. Grant/verify Log on as a service and required filesystem/key-container permissions. Do not silently weaken domain policy.
5. Install service binaries under Program Files. Install mutable data under ProgramData. Configure service recovery, startup, service ACLs, NTFS ACLs, and firewall rule.
6. Initialize or migrate configuration and PKI without overwriting existing state. The certificate SAN must match the advertised DNS/IP. Do not treat wildcard bind address as SAN.
7. Validate service startup, health endpoint, bridge availability, CryptoPro provider/runtime, and private-key operation under the actual configured service identity.
8. Configure firewall ingress for the selected port. Default scope should be the local subnet or an administrator-selected trusted range, not unrestricted Internet access.
9. Launch Client Setup in per-user mode in the original interactive user's security context, not as LocalSystem and not as an elevated per-user install. Configure its endpoint using the advertised DNS/IP and selected port.
10. Show a final report with completed, warning, and failed checks. Do not report production-ready if cryptographic signing under service identity has not passed.

## 4. Service identity and CryptoPro

LocalSystem is the selected default, not a guarantee of key access. The current service bootstrap uses CurrentUser certificate stores; under LocalSystem this means the LocalSystem profile, not the administrator's personal store. The installer must ensure the profile is available and must run diagnostics and a real test signing operation as the service identity.

The current-user option is appropriate only when the chosen account is dedicated, stable, has a loaded profile, and has service logon rights. The default separately specified account must receive only the minimum ACLs needed for ProgramData, logs, database, PKI material, Bridge execution, and the intended CryptoPro key container. Do not copy or export private keys to make deployment easier.

If CryptoPro cannot use the chosen service identity or token non-interactively, stop and explain the limitation. Do not silently fall back to another identity or claim that a certificate visible to an administrator is usable by the service. No installer mode, command-line switch, configuration value, or recovery path may select `LocalSystem`.

## 5. Client setup flow

- Per-machine: install application binaries under Program Files; requires elevation.
- Per-user: install binaries under `%LOCALAPPDATA%\Programs\Medialog`; no elevation.
- Store roaming user preferences under `%APPDATA%\Medialog` only when those settings are suitable for roaming. Do not put executables in Roaming.
- Collect server URL/port, establish Root CA trust through an explicit and verifiable trust step, and perform the existing client CSR enrollment flow.
- Never grant Admin role as part of ordinary client enrollment. Initial Admin remains a separate, explicit server-side bootstrap operation.
- Keep client private keys in the user's Windows/CNG or CryptoPro-managed key store. Never export them.

When invoked by Server Setup, Client Setup must run unelevated as the original interactive user and use per-user scope. The server setup must not install a client profile for LocalSystem.

## 6. Upgrade, repair, and uninstall

- Keep immutable application binaries separate from mutable state.
- Preserve ProgramData database, PKI CA keys/certificates, TLS identity, audit logs, configuration secrets, and backups during upgrade, repair, and ordinary uninstall.
- Uninstall may remove binaries, service registration, and installer-owned firewall rules only after confirmation and only when safe.
- Never delete PKI or registry data as an implicit side effect. Provide a separate, explicit data destruction procedure with backup/export safeguards.
- Define stable UpgradeCode/ProductCode/versioning and rollback behavior before shipping MSI packages.
- Upgrade must stop/restart the service safely and preserve SQLite WAL consistency.

## 7. Packaging direction

Use WiX Toolset with a Burn bootstrapper for the server EXE and MSI packages for the machine-level service and client scopes. Keep the per-user client install as a separate unelevated invocation so the elevated server chain does not accidentally install the client for the elevated administrator or LocalSystem.

Pin the WiX toolset version and build prerequisites in the repository. Do not introduce CI as a prerequisite; package validation and signing are performed in the documented local Windows release workflow.

## 8. Proposed repository layout

```text
installer/
  README.md
  Directory.Build.props
  Server/
    Bundle/
    Service/
  Client/
    PerMachine/
    PerUser/
  Shared/
    CustomActions/
    Bootstrapper/
  scripts/
    build-installers.ps1
    detect-prerequisites.ps1
    validate-installation.ps1
```

The exact project split may change after inspecting the current publish outputs and Flutter Windows packaging. Installer custom actions should be minimal, deterministic, idempotent, and preferably implemented as small signed helper executables rather than PowerShell embedded in MSI.

## 9. Acceptance gates

1. Clean Windows x64 machine with prerequisites: server setup installs and starts service.
2. Port conflict and invalid advertised SAN input are detected before service activation.
3. Bind wildcard works while TLS SAN contains only the advertised DNS/IP values.
4. LocalSystem deployment reports actual identity and passes Bridge status, certificate access, and real signing/verification tests under that identity.
5. Custom-account deployment never leaks credentials and validates service logon and ACLs.
6. Firewall rule is scoped and removable without affecting unrelated rules.
7. Server setup installs client only for the invoking user, unelevated.
8. Client per-user and per-machine modes both work; enrollment and Root CA trust are explicit.
9. Upgrade/uninstall preserve database, CA material, TLS identity, logs, and backups.
10. Missing CryptoPro prerequisites produce actionable instructions and no false success.

## 10. Known blockers before production

- The service's PKI bootstrap currently creates Root/Issuing CA material in the process identity's CurrentUser store. Production design still needs a reviewed CA lifecycle, preferably offline Root CA and a separately protected Issuing CA.
- Service identity access to CryptoPro private-key containers and hardware tokens is environment-specific and must be proven on target hardware.
- The current service documentation explicitly states that installer, production ACLs, and full deployment lifecycle are not implemented.
- CAdES-T and CAdES-X Long Type 1 remain separate cryptographic acceptance gates; installer completion does not imply those profiles are production-ready.
