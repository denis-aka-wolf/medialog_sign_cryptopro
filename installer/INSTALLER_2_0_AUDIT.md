# Installer 2.0: repository audit and implementation plan

**Decision:** Inno Setup for both client and server; modern wizard UI; normal uninstall preserves data; explicit full uninstall removes application data only after confirmation.

## Audit baseline (main, 2026-11-30)

### Existing packaging
- `installer/scripts/build-release-artifacts.ps1` publishes the self-contained .NET 10 service, builds the Flutter Windows client, copies the Native Bridge, creates ZIP payloads, then publishes two custom WinForms setup executables.
- The build requires Windows x64, .NET 10, Flutter, and a previously built `native/build-x64/Release/cryptopro_native_bridge.exe`.
- `.github/workflows/windows-installer-build.yml` only compiles the old WinForms projects against placeholder ZIPs on Ubuntu. It does not build real release payloads or Inno scripts.
- The repository already contains a product icon at `client/windows/runner/resources/app_icon.ico` and prior design/acceptance documents at `docs/WINDOWS_INSTALLER_DESIGN.md` and `docs/WINDOWS_INSTALLERS.md`.

### Client gaps
- Current installer is custom WinForms code with a fixed-layout history and no proper installer maintenance lifecycle.
- It extracts a ZIP, writes a Start Menu shortcut and uninstall registry entry, and has a bespoke uninstaller.
- It does not configure server endpoint, Root CA trust, or CSR enrollment. Those remain separate client onboarding work.
- Client application data must not be deleted during ordinary application removal or upgrades.

### Server gaps and root causes already observed
- Current server setup is also custom WinForms. It writes service configuration, creates ProgramData directories, assigns ACLs, calls SCM APIs, adds a firewall rule, and starts the service.
- It requires an existing named Windows account and password but does not grant or verify `SeServiceLogonRight`. The user observed SCM error 1069. The current installer can therefore leave a partially installed service and files.
- It does not validate CryptoPro/CAdES in the service identity, verify private-key access, perform a real test signature, or wait for health/diagnostics.
- Existing docs explicitly state that upgrade, repair, uninstall, rollback, and complete acceptance are not implemented.
- The service initializes PKI and reads `CurrentUser\\My`; therefore service identity/profile behavior is a security and compatibility requirement, not a cosmetic installer choice.
- CryptoPro CSP and CAdES Runtime are vendor prerequisites and must not be bundled from this repository without redistribution rights.
- The server's ProgramData holds SQLite registry, PKI lifecycle state, logs, backups and the retained server appsettings.json copy. Ordinary uninstall and upgrades must preserve it; reinstall restores the configuration and merges new defaults. Full removal must be a separate explicit action.
- The server executable is self-contained .NET 10, but Native Bridge is a separate native executable and the build script attempts to copy MSVC runtime DLLs when available.

## Canonical build and installer orchestration

The repository's application deployment builders are:
- `scripts/build-server.ps1` -> `artifacts/local/server/`
- `scripts/build-client.ps1` -> `artifacts/local/client/`

Installer scripts must consume these deployment folders. They must not reimplement the server `dotnet publish` or Flutter `build windows` stages and must not require a separate manual Native Bridge build; Native Bridge is already built by the server bundle script.

Installer 2.0 release entry points:
- `scripts/build-server-installer.ps1`: invokes the canonical server builder, stages a copy of the server folder, publishes ServiceProvisioner and compiles Server.iss.
- `scripts/build-client-installer.ps1`: invokes the canonical client builder and compiles Client.iss.
- `scripts/build-all-installers.ps1`: calls the two installer scripts sequentially and writes a combined SHA-256 release manifest.
- `installer/scripts/build-release-artifacts.ps1`: backward-compatible wrapper around the full orchestrator.

The original deployment folders remain intact and independently deployable. Installer staging is separate under `artifacts/local/installer-staging/`; final packages are written under `artifacts/local/installers/`.

## Current implementation snapshot

The Inno branch now contains:
- Client and server Inno Setup 6 scripts with Russian wizard pages, Medialog-branded side/header artwork, setup/uninstall logging and stable AppIds.
- Client per-user/per-machine scope, migration of the old WinForms uninstall record, normal removal and explicit settings cleanup.
- Server network settings prefilled from an existing `appsettings.json`; existing configuration is preserved and merged with new defaults instead of being overwritten on upgrade.
- Server helper packaged as a self-contained .NET 10 executable. It preserves the existing service identity during upgrades, grants/checks service-logon rights, prompts for a password only on first install or when the stored credentials fail, applies ACLs by SID, manages the firewall rule and waits for HTTPS health.
- Four version-specific Native Bridge builds generated from the archived CryptoPro SDKs and embedded in the Server Setup. The helper detects the installed CSP build from machine registry data, selects an exact version match, and runs a machine-level preflight for CAdES Runtime loading and CryptoPro CSP providers. Only the selected Bridge is copied into the installed server directory; unknown or ambiguous CSP versions stop setup before the existing service is stopped.
- Normal server uninstall preserves ProgramData and copies `appsettings.json` there for reinstall. Full uninstall removes ProgramData after explicit confirmation.
- Release orchestration now stages client/server payloads and compiles Inno packages rather than building the old WinForms setup executables.

