# Server Setup

Server Setup will install the Signing Service as a Windows Service and then launch Client Setup unelevated in the original interactive user's session, using per-user scope.

Fixed defaults:

- Bind address: `0.0.0.0`.
- Service identity: separately specified Windows user account.
- Client installation: current user only.
- HTTPS port: administrator must confirm or change it; validate availability before installation.
- Advertised DNS/IP: separately selected from bind address and used for TLS SAN and client endpoint.

`LocalSystem` is prohibited. It must not appear as a selectable account, fallback, command-line mode, or service configuration default.

The service account must have a loaded user profile and the minimum required ACLs. The installer must validate CryptoPro provider/runtime availability and perform certificate/private-key access and a real signing test under the actual service identity. A failed cryptographic test is a failed installation, not a warning that can be silently ignored.

Credential collection must use a secure installer UI and a protected handoff to Windows service configuration. Passwords must never be persisted or logged.
