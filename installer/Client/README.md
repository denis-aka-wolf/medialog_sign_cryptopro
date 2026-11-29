# Client Setup

Client Setup supports two install scopes:

- Per-user: binaries under `%LOCALAPPDATA%\Programs\Medialog`, no elevation.
- Per-machine: binaries under Program Files, elevated installation.

When invoked by Server Setup, it must run unelevated as the original interactive user and select per-user scope. It must not install a client profile for the service identity or the elevated administrator account.

The wizard collects the Signing Service URL/port, establishes Root CA trust through an explicit verifiable action, and performs the existing CSR enrollment flow. It never grants the Admin role. The user's private key remains in the Windows/CryptoPro-managed key store and is never exported.

Roaming preferences may be stored in `%APPDATA%\Medialog`; executables and Flutter runtime files must not be installed in Roaming.
