# Server Setup 2.0

The release installer is `installer/Inno/Server.iss` (Inno Setup 6/7). It packages the self-contained Signing Service, x64 Native Bridge and the .NET 10 service provisioning helper.

## CryptoPro prerequisites

The target machine must have the following vendor components installed before running Setup:

- CryptoPro CSP x64, installed, licensed and configured.
- CryptoPro CAdES C API Runtime x64. The required runtime DLL is `cades.dll`; use the official `cades-x64.msi` package.
- No separate Microsoft Visual C++ Redistributable is required for Native Bridge: it is built with the MSVC runtime statically linked.

Do not confuse the CAdES C API Runtime with the separate COM runtime package `cadescom-x64.msi`. The COM package does not replace `cades-x64.msi`. The full SDK installer is a development dependency, not a production runtime prerequisite.

CryptoPro CSP and CAdES Runtime are licensed vendor components. They are not embedded into the Medialog installer and must be obtained and installed according to CryptoPro licensing and deployment terms.

## Installation preflight

Before stopping or modifying an existing Medialog Windows service, Setup launches the bundled Native Bridge in status mode. It checks that:

- the CAdES DLL is loaded by the x64 process;
- at least one CryptoPro CSP provider is registered and visible.

If Native Bridge cannot start, Setup reports its Windows process exit code. In particular, `0xC0000135` points to a missing DLL dependency; the diagnostic directs the administrator to check CAdES C API Runtime x64 (`cades-x64.msi`). Native Bridge statically links the MSVC runtime. `0xC000007B` indicates an architecture or binary-format problem. A failed preflight aborts the installation before the existing service is stopped.

The same check is repeated by the provisioning helper immediately before service configuration. This machine-level preflight runs under the elevated installer identity. It does not prove that the configured service identity can access a certificate or private-key container.

## Service identity and acceptance

The wizard collects bind IP, advertised DNS/IP, HTTPS port and a dedicated Windows service account. The helper validates the account SID, grants/checks `SeServiceLogonRight`, validates the service logon, applies ACLs, configures the Windows service and firewall rule, and waits for HTTPS `/api/v1/health`.

A successful health response confirms application startup only. It does not prove access to the intended private-key container or successful signing under the service identity. Before production use, test the service with its final Windows identity and profile, verify access to the required certificate/private key, and perform a real test signature through the HTTP API.

## Uninstall and retained data

Normal uninstall removes the service, product firewall rule and binaries while preserving `%ProgramData%\Medialog\SigningService`, including a retained `appsettings.json` copy. Reinstall restores it and merges new defaults. Full uninstall is a separate destructive action and removes ProgramData after confirmation. Private keys in Windows/CryptoPro stores are not automatically deleted.

See [Installer README](../README.md) and [Installer 2.0 audit](../INSTALLER_2_0_AUDIT.md).
