# Windows installer workspace

This directory contains the Windows release staging workflow and setup projects.

## Identity policy

The Signing Service must never run as `LocalSystem`. The Server Setup default is a separately specified Windows user account. The administrator may explicitly choose the interactive user account when it is stable, has a loaded profile, and has service logon rights. There is no LocalSystem option or fallback.

The service account password must be collected by a secure installer UI and handed directly to the Windows service configuration API. It must not be stored in appsettings, response files, MSI logs, process command lines, or release artifacts.

## Build release artifacts and Client Setup

From the repository root, run:

```powershell
.\scripts\build-bridge.ps1
.\installer\scripts\build-release-artifacts.ps1
```

The staging script publishes the .NET service self-contained for win-x64, builds the Flutter Windows client in Release mode, and stages the already-built Native Bridge. It then embeds the Flutter bundle into a self-contained Client Setup executable.

Output is written to `artifacts\installer-staging\`. The current client setup is:

```text
artifacts\installer-staging\Installers\Client\Medialog-Client-Setup.exe
```

Client Setup supports per-user installation under `%LOCALAPPDATA%\Programs\Medialog\SigningClient` and per-machine installation under Program Files. It creates a Start Menu shortcut and a scoped Windows uninstall entry. It does not yet configure the server URL, establish Root CA trust, or perform CSR enrollment. Those remain client onboarding work.

## Server Setup status

Server Setup is not implemented yet. It must include secure account credential handling, profile loading, LSA service-logon-right management, service ACLs, data ACLs, TLS SAN provisioning, scoped firewall configuration, CryptoPro prerequisite detection, and post-install signing validation.

CryptoPro CSP and CAdES Runtime are vendor prerequisites and are not redistributed by this repository. The installer must detect their absence and direct the administrator to approved vendor installers.

## Data preservation

Application binaries belong under Program Files or the per-user Programs directory. Mutable service data belongs under ProgramData. Client roaming preferences, when introduced, belong under `%APPDATA%\Medialog`; executables must not be installed in Roaming.

Client uninstall removes only its own application files, shortcut, and uninstall registration. Server upgrade and ordinary uninstall must preserve the service database, PKI keys and certificates, TLS identity, logs, and backups.
