# Server Setup 2.0

The release installer is `installer/Inno/Server.iss` (Inno Setup 6/7). It packages the self-contained Signing Service, x64 Native Bridge and the .NET 10 service provisioning helper.

## CryptoPro prerequisites

The target machine must have:

- CryptoPro CSP x64, installed, licensed and configured.
- CryptoPro CAdES C API Runtime x64. The server installer bundles `docs/pki_sdk_docs/SDK/bin/cades-x64.msi` and installs it automatically when the Native Bridge preflight reports that its CAdES runtime or Side-by-Side dependency is missing.
- No separate Microsoft Visual C++ Redistributable is required for Native Bridge: it is built with the MSVC runtime statically linked.

The full developer package `cadessdk_2.0.15273.msi` is not a server runtime prerequisite and is deliberately not installed by the server setup. It installs the SDK under Program Files (x86) and, as observed in the tested installation log, registers the x86 Side-by-Side assembly `CryptoPro.PKI.CAdES` version `2.0.14725.0`. That x86 assembly cannot satisfy the x64 Native Bridge dependency. The x64 runtime package is `cades-x64.msi`. The COM package `cadescom-x64.msi` is not required because the Native Bridge calls the C API directly and does not use the COM API.

CryptoPro CSP remains a separate machine-level prerequisite and is not installed automatically because its licensed installer is not part of this repository. The bundled CAdES Runtime MSI must be redistributed only where permitted by the applicable CryptoPro license.

## Installation preflight

Before stopping or modifying an existing Medialog Windows service, Setup launches the bundled x64 Native Bridge in status mode. It checks that:

- the CAdES DLL is loaded by the x64 process;
- at least one CryptoPro CSP provider is registered and visible.

If the Bridge preflight reports a missing CAdES runtime, including Side-by-Side activation error 14001 for the required `CryptoPro.PKI.CAdES` assembly, the installer runs the bundled `cades-x64.msi` silently with `/qn /norestart`, logs to `%ProgramData%\Medialog\SigningService\logs\cades-runtime-install.log`, and repeats the Bridge check. The installer does not install the x86 SDK package as a workaround. A missing CryptoPro CSP provider or any unrelated preflight failure aborts without attempting to install CAdES Runtime. If the post-install check fails, Setup aborts before stopping or modifying the existing service.

Native Bridge statically links the MSVC runtime. `0xC000007B` indicates an architecture or binary-format problem.

When CAdES Runtime installation or the Native Bridge preflight fails, interactive Setup opens a diagnostic window with the complete `cades-runtime-install.log`. If the log was not created, the window displays its expected path and explains that the file is missing. The original log is retained under `%ProgramData%\Medialog\SigningService\logs`. The diagnostic window is not shown for silent installations; the log remains available at the same path. The same Bridge preflight is repeated by the provisioning helper immediately before service configuration. This machine-level preflight runs under the elevated installer identity. It does not prove that the configured service identity can access a certificate or private-key container.

## Administrator privileges

The Inno Setup package declares `PrivilegesRequired=admin`, so Windows requests elevation before installation starts. If the provisioning helper is launched directly without an elevated administrator token, it displays a warning explaining that installation, upgrade, uninstall and Windows service management require administrator rights. The automated silent Native Bridge preflight is excluded from this warning so it cannot interrupt Setup's prerequisite checks. The actual service installation also performs an administrator-role check before making changes.

## Service identity and acceptance

The Inno wizard collects bind IP, advertised DNS/IP and HTTPS port. During service provisioning, a dedicated account-selection dialog detects whether the local `.\MedialogSign` account exists and displays the account currently assigned to the service, if any. On a first install, the operator can use the existing `.\MedialogSign`, create it, or specify another Windows account. During an upgrade, the current service identity can be retained; if it is not `.\MedialogSign`, the dialog also offers to use or create `.\MedialogSign`, or specify another account. If the current identity is already `.\MedialogSign`, the choices are to retain it or use another account. The helper creates the local account through the Windows NetUserAdd API when requested, validates supplied credentials without putting the password on a process command line, validates the account SID, grants/checks `SeServiceLogonRight`, applies ACLs, configures the Windows service and firewall rule, and waits for HTTPS `/api/v1/health`.

A successful health response confirms application startup only. It does not prove access to the intended private-key container or successful signing under the service identity. Before production use, test the service with its final Windows identity and profile, verify access to the required certificate/private key, and perform a real test signature through the HTTP API.

## Uninstall and retained data

Normal uninstall removes the service, product firewall rule and binaries while preserving `%ProgramData%\Medialog\SigningService`, including a retained `appsettings.json` copy. Reinstall restores it and merges new defaults. Full uninstall is a separate destructive action and removes ProgramData after confirmation. Private keys in Windows/CryptoPro stores are not automatically deleted.

See [Installer README](../README.md) and [Installer 2.0 audit](../INSTALLER_2_0_AUDIT.md).
