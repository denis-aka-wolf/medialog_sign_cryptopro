# Server Setup

The initial Server Setup bootstrapper is implemented and staged as `artifacts/installer-staging/Installers/Server/Medialog-Server-Setup.exe`. It installs the service payload and registers/starts a Windows Service. Client Setup handoff is not implemented yet.

Fixed defaults:

- Bind address: `0.0.0.0`.
- Service identity: separately specified Windows user account.
- Client installation: current user only.
- HTTPS port: administrator must confirm or change it; validate availability before installation.
- Advertised DNS/IP: separately selected from bind address and used for TLS SAN and client endpoint.

`LocalSystem` is prohibited. It must not appear as a selectable account, fallback, command-line mode, or service configuration default.

The account must already exist and have `Log on as a service`. The current bootstrapper applies basic ProgramData and Program Files ACLs, but does not yet grant/verify the LSA right, validate CryptoPro provider/runtime availability, prove private-key access, or perform a real signing test under the service identity. Treat service registration/start as installation staging only, not successful cryptographic acceptance.

Credential collection must use a secure installer UI and a protected handoff to Windows service configuration. Passwords must never be persisted or logged.