**Not yet accepted:** The helper and Inno scripts have not yet been compiled on a Windows runner in this environment. The GitHub Actions run records show no runner allocation (`runner_id=0`, no steps/logs). A Windows runner or local Windows build is required. Target-VM install/upgrade/uninstall tests, service-identity CryptoPro tests, real sign/verify, rollback behavior and Authenticode signing remain release gates.

## Installer 2.0 design

### Shared principles
- Inno Setup owns the graphical wizard, file deployment, version registration, upgrade detection, and standard uninstall record.
- Use the existing Medialog icon and a shared modern wizard visual system. No custom WinForms installer executables remain in the release path.
- Keep immutable binaries in Program Files (server and per-machine client) or LocalAppData (per-user client). Keep mutable server state in ProgramData.
- All actions are logged to a dedicated installer log. Never log passwords, private key material, enrollment tokens, or credential command lines.
- Use stable AppId values across releases so upgrades are in-place and discoverable.
- Fail early on missing prerequisites, invalid network settings, occupied ports, incomplete payloads, or insufficient privileges.
- Never fall back to LocalSystem.
- Ordinary uninstall removes application binaries, service registration, and only firewall rules created by this product. It preserves server ProgramData and PKI material.
- Full uninstall is a separate, clearly named action with a second destructive confirmation and a final summary. It may delete ProgramData only after the user explicitly opts in.
- Repair revalidates payload files, service registration, ACLs, firewall rule, and service health without deleting ProgramData.
- Upgrade stops the service, replaces application files, preserves ProgramData and service identity, reapplies managed configuration, then starts and validates the service.

### Client wizard
1. Welcome and product/version information.
2. Select current-user or all-users scope (UAC only for all-users).
3. Select destination folder.
4. Review and install with progress.
5. Completion with launch option.
6. Standard uninstall and an explicit full cleanup option for any future client-owned settings. The current client has no implemented server enrollment/trust wizard; do not imply otherwise.

### Server wizard
1. Welcome and system/prerequisite checks.
2. Network configuration: bind IP, advertised DNS/IP, HTTPS port.
3. Service identity configuration. The service account strategy must be validated against CryptoPro CSP, CAdES, CurrentUser certificate store, and key-container access before choosing a default. Do not silently substitute LocalSystem.
4. Review configuration and data-preservation notice.
5. Install with progress and structured log.
6. Verify service start, HTTPS health, administrative diagnostics, CryptoPro Bridge readiness, and an actual test sign/verify operation under the service identity. Distinguish “service running” from “cryptographic readiness passed”.
7. Completion with explicit outstanding prerequisite warnings if vendor components or keys are unavailable.
8. Normal uninstall preserves ProgramData. Full uninstall requires explicit destructive confirmation and should offer a backup/export step first.
9. Repair and upgrade preserve ProgramData and PKI identity.

### Critical design gate: service identity
Do not assume a virtual service account is compatible with CryptoPro private containers or the service's CurrentUser certificate store. Do not assume a manually supplied account is ready either. Implement a dedicated service-configuration helper that:
- resolves the account to a SID;
- preserves the existing service identity and stored SCM credentials during upgrades; it only prompts for a password on first installation or when Windows rejects the stored credentials;
- validates credentials without putting the password on a process command line or in logs;
- checks and, where policy permits, grants `SeServiceLogonRight`;
- detects `SeDenyServiceLogonRight` and reports domain/local policy conflicts;
- configures ACLs for Program Files and ProgramData using the SID/service SID;
- starts the service and captures exact SCM error/event details;
- verifies the service's effective identity and loaded profile;
- probes CryptoPro CSP/CAdES and key-container visibility under the service identity;
- never exports private keys and never falls back to LocalSystem.

A virtual service account may be offered only after a Windows acceptance test proves that CSP, CAdES, CurrentUser store and private-key access work under it. The installer does not revoke `SeServiceLogonRight` during uninstall because the account may be shared by other Windows services. The current service code explicitly reads CurrentUser certificate storage, so this must be proven rather than assumed.

### Release and acceptance gates
- Compile both Inno scripts with the pinned Inno Setup 6 toolchain in Windows CI.
- Build actual x64 payloads on a Windows runner with .NET 10, Flutter, CMake/VS and the CryptoPro SDK required to build Native Bridge.
- Validate file manifests and SHA-256 hashes before compiling setup executables.
- Test on clean Windows 10/11 x64 VMs at 100%, 125%, 150% display scaling.
- Client: per-user, per-machine, upgrade, repair, normal uninstall, full cleanup, app launch.
- Server: missing CryptoPro, invalid account/password, denied service logon right, occupied port, bad SAN, install failure rollback, service start, health, diagnostics, Bridge, test signing, reboot persistence, upgrade, repair, normal uninstall preserving ProgramData, full uninstall with backup and confirmation.
- Sign final EXEs with Authenticode when a signing certificate is available. Unsigned packages must be clearly labelled.
- A successful script compile or package build is not equivalent to Windows installation acceptance.

## Migration
The existing WinForms projects are retained temporarily for reference but removed from the release build path. New release files are:
- `installer/Inno/Client.iss`
- `installer/Inno/Server.iss`
- `installer/scripts/build-release-artifacts.ps1` (Inno-based release orchestration)

The old `installer/Client/Setup` and `installer/Server/Setup` projects are deprecated after the Inno release path passes acceptance. Delete them only in a separate cleanup commit after the replacement is proven.
