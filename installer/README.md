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

A first Server Setup bootstrapper is now packaged as `Installers/Server/Medialog-Server-Setup.exe`. It embeds the self-contained service payload, asks for bind IP, advertised DNS/IP, HTTPS port, and a non-system Windows account, writes the selected endpoint and SAN to the service configuration, creates ProgramData directories, applies basic NTFS ACLs, registers an automatic Windows service using the SCM API (password is passed through a protected native buffer, not a command line), adds a LocalSubnet-scoped firewall rule, and starts the service. Existing service registrations are not overwritten.

This is an implementation baseline, not a production-ready installer. The selected Windows account must already exist and have `Log on as a service`; LocalSystem is rejected. The current bootstrapper does not yet provision that LSA right, launch Client Setup unelevated in the original user's session, detect CryptoPro prerequisites, validate the loaded profile/private-key ACLs, run a signing test under the service identity, or verify successful health/diagnostics after startup. Upgrade/repair/uninstall and rollback are not implemented. Do not deploy to production until those gates are completed and the local Windows acceptance tests pass.

CryptoPro CSP and CAdES Runtime are vendor prerequisites and are not redistributed by this repository. The installer must detect their absence and direct the administrator to approved vendor installers.

## Data preservation

Application binaries belong under Program Files or the per-user Programs directory. Mutable service data belongs under ProgramData. Client roaming preferences, when introduced, belong under `%APPDATA%\Medialog`; executables must not be installed in Roaming.

Client uninstall removes only its own application files, shortcut, and uninstall registration. Server upgrade and ordinary uninstall must preserve the service database, PKI keys and certificates, TLS identity, logs, and backups.
