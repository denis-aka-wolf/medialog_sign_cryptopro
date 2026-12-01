# Windows installers: Medialog Sign Installer 2.0

**Status: implementation in progress. Do not distribute as a production installer until the Windows acceptance matrix is complete.**

Installer 2.0 replaces the custom WinForms setup executables with two Inno Setup 6/7 packages:

- \`Medialog-Client-Setup.exe\` — Flutter Windows client.
- \`Medialog-Server-Setup.exe\` — self-contained Signing Service, Native Bridge, and a dedicated Windows service provisioning helper.

## Technology decision

- Inno Setup 6 or 7 for both graphical setup wizards, version registration, file deployment, upgrades and uninstall entry points.
- Existing Medialog application icon and Russian-language wizard pages.
- A separate .NET 10 Windows helper performs service-account validation and Windows Service Control Manager operations. It is not a second installer.
- CryptoPro CSP remains a vendor prerequisite and is not bundled. The x64 CAdES C API Runtime MSI (`cades-x64.msi`) is bundled in the server installer and installed silently only when the x64 Native Bridge preflight reports a missing CAdES native runtime or Side-by-Side dependency (including activation error 14001). The full developer SDK MSI is not installed on the server because its observed registration is x86 and cannot satisfy the x64 Bridge dependency. `cadescom-x64.msi` is not a substitute.

## Build architecture

The application deployment bundles and installer packages are separate stages. The canonical application builders remain the only scripts that compile the service and Flutter client:

- `scripts/build-server.ps1` builds the complete server deployment folder at `artifacts/local/server/`. It builds four Native Bridge variants from the versioned SDK archives (`sdk_5.0.11455.zip`, `sdk_5.0.12000.zip`, `sdk_5.0.13003.zip`, `sdk_5.0.13840.zip`) and includes all four under `native-bridges/<version>/`, plus AdminBootstrap and its dependencies.
- `scripts/build-client.ps1` builds the standalone Flutter deployment folder at `artifacts/local/client/`.

The installer scripts call those builders. Do not call `build-bridge.ps1` separately and do not duplicate `dotnet publish` or `flutter build windows` in the installer orchestration.

### Build server bundle and server installer only

~~~powershell
git pull --ff-only origin main
powershell -ExecutionPolicy Bypass -File .\scripts\build-server-installer.ps1
~~~

This invokes `scripts/build-server.ps1`, stages its complete output without modifying the deployment bundle, publishes the service provisioning helper and compiles the Server Inno Setup package.

Outputs:
- Deployment bundle: `artifacts/local/server/`
- Installer: `artifacts/local/installers/Server/Medialog-Server-Setup.exe`

### Build client bundle and client installer only

~~~powershell
git pull --ff-only origin main
powershell -ExecutionPolicy Bypass -File .\scripts\build-client-installer.ps1
~~~

This invokes `scripts/build-client.ps1` and compiles the Client Inno Setup package from the resulting standalone folder.

Outputs:
- Deployment bundle: `artifacts/local/client/`
- Installer: `artifacts/local/installers/Client/Medialog-Client-Setup.exe`

### Build both solutions and both installers

~~~powershell
git pull --ff-only origin main
powershell -ExecutionPolicy Bypass -File .\scripts\build-all-installers.ps1
~~~

The orchestrator calls the server-installer and client-installer scripts in sequence. It does not contain a second implementation of either application build.

Outputs:
- `artifacts/local/server/`
- `artifacts/local/client/`
- `artifacts/local/installers/Server/Medialog-Server-Setup.exe`
- `artifacts/local/installers/Client/Medialog-Client-Setup.exe`
- `artifacts/local/installers/release-manifest.json`

The older `installer/scripts/build-release-artifacts.ps1` remains as a backward-compatible entry point and delegates to `scripts/build-all-installers.ps1`.

Build prerequisites on Windows x64:
- .NET 10 SDK
- Flutter SDK with Windows desktop support
- Inno Setup 6
- Visual Studio Build Tools and CMake
- the four versioned SDK archives under `docs/pki_sdk_docs/` (the release builder extracts and compiles each independently)

CryptoPro CSP remains a target-machine prerequisite and is not bundled. The x64 CAdES C API Runtime MSI is bundled and installed automatically when required.

## Client setup

- Per-user installation by default, with an Inno privilege-mode choice for per-machine installation.
- Program files go to LocalAppData or Program Files, not Roaming.
- Start Menu shortcut and optional desktop shortcut.
- Standard uninstall removes application files and shortcuts.
- Explicit “remove with settings” action requests \`/FULLCLEANUP\` and deletes only the client-owned settings directory.
- Server endpoint selection, Root CA trust and CSR enrollment are not yet part of this installer. Do not imply those onboarding features are included.

## Server setup

The Inno wizard collects:
- Bind IP address
- Advertised DNS name/IP used for TLS SAN and client endpoint
- HTTPS port

The service-provisioning dialog then detects whether the local `.` + `\\` + `MedialogSign` account exists and shows the current Windows service identity on upgrades. On a first install, the operator can use the existing `.` + `\\` + `MedialogSign`, create it, or specify another Windows account. On upgrades, the current identity can always be retained. If it differs from `.` + `\\` + `MedialogSign`, the dialog also offers to use or create `.` + `\\` + `MedialogSign`, or specify another account. If the current identity is already `.` + `\\` + `MedialogSign`, the choices are to retain it or use another account.

The server installer embeds all four Native Bridge executables but installs only the one matching the detected machine-level CryptoPro CSP build. The helper reads CryptoPro's current-version registry registration, with the uninstall registry as a fallback. It requires an exact match to one of `5.0.11455`, `5.0.12000`, `5.0.13003` or `5.0.13840`; an unknown or ambiguous CSP version stops setup before an existing service is stopped. The selected Bridge is then copied to the server application root as `cryptopro_native_bridge.exe`.

The service helper:
- displays the registered service identity during upgrades and lets the operator retain it or deliberately select another identity; retaining the current identity reuses the credentials already stored by Windows, while a changed or newly created identity requires a password;
- detects the installed CSP build, chooses its exact matching Native Bridge, then runs Native Bridge `status` as a machine-level preflight and checks that CAdES Runtime and at least one CryptoPro CSP provider are present;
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
