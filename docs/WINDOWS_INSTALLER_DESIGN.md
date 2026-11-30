# Windows Installer Design

**Decision:** Inno Setup 6 for both Medialog Sign CryptoPro client and server installers.

The earlier WiX direction in this document is superseded by the product decision made on 2026-11-30.

The current implementation, build commands, install/uninstall behavior and acceptance gates are maintained in:

- [Installer README](../installer/README.md)
- [Installer 2.0 audit and architecture](../installer/INSTALLER_2_0_AUDIT.md)

Key architecture constraints:
- Client and server have separate Inno Setup packages with a shared visual identity.
- A dedicated .NET helper performs Windows Service Control Manager and service-account operations; it is not a second installer.
- LocalSystem is forbidden.
- Service account credentials must never be placed on command lines, appsettings, response files or logs.
- The service reads the CurrentUser certificate store. CryptoPro CSP, CAdES Runtime and private-key access must be verified under the actual service identity before production use.
- Normal server uninstall preserves ProgramData and PKI state. Full cleanup is a separate destructive operation with explicit confirmation.
- Upgrades and repair must preserve ProgramData and service identity.
- CryptoPro vendor packages are not redistributed by this repository.

The previous WinForms setup projects are retained temporarily for reference. They are not the release path for Installer 2.0.
