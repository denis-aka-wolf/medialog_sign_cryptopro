# Server Setup 2.0

The release installer is `installer/Inno/Server.iss` (Inno Setup 6/7). It packages the self-contained Signing Service, x64 Native Bridge and the .NET 10 service provisioning helper.

## CryptoPro prerequisites

The target machine must have the following vendor components installed before running Setup:

- CryptoPro CSP x64, installed, licensed and configured.
- CryptoPro CAdES SDK 2.0.15273 x64 assembly `CryptoPro.PKI.CAdES` version 2.0.0.0. The server installer includes the vendor package `cadessdk_2.0.15273.msi` and installs it silently only when the exact x64 assembly is absent from the GAC.
- CryptoPro CAdES C API Runtime x64. The server installer also includes `cades-x64.msi` and installs it only if the Native Bridge preflight still reports a missing C API runtime after the SDK assembly check/install.
- No separate Microsoft Visual C++ Redistributable is required for Native Bridge: it is built with the MSVC runtime statically linked.

These are two distinct MSI packages with separate roles in this deployment. The SDK MSI supplies the Side-by-Side/GAC assembly referenced by the Native Bridge manifest; the C API Runtime MSI supplies the native CAdES runtime DLL. The COM package `cadescom-x64.msi` is not a replacement for either package.

CryptoPro CSP remains a separate machine-level prerequisite and is not installed automatically because its licensed installer is not part of this repository. Both bundled CryptoPro MSI packages must be redistributed only where permitted by the applicable CryptoPro license.

## Installation preflight

Before stopping or modifying an existing Medialog Windows service, Setup launches the bundled Native Bridge in status mode. It checks that:

- the CAdES DLL is loaded by the x64 process;
- at least one CryptoPro CSP provider is registered and visible.

Before the Native Bridge preflight, Setup checks for the exact x64 GAC assembly at `%WINDIR%\assembly\GAC_64\CryptoPro.PKI.CAdES\2.0.0.0__a6d31b994cfcddc4\CryptoPro.PKI.CAdES.DLL`. If it is absent, Setup installs the bundled `cadessdk_2.0.15273.msi` silently with `/qn /norestart`, logs to `%ProgramData%\Medialog\SigningService\logs\cades-sdk-install.log`, and verifies that the assembly appeared. It then runs the Native Bridge preflight. Only when the helper identifies a missing native CAdES DLL/runtime does Setup install `cades-x64.msi`, log to `cades-runtime-install.log`, and repeat the Bridge check. A missing CryptoPro CSP provider or any other unrelated preflight failure aborts without attempting to install either MSI. If any post-install check fails, Setup aborts before stopping or modifying the existing service. Native Bridge statically links the MSVC runtime. `0xC000007B` indicates an architecture or binary-format problem.

When the SDK/Runtime installation or the Native Bridge preflight fails, interactive Setup opens a diagnostic window with two selectable tabs: `CAdES SDK` displays the complete `cades-sdk-install.log`, and `CAdES Runtime` displays the complete `cades-runtime-install.log`. If a log was not created, the corresponding tab displays its expected path and explains that the file is missing. The original log files are retained under `%ProgramData%\\Medialog\\SigningService\\logs`. The diagnostic window is not shown for silent installations; the log files remain available at the same paths. The same check is repeated by the provisioning helper immediately before service configuration. This machine-level preflight runs under the elevated installer identity. It does not prove that the configured service identity can access a certificate or private-key container.

## Service identity and acceptance

The wizard collects bind IP, advertised DNS/IP, HTTPS port and a dedicated Windows service account. The helper validates the account SID, grants/checks `SeServiceLogonRight`, validates the service logon, applies ACLs, configures the Windows service and firewall rule, and waits for HTTPS `/api/v1/health`.

A successful health response confirms application startup only. It does not prove access to the intended private-key container or successful signing under the service identity. Before production use, test the service with its final Windows identity and profile, verify access to the required certificate/private key, and perform a real test signature through the HTTP API.

## Uninstall and retained data

Normal uninstall removes the service, product firewall rule and binaries while preserving `%ProgramData%\Medialog\SigningService`, including a retained `appsettings.json` copy. Reinstall restores it and merges new defaults. Full uninstall is a separate destructive action and removes ProgramData after confirmation. Private keys in Windows/CryptoPro stores are not automatically deleted.

See [Installer README](../README.md) and [Installer 2.0 audit](../INSTALLER_2_0_AUDIT.md).
