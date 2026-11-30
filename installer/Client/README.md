# Client Setup 2.0

The release installer is `installer/Inno/Client.iss` (Inno Setup 6). It packages the Flutter Windows x64 release bundle.

Supported install scopes:
- Current user: `%LOCALAPPDATA%\Programs\Medialog\SigningClient`.
- All users: `%ProgramFiles%\Medialog\SigningClient` (UAC elevation).

Normal uninstall removes the application files and shortcuts. The explicit “remove with settings” action also removes the client-owned `%APPDATA%\Medialog\SigningClient` settings directory. It does not remove server data, Root CA certificates, or private keys.

Server endpoint selection, Root CA trust and CSR enrollment are not yet implemented in the installer. Those remain separate client onboarding work.

Build and acceptance instructions: [Installer README](../README.md) and [Installer 2.0 audit](../INSTALLER_2_0_AUDIT.md).
