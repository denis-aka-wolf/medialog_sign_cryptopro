# Windows installers: Medialog Sign Installer 2.0

**Status: implementation in progress. Do not distribute as a production installer until the Windows acceptance matrix is complete.**

Installer 2.0 replaces the custom WinForms setup executables with two Inno Setup 6 packages:

- \`Medialog-Client-Setup.exe\` — Flutter Windows client.
- \`Medialog-Server-Setup.exe\` — self-contained Signing Service, Native Bridge, and a dedicated Windows service provisioning helper.

## Technology decision

- Inno Setup 6 for both graphical setup wizards, version registration, file deployment, upgrades and uninstall entry points.
- Existing Medialog application icon and Russian-language wizard pages.
- A separate .NET 10 Windows helper performs service-account validation and Windows Service Control Manager operations. It is not a second installer.
- CryptoPro CSP and CAdES Runtime remain vendor prerequisites and are not bundled.

## Build

On Windows x64, install:
- .NET 10 SDK
- Flutter SDK
- Inno Setup 6
- Visual Studio Build Tools/CMake and the CryptoPro SDK required by Native Bridge

From the repository root:

~~~powershell
.\scripts\build-bridge.ps1
.\installer\scripts\build-release-artifacts.ps1
~~~

The build script publishes the self-contained server, builds the Flutter client, includes Native Bridge, publishes the service provisioning helper, compiles both Inno scripts and writes \`release-manifest.json\` with SHA-256 hashes.

Expected output:

~~~text
artifacts/installer-staging/
├── Server/Service/
├── Client/Application/
├── Installers/
│   ├── Client/Medialog-Client-Setup.exe
│   └── Server/Medialog-Server-Setup.exe
└── release-manifest.json
~~~

## Client setup

- Per-user installation by default, with an Inno privilege-mode choice for per-machine installation.
- Program files go to LocalAppData or Program Files, not Roaming.
- Start Menu shortcut and optional desktop shortcut.
- Standard uninstall removes application files and shortcuts.
- Explicit “remove with settings” action requests \`/FULLCLEANUP\` and deletes only the client-owned settings directory.
- Server endpoint selection, Root CA trust and CSR enrollment are not yet part of this installer. Do not imply those onboarding features are included.

## Server setup

The wizard collects:
- Bind IP address
- Advertised DNS name/IP used for TLS SAN and client endpoint
- HTTPS port
- Dedicated Windows service account

The service helper:
- preserves the registered service identity during upgrades and repairs; it only asks for the password on first install or if Windows rejects the stored service credentials;
- runs Native Bridge `status` as a machine-level preflight and checks that CAdES Runtime and at least one CryptoPro CSP provider are present;
- validates the account SID;
- assigns and checks \`SeServiceLogonRight\`;
- detects a direct \`SeDenyServiceLogonRight\` assignment;
- validates service logon credentials without putting the password on a process command line;
- applies Program Files and ProgramData ACLs using the account SID;
- configures the service and the product-owned firewall rule;
- starts the service and waits for HTTPS \`/api/v1/health\`.

A successful machine-level Bridge preflight confirms that CAdES Runtime and a CryptoPro CSP provider are installed for the elevated installer context. A successful health check means the ASP.NET Core service started and answered HTTPS. Neither proves that the service identity can access its CurrentUser certificate store/private-key containers or perform an actual signature. That requires a separate diagnostic and test-signature acceptance step.

## Uninstall and data retention

Normal server uninstall:
- stops and removes \`MedialogSigningService\`;
- removes the Medialog firewall rule;
- removes application binaries and shortcuts;
- preserves \`%ProgramData%\\Medialog\\SigningService\`, including SQLite registry, PKI lifecycle state, logs and backups.

Full server uninstall is a separate Start Menu action. It requires destructive confirmation and removes ProgramData. Private keys in Windows certificate/key stores are not automatically deleted.

Do not run full cleanup until a verified backup exists. The installer does not claim to export CurrentUser certificate stores or CryptoPro private-key containers. The granted `SeServiceLogonRight` is not automatically revoked on uninstall because that account right may be shared by other services.

## Known acceptance gates

- Validate helper compilation and both Inno scripts in Windows CI.
- Test per-user and per-machine client installation, upgrade and both uninstall modes.
- Test server install with valid and invalid credentials, service-logon deny policy, occupied port, service startup failure, upgrade, normal uninstall and full cleanup.
- Test on Windows 10/11 x64 at 100%, 125% and 150% display scaling.
- Verify that service identity/profile can access CryptoPro CSP, CAdES Runtime and the intended private-key container.
- Run Bridge diagnostics and a real CAdES-BES sign/verify test under the actual service identity.
- Verify health after reboot.
- Authenticode-sign release files when a signing certificate is available.

A successful Inno compilation or health endpoint response alone is not production acceptance.

## Audit

See [Installer 2.0 audit and architecture](INSTALLER_2_0_AUDIT.md) for the repository findings, service-identity design gate, migration policy and full acceptance checklist.

The old WinForms setup projects are retained temporarily for reference. They are no longer part of the Installer 2.0 release path and should be removed only after the new packages pass acceptance.
