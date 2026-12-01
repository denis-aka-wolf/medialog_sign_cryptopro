# Server Setup 2.0

The release installer is `installer/Inno/Server.iss` (Inno Setup 6/7). It packages the self-contained Signing Service, x64 Native Bridge and the .NET 10 service provisioning helper.

## CryptoPro prerequisites

The target machine must have the following vendor components installed before running Setup:

- CryptoPro CSP x64, installed, licensed and configured.
- CryptoPro CAdES C API Runtime x64. The server installer includes the repository's official `cades-x64.msi` and installs it silently only when the initial Native Bridge preflight fails.
- No separate Microsoft Visual C++ Redistributable is required for Native Bridge: it is built with the MSVC runtime statically linked.

Do not confuse the CAdES C API Runtime with the separate COM runtime package `cadescom-x64.msi`. The COM package does not replace `cades-x64.msi`. The full SDK installer is a development dependency, not a production runtime prerequisite.

CryptoPro CSP remains a separate machine-level prerequisite and is not installed automatically because its licensed installer is not part of this repository. The CAdES C API Runtime MSI is bundled with the server installer; confirm that redistribution is permitted by the applicable CryptoPro license and deploy only the vendor-provided package.

## Installation preflight

Before stopping or modifying an existing Medialog Windows service, Setup launches the bundled Native Bridge in status mode. It checks that:

- the CAdES DLL is loaded by the x64 process;
- at least one CryptoPro CSP provider is registered and visible.

Setup first runs a silent Native Bridge preflight. Only when the helper identifies a missing CAdES DLL/runtime does Setup run the bundled `cades-x64.msi` with `/qn /norestart`, write a verbose MSI log to `%ProgramData%\\Medialog\\SigningService\\logs\\cades-runtime-install.log`, and repeat the Bridge check. Other preflight failures, such as a missing CryptoPro CSP provider, abort without running the MSI. If the post-install check fails, Setup aborts before stopping or modifying the existing service. Native Bridge statically links the MSVC runtime. `0xC000007B` indicates an architecture or binary-format problem.

The same check is repeated by the provisioning helper immediately before service configuration. This machine-level preflight runs under the elevated installer identity. It does not prove that the configured service identity can access a certificate or private-key container.

## Service identity and acceptance

The wizard collects bind IP, advertised DNS/IP, HTTPS port and a dedicated Windows service account. The helper validates the account SID, grants/checks `SeServiceLogonRight`, validates the service logon, applies ACLs, configures the Windows service and firewall rule, and waits for HTTPS `/api/v1/health`.

A successful health response confirms application startup only. It does not prove access to the intended private-key container or successful signing under the service identity. Before production use, test the service with its final Windows identity and profile, verify access to the required certificate/private key, and perform a real test signature through the HTTP API.

## Uninstall and retained data

Normal uninstall removes the service, product firewall rule and binaries while preserving `%ProgramData%\Medialog\SigningService`, including a retained `appsettings.json` copy. Reinstall restores it and merges new defaults. Full uninstall is a separate destructive action and removes ProgramData after confirmation. Private keys in Windows/CryptoPro stores are not automatically deleted.

See [Installer README](../README.md) and [Installer 2.0 audit](../INSTALLER_2_0_AUDIT.md).
