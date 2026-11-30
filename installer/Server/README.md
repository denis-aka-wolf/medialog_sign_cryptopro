# Server Setup 2.0

The release installer is `installer/Inno/Server.iss` (Inno Setup 6). It packages the self-contained Signing Service, Native Bridge and the .NET 10 service provisioning helper.

The wizard collects bind IP, advertised DNS/IP, HTTPS port and a dedicated Windows service account. The helper checks machine-level CryptoPro CSP/CAdES readiness through Native Bridge, validates the account SID, grants/checks `SeServiceLogonRight`, validates the service logon, applies ACLs, configures the Windows service and firewall rule, and waits for HTTPS `/api/v1/health`.

The machine-level preflight confirms the vendor components are installed for the elevated installer identity. A health response confirms application startup only. Neither proves access to the intended private-key container or successful signing under the service identity. Those require target-Windows tests under the service identity.

Normal uninstall removes the service, product firewall rule and binaries while preserving `%ProgramData%\Medialog\SigningService`, including a retained `appsettings.json` copy. Reinstall restores it and merges new defaults. Full uninstall is a separate destructive action and removes ProgramData after confirmation. Private keys in Windows/CryptoPro stores are not automatically deleted.

Do not deploy to production until the service identity/profile has passed CryptoPro and test-signature acceptance. See [Installer README](../README.md) and [Installer 2.0 audit](../INSTALLER_2_0_AUDIT.md).
