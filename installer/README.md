# Windows installer workspace

This directory contains the Windows release staging workflow and the WiX packaging projects.

## Identity policy

The Signing Service must never run as `LocalSystem`. The Server Setup default is a separately specified Windows user account. The administrator may explicitly choose the interactive user account when it is a stable, dedicated identity with a loaded profile and service logon rights. There is no LocalSystem fallback.

The service account password must be collected by a secure installer UI and handed directly to the Windows service configuration API. It must not be stored in appsettings, response files, MSI logs, process command lines, or release artifacts.

## Release staging

From the repository root, run:

```powershell
.\installer\scripts\build-release-artifacts.ps1
```

The script publishes the .NET service self-contained for win-x64, builds the Flutter Windows client in Release mode, and stages the already-built Native Bridge. The Bridge must first be built with `scripts\build-bridge.ps1` on a machine with the CryptoPro x64 SDK installed.

Output is written to `artifacts\installer-staging\`. This is a staging directory, not an installer and not a signed release package.

## Packaging status

The WiX authoring and bootstrapper UI are being implemented in separate projects. Do not distribute staging output as a setup executable. A production Server Setup must include secure account credential handling, profile loading, LSA service-logon-right management, service ACLs, data ACLs, TLS SAN provisioning, scoped firewall configuration, and post-install signing validation.

CryptoPro CSP and CAdES Runtime are vendor prerequisites and are not redistributed by this repository. The installer may detect their presence and direct the administrator to approved vendor installers.

## Data preservation

Application binaries belong under Program Files. Mutable service data belongs under ProgramData. Client per-user binaries belong under `%LOCALAPPDATA%\Programs\Medialog`; only roaming-appropriate preferences belong under `%APPDATA%\Medialog`.

Upgrade and ordinary uninstall must preserve the service database, PKI keys and certificates, TLS identity, logs, and backups.
