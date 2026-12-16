using System.ComponentModel;
using System.Diagnostics;
using Microsoft.Win32;
using System.Net;
using System.Security.Cryptography;
using System.Net.Http;
using System.Net.Sockets;
using System.Net.NetworkInformation;
using System.Net.Security;
using System.Security.Cryptography.X509Certificates;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Medialog.ServiceProvisioner;

internal static class Program
{
    private const string ServiceName = "MedialogSign";
    private const string LegacyServiceName = "MedialogSigningService";
    private const string ServiceAccount = @"NT SERVICE\MedialogSign";
    private const string ServiceDisplayName = "Medialog CryptoPro Signing Service (MedialogSign)";
    private const string FirewallRuleName = "Medialog Signing Service HTTPS";
    private const string ManagedRootFriendlyName = "Medialog Signing Service Managed Root CA";
    private const string ManagedIssuingFriendlyName = "Medialog Signing Service Managed Issuing CA";

    [STAThread]
    private static int Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        Dictionary<string, string>? options = null;
        string? installResultFile = null;
        try
        {
            options = Parse(args);
            if (options.TryGetValue("result-file", out var resultPath))
                installResultFile = resultPath;

            // The preflight is intentionally silent because Inno Setup invokes it
            // automatically, potentially more than once. All interactive/helper
            // modes warn when launched without an elevated administrator token.
            if (!options.ContainsKey("preflight") && !IsAdministrator())
            {
                MessageBox.Show(
                    "Помощник Medialog Sign запущен без прав администратора. " +
                    "Для установки, обновления, удаления и управления Windows-службой " +
                    "необходимо закрыть программу и запустить её от имени администратора.",
                    "Medialog Sign: требуются права администратора",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Warning);
            }

            if (options.ContainsKey("stop")) { StopService(); return 0; }
            if (options.ContainsKey("inspect-installation"))
            {
                InspectInstallation(Required(options, "install-root"),
                    Required(options, "package-version"), Required(options, "output"));
                return 0;
            }
            if (options.ContainsKey("validate-upgrade"))
            {
                ValidateUpgrade(Required(options, "install-root"), Required(options, "package-version"));
                return 0;
            }
            if (options.ContainsKey("uninstall"))
            {
                if (!options.ContainsKey("full-cleanup"))
                    PreserveConfigurationForUninstall();
                var serviceAccountBeforeRemoval = GetServiceAccount() ?? GetServiceAccount(LegacyServiceName);
                if (serviceAccountBeforeRemoval is not null)
                    PersistServiceIdentity(serviceAccountBeforeRemoval);
                RemoveService();
                RemoveFirewallRule();
                // Product removal never deletes PKI certificates, private keys,
                // or machine trust entries installed by this product.
                // Full cleanup removes application state but retains PKI material.
                if (options.ContainsKey("full-cleanup"))
                    ResetApplicationDataPreservingPki();
                return 0;
            }
            if (options.ContainsKey("export-settings"))
            {
                ExportSettings(Required(options, "install-root"), Required(options, "output"));
                return 0;
            }
            if (options.ContainsKey("connection-info"))
            {
                WriteConnectionInfo(Required(options, "output"), Required(options, "advertised"),
                    int.Parse(Required(options, "port"), System.Globalization.CultureInfo.InvariantCulture));
                return 0;
            }
            if (options.ContainsKey("diagnostics"))
            {
                ShowDiagnostics();
                return 0;
            }
            if (options.ContainsKey("preflight"))
            {
                RunBridgePreflight(Required(options, "bridge"));
                return 0;
            }
            if (!options.ContainsKey("install"))
                throw new ArgumentException("Неизвестный режим помощника установки.");

            var installRoot = Required(options, "install-root");
            var bind = Required(options, "bind");
            var advertised = Required(options, "advertised");
            var portText = Required(options, "port");
            if (!int.TryParse(portText, out var port) || port is < 1 or > 65535)
                throw new ArgumentException("Некорректный HTTPS-порт.");
            var accountMode = options.TryGetValue("account-mode", out var mode) ? mode : "virtual";
            var requestedAccount = options.TryGetValue("service-account", out var account) ? account : "";
            var resultFile = options.TryGetValue("result-file", out var outputPath) ? outputPath : null;
            var fullReinstall = options.ContainsKey("full-reinstall");
            Install(installRoot, bind, advertised, port, accountMode, requestedAccount, resultFile, fullReinstall);
            return 0;
        }
        catch (OperationCanceledException)
        {
            if (options?.ContainsKey("install") == true)
            {
                TryWriteResultFile(installResultFile,
                    "НАСТРОЙКА ОТМЕНЕНА\r\nОперация отменена пользователем. Помощник попытается восстановить прежнее состояние службы; подробности доступны в журнале.");
                try
                {
                    if (GetServiceAccount() is not null)
                    {
                        var restore = RunProcess("sc.exe", $"start {ServiceName}");
                        WriteLog($"Installation was cancelled. Attempted to restore the previous service state. ExitCode={restore.ExitCode}; Output={restore.Output.Trim()}");
                    }
                }
                catch (Exception restoreError)
                {
                    try { WriteLog($"Installation was cancelled, but restoring the previous service state failed: {restoreError}"); } catch { }
                }
            }
            return 2;
        }
        catch (Exception ex)
        {
            WriteLog($"ERROR {ex.GetType().FullName}: {ex.Message}{Environment.NewLine}{ex}");
            if (options?.ContainsKey("install") == true)
            {
                TryWriteResultFile(installResultFile,
                    "ОШИБКА НАСТРОЙКИ WINDOWS-СЛУЖБЫ\r\n\r\n" +
                    ex.GetType().FullName + ": " + ex.Message + "\r\n\r\n" + ex +
                    "\r\n\r\nОсновной журнал: " + Path.Combine(DataRoot, "logs", "installer.log") +
                    "\r\nРезервный журнал: " + Path.Combine(Path.GetTempPath(), "Medialog", "SigningService", "installer.log"));
            }

            // Inno Setup uses this mode for a silent probe. Never show a modal
            // MessageBox here: the installer must be able to install the runtime
            // and then repeat the probe automatically.
            if (options?.ContainsKey("preflight") == true)
            {
                var details = ex.ToString();
                var hasSideBySideActivationError = false;
                for (Exception? current = ex; current is not null; current = current.InnerException)
                {
                    if (current is Win32Exception { NativeErrorCode: 14001 })
                    {
                        hasSideBySideActivationError = true;
                        break;
                    }
                }

                // This preflight launches only the bundled x64 CAdES Native Bridge.
                // Windows error 14001 means its activation context could not be created;
                // allow the installer to install the matching x64 CAdES Runtime MSI.
                var missingCadesSideBySideAssembly = hasSideBySideActivationError;

                if (details.Contains("cades.dll", StringComparison.OrdinalIgnoreCase) ||
                    details.Contains("cades-x64.msi", StringComparison.OrdinalIgnoreCase) ||
                    details.Contains("0xC0000135", StringComparison.OrdinalIgnoreCase) ||
                    ex.InnerException is Win32Exception { NativeErrorCode: 126 } ||
                    missingCadesSideBySideAssembly)
                    return 10; // CAdES C API Runtime is missing or incomplete; installer may install its MSI.
                return 11; // A different prerequisite or Bridge check failed.
            }

            MessageBox.Show(ex.Message, "Medialog Sign: ошибка настройки службы",
                MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }

    private static string DataRoot => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
        "Medialog", "SigningService");

    private static string Required(Dictionary<string, string> options, string name) =>
        options.TryGetValue(name, out var value) && !string.IsNullOrWhiteSpace(value)
            ? value : throw new ArgumentException($"Не указан обязательный параметр --{name}.");

    private static Dictionary<string, string> Parse(string[] args)
    {
        var result = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < args.Length; i++)
        {
            var key = args[i].TrimStart('-', '/');
            if (key.Length == 0) continue;
            if (key is "stop" or "uninstall" or "full-cleanup" or "diagnostics" or "export-settings" or "connection-info" or "install" or "preflight" or "inspect-installation" or "validate-upgrade" or "full-reinstall")
                result[key] = "true";
            else if (i + 1 < args.Length)
                result[key] = args[++i];
            else
                throw new ArgumentException($"Для параметра --{key} не задано значение.");
        }
        return result;
    }

    private static void Install(string installRoot, string bind, string advertised, int port,
        string accountMode, string requestedAccount, string? resultFile, bool fullReinstall)
    {
        EnsureAdministrator();
        if (!IPAddress.TryParse(bind, out var bindAddress))
            throw new InvalidOperationException("Адрес прослушивания должен быть IP-адресом.");
        if (advertised == "0.0.0.0" || advertised.Contains('*') ||
            (!IPAddress.TryParse(advertised, out _) && Uri.CheckHostName(advertised) != UriHostNameType.Dns))
            throw new InvalidOperationException("Внешний адрес должен быть конкретным DNS-именем или IP-адресом.");

        var root = Path.GetFullPath(installRoot);
        var serviceExe = Path.Combine(root, "Medialog.SigningService.exe");
        var configPath = Path.Combine(root, "appsettings.json");
        var defaultsPath = Path.Combine(root, "appsettings.defaults.json");
        var bridgePath = Path.Combine(root, "cryptopro_native_bridge.exe");
        if (!File.Exists(serviceExe) || !File.Exists(defaultsPath) || !File.Exists(bridgePath))
            throw new FileNotFoundException("Пакет сервера неполон: отсутствует EXE, appsettings.defaults.json или Native Bridge.");

        // Probe the requested endpoint, then release the socket before starting Kestrel.
        // A using declaration here would keep the port bound until Install() returns,
        // causing the service itself to fail with AddressAlreadyInUse.
        using (var portProbe = new Socket(bindAddress.AddressFamily, SocketType.Stream, ProtocolType.Tcp))
        {
            try { portProbe.Bind(new IPEndPoint(bindAddress, port)); }
            catch (SocketException ex)
            {
                throw new InvalidOperationException($"Порт {port} на адресе {bind} недоступен. Возможно, он уже занят другой службой.", ex);
            }
        }

        RunBridgePreflight(bridgePath);

        if (fullReinstall)
        {
            // Do not touch ProgramData while either current or legacy service can
            // still hold log/database handles. Inno Setup stops the service too,
            // but the provisioner must enforce this invariant itself.
            StopService();
            // Recreate the current service so the account selected in the full-reinstall
            // wizard is actually applied. Keeping the SCM registration would make
            // CreateOrUpdateService preserve its previous StartName unconditionally.
            RemoveServiceByName(ServiceName);
            ResetApplicationDataPreservingPki();
            if (File.Exists(configPath)) File.Delete(configPath);
        }

        Directory.CreateDirectory(Path.Combine(DataRoot, "data"));
        Directory.CreateDirectory(Path.Combine(DataRoot, "logs"));
        Directory.CreateDirectory(Path.Combine(DataRoot, "backups"));
        RepairInstallerLogAcl();
        if (fullReinstall)
            WriteLog("Full reinstall selected: application database/configuration/logs were reset; PKI certificates, private keys, trust stores and lifecycle state were preserved.");
        ConfigureServiceJson(configPath, defaultsPath, bindAddress, advertised, port);

        // On upgrades, preserve the identity already configured on the service.
        // On a fresh install, use the account selected in the installer wizard.
        var existingAccount = GetServiceAccount();
        // Full reinstall is an explicit identity-selection boundary: do not silently
        // restore a retained/legacy account after the operator chose another option.
        var retainedAccount = fullReinstall
            ? existingAccount
            : existingAccount ?? ReadRetainedServiceAccount() ?? GetServiceAccount(LegacyServiceName);
        var targetAccount = retainedAccount ?? (accountMode switch
        {
            "virtual" => ServiceAccount,
            "system" => "LocalSystem",
            "user" when !string.IsNullOrWhiteSpace(requestedAccount) => requestedAccount.Trim(),
            "user" => throw new InvalidOperationException("Для пользовательской учётной записи не задано имя."),
            _ => throw new InvalidOperationException("Неизвестный тип учётной записи службы.")
        });
        var targetIsUser = ClassifyServiceAccount(targetAccount) == "Обычная пользовательская учётная запись";
        if (existingAccount is null && targetIsUser)
            GrantServiceLogonRight(ResolveSid(targetAccount));
        var servicePassword = existingAccount is null && targetIsUser
            ? PromptForServicePassword(targetAccount)
            : null;
        try
        {
            if (servicePassword is not null)
                ValidateServiceCredentials(targetAccount, servicePassword);
            CreateOrUpdateService(serviceExe, targetAccount, servicePassword);
        }
        catch
        {
            servicePassword?.Dispose();
            throw;
        }
        var actualServiceAccount = GetServiceAccount() ?? targetAccount;
        PersistServiceIdentity(actualServiceAccount);
        var sidType = RunProcess("sc.exe", $"sidtype {ServiceName} unrestricted");
        if (sidType.ExitCode != 0)
            throw new InvalidOperationException($"Не удалось включить Service SID для {ServiceName}. Код sc.exe: {sidType.ExitCode}. {sidType.Output}");

        var serviceSid = ResolveSid(ServiceAccount);
        ApplyAcl(DataRoot, serviceSid, "(OI)(CI)M");
        ApplyAcl(root, serviceSid, "(OI)(CI)RX");

        // On upgrades, the recursive ProgramData ACL above also touched the
        // protected trust directory. Reapply its deny before starting the service.
        var existingTrustDirectory = Path.Combine(DataRoot, "trust");
        if (Directory.Exists(existingTrustDirectory))
            ProtectTrustDirectory(existingTrustDirectory);

        StartInstalledService();
        ConfigureFirewall(port);
        WaitForHealth(bindAddress, port);
        InstallMachineTrust();

        // Keep the legacy service registration disabled for rollback. Health only
        // proves the HTTPS endpoint, not access to existing CryptoPro private keys.
        DisableLegacyService();

        WriteLog($"Service started and HTTPS health check passed. Identity={actualServiceAccount}; type={ClassifyServiceAccount(actualServiceAccount)}; service={ServiceName}; endpoint={advertised}:{port}.");
        if (!string.IsNullOrWhiteSpace(resultFile))
            WriteConnectionInfo(resultFile, advertised, port, actualServiceAccount);
    }

    private static void WriteConnectionInfo(string outputPath, string advertised, int port, string? serviceAccount = null)
    {
        var lines = new List<string>
        {
            "УСТАНОВКА ЗАВЕРШЕНА: служба запущена, HTTPS health check пройден.",
            serviceAccount is null ? "" : $"Служба: {ServiceName}; учётная запись: {serviceAccount}",
            "",
            $"ОСНОВНОЙ АДРЕС (имя из конфигурации сервера): https://{FormatHost(advertised)}:{port}",
            "",
            "ЛОКАЛЬНЫЕ АДРЕСА:"
        };
        lines.Add($"https://localhost:{port}");
        lines.Add($"https://127.0.0.1:{port}");

        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
        {
            "localhost", "127.0.0.1", advertised
        };
        var machineName = Environment.MachineName;
        if (seen.Add(machineName))
            lines.Add($"https://{FormatHost(machineName)}:{port} (имя компьютера)");

        try
        {
            var hostEntry = Dns.GetHostEntry(Dns.GetHostName());
            var fqdn = hostEntry.HostName?.TrimEnd('.');
            if (!string.IsNullOrWhiteSpace(fqdn) && seen.Add(fqdn))
                lines.Add($"https://{FormatHost(fqdn)}:{port} (DNS/FQDN)");
        }
        catch (SocketException ex)
        {
            lines.Add($"Полное DNS-имя определить не удалось: {ex.Message}");
        }

        lines.Add("");
        lines.Add("IPv4-АДРЕСА СЕТЕВЫХ ИНТЕРФЕЙСОВ:");
        var addresses = new SortedSet<string>(StringComparer.Ordinal);
        try
        {
            foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (adapter.OperationalStatus != OperationalStatus.Up ||
                    adapter.NetworkInterfaceType == NetworkInterfaceType.Loopback)
                    continue;

                foreach (var unicast in adapter.GetIPProperties().UnicastAddresses)
                {
                    var address = unicast.Address;
                    if (address.AddressFamily != AddressFamily.InterNetwork ||
                        IPAddress.IsLoopback(address) ||
                        address.ToString().StartsWith("169.254.", StringComparison.Ordinal))
                        continue;
                    addresses.Add(address.ToString());
                }
            }
        }
        catch (NetworkInformationException ex)
        {
            lines.Add($"Не удалось перечислить сетевые интерфейсы: {ex.Message}");
        }

        if (addresses.Count == 0)
            lines.Add("(Активные IPv4-адреса не обнаружены)");
        else
            foreach (var address in addresses)
                lines.Add($"https://{address}:{port}");

        lines.Add("");
        var rootCertificatePath = Path.Combine(DataRoot, "pki", "root-ca.cer");
        if (File.Exists(rootCertificatePath))
        {
            var rootCertificateBytes = File.ReadAllBytes(rootCertificatePath);
            var rootFingerprint = Convert.ToHexString(SHA256.HashData(rootCertificateBytes));
            lines.Add("MEDIALOG ROOT CA (публичный сертификат):");
            lines.Add(rootCertificatePath);
            lines.Add($"SHA-256: {rootFingerprint}");
            lines.Add("Перед передачей клиенту сверяйте SHA-256 по независимому доверенному каналу.");
            lines.Add("СИСТЕМНЫЕ ХРАНИЛИЩА СЕРВЕРА:");
            lines.Add("Medialog Root CA: LocalMachine\\Root");
            lines.Add("Medialog Issuing CA: LocalMachine\\CA");
            lines.Add("Приватные ключи CA и TLS-сертификат остаются в CurrentUser\\MY учётной записи службы.");
        }
        else
        {
            lines.Add("ПРЕДУПРЕЖДЕНИЕ: публичный сертификат Medialog Root CA не найден в ProgramData.");
        }

        lines.Add("");
        lines.Add("TLS SAN: основной DNS/IP, имя компьютера, доступное FQDN-имя и активные IPv4-адреса сетевых интерфейсов включаются в серверный сертификат.");
        lines.Add("При изменении сетевых адресов служба обновляет SAN сертификата автоматически. Новые TLS-соединения используют актуальный сертификат.");
        lines.Add("Для подключения с другого компьютера также требуется доступность TCP-порта и разрешающее правило Windows Firewall.");
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(outputPath))!);
        File.WriteAllLines(outputPath, lines, new System.Text.UTF8Encoding(true));
    }

    private static string FormatHost(string host) =>
        IPAddress.TryParse(host, out var address) && address.AddressFamily == AddressFamily.InterNetworkV6
            ? $"[{host}]" : host;

    private static void RunBridgePreflight(string bridgePath)
    {
        using var process = new Process
        {
            StartInfo = new ProcessStartInfo(bridgePath)
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardInput = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                StandardOutputEncoding = System.Text.Encoding.UTF8,
                StandardErrorEncoding = System.Text.Encoding.UTF8
            }
        };

        try
        {
            process.Start();
            process.StandardInput.WriteLine("{\"action\":\"status\"}");
            process.StandardInput.Close();
            var stdoutTask = process.StandardOutput.ReadToEndAsync();
            var stderrTask = process.StandardError.ReadToEndAsync();
            process.WaitForExit();
            Task.WaitAll(stdoutTask, stderrTask);

            if (process.ExitCode != 0)
            {
                var exitCode = unchecked((uint)process.ExitCode);
                var exitHex = $"0x{exitCode:X8}";
                var diagnostic = exitCode switch
                {
                    0xC0000135 => "Windows не смогла загрузить одну из DLL-зависимостей Native Bridge. В первую очередь проверьте CAdES C API Runtime x64 (cades.dll): установите официальный пакет cades-x64.msi. Пакет cadescom-x64.msi не является его заменой. Native Bridge собирается со статически подключённой библиотекой MSVC; отдельный Visual C++ Redistributable для самого Bridge не требуется. Если ошибка сохраняется, проверьте остальные системные DLL-зависимости.",
                    0xC000007B => "Windows обнаружила DLL или EXE неверной разрядности либо повреждённый бинарный файл. Проверьте, что Native Bridge и CAdES Runtime установлены в вариантах x64.",
                    0xC0000142 => "Не удалось инициализировать одну из DLL Native Bridge. Проверьте совместимость и установку CAdES Runtime x64.",
                    _ => "Проверьте CryptoPro CSP x64 и CAdES Runtime x64, а также системные зависимости Windows."
                };
                throw new InvalidOperationException(
                    $"Native Bridge завершился до ответа. ExitCode={process.ExitCode} ({exitHex}). {diagnostic}\nПуть: {bridgePath}\nВывод: {stdoutTask.Result.Trim()}\nОшибки: {stderrTask.Result.Trim()}");
            }

            using var document = JsonDocument.Parse(stdoutTask.Result);
            var root = document.RootElement;
            if (!root.TryGetProperty("ok", out var ok) || !ok.GetBoolean())
                throw new InvalidOperationException("Native Bridge вернул ошибку при проверке CryptoPro CSP/CAdES.");
            var data = root.GetProperty("data");
            var cadesLoaded = data.GetProperty("cadesDllLoaded").GetBoolean();
            var providerCount = data.GetProperty("cryptoProProviderCount").GetInt32();
            var providers = data.GetProperty("cryptoProProviders").EnumerateArray()
                .Select(x => x.GetString()).Where(x => !string.IsNullOrWhiteSpace(x)).ToArray();
            var allProviders = data.TryGetProperty("allProviders", out var allProvidersElement)
                ? allProvidersElement.EnumerateArray().Select(x => x.GetString())
                    .Where(x => !string.IsNullOrWhiteSpace(x)).ToArray()
                : Array.Empty<string?>();
            var enumerationError = data.TryGetProperty("providerEnumerationError", out var enumerationErrorElement)
                ? enumerationErrorElement.GetInt32()
                : 0;

            if (!cadesLoaded || providerCount == 0 || enumerationError != 0)
            {
                var details = allProviders.Length == 0
                    ? "Windows не вернула список CSP."
                    : "Обнаруженные CSP: " + string.Join("; ", allProviders);
                if (enumerationError != 0)
                    details += $" Код CryptEnumProvidersW: {enumerationError} (0x{enumerationError:X8}).";
                throw new InvalidOperationException(
                    $"Проверка CryptoPro не пройдена. CAdES DLL загружена: {cadesLoaded}. " +
                    $"Провайдеров CryptoPro: {providerCount}. {details} " +
                    "Проверьте регистрацию CryptoPro CSP x64 в Windows.");
            }

            WriteLog($"Machine-level CryptoPro preflight passed. CAdES loaded; providers={string.Join("; ", providers)}. This check runs under the elevated installer identity, not the service identity.");
        }
        catch (Win32Exception ex)
        {
            var exists = File.Exists(bridgePath);
            throw new InvalidOperationException(
                $"Не удалось запустить Native Bridge. Файл существует: {exists}. Путь: {bridgePath}. " +
                $"Win32 error: {ex.NativeErrorCode} (0x{ex.NativeErrorCode:X8}). {ex.Message}", ex);
        }
        catch (JsonException ex)
        {
            throw new InvalidOperationException("Native Bridge вернул некорректный ответ при проверке CryptoPro.", ex);
        }
    }

    private static string? GetServiceAccount(string serviceName = ServiceName)
    {
        var manager = Native.OpenSCManager(null, null, 0x0001);
        if (manager == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб для проверки существующей установки.");
        IntPtr service = IntPtr.Zero;
        IntPtr buffer = IntPtr.Zero;
        try
        {
            service = Native.OpenService(manager, serviceName, 0x0001);
            if (service == IntPtr.Zero)
            {
                var error = Marshal.GetLastWin32Error();
                if (error == 1060) return null;
                throw new Win32Exception(error, "Не удалось прочитать конфигурацию существующей службы.");
            }

            Native.QueryServiceConfig(service, IntPtr.Zero, 0, out var required);
            if (required == 0)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось определить размер конфигурации существующей службы.");
            buffer = Marshal.AllocHGlobal((int)required);
            if (!Native.QueryServiceConfig(service, buffer, required, out _))
                throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось прочитать учётную запись существующей службы.");
            var config = Marshal.PtrToStructure<Native.QueryServiceConfigData>(buffer);
            var account = Marshal.PtrToStringUni(config.ServiceStartName);
            return string.IsNullOrWhiteSpace(account) ? null : account;
        }
        finally
        {
            if (buffer != IntPtr.Zero) Marshal.FreeHGlobal(buffer);
            if (service != IntPtr.Zero) Native.CloseServiceHandle(service);
            Native.CloseServiceHandle(manager);
        }
    }

    private static void InspectInstallation(string installRoot, string packageVersionText, string outputPath)
    {
        if (!Version.TryParse(packageVersionText, out var packageVersion))
            throw new ArgumentException($"Некорректная версия устанавливаемого пакета: {packageVersionText}");

        var installedAccount = GetServiceAccount();
        var legacyAccount = installedAccount is null ? GetServiceAccount(LegacyServiceName) : null;
        var installed = installedAccount is not null || legacyAccount is not null;
        var retainedAccount = installedAccount ?? ReadRetainedServiceAccount() ?? legacyAccount;
        var executable = Path.Combine(Path.GetFullPath(installRoot), "Medialog.SigningService.exe");
        string installedVersionText = "";
        Version? installedVersion = null;
        if (installed && File.Exists(executable))
        {
            installedVersionText = FileVersionInfo.GetVersionInfo(executable).FileVersion ?? "";
            if (Version.TryParse(installedVersionText, out var parsed))
                installedVersion = parsed;
        }

        var canUpgrade = installed && installedVersion is not null && installedVersion < packageVersion;
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(outputPath))!);
        File.WriteAllLines(outputPath, new[]
        {
            "[Installation]",
            $"Installed={(installed ? "1" : "0")}",
            $"InstalledVersion={installedVersionText}",
            $"PackageVersion={packageVersion}",
            $"CanUpgrade={(canUpgrade ? "1" : "0")}",
            $"RetainedServiceAccount={retainedAccount ?? ""}"
        }, new System.Text.UTF8Encoding(false));
    }

    private static void ValidateUpgrade(string installRoot, string packageVersionText)
    {
        if (!Version.TryParse(packageVersionText, out var packageVersion))
            throw new ArgumentException($"Некорректная версия устанавливаемого пакета: {packageVersionText}");

        if (GetServiceAccount() is null && GetServiceAccount(LegacyServiceName) is null)
            throw new InvalidOperationException("Режим «Обновление» доступен только при наличии установленной службы.");

        var executable = Path.Combine(Path.GetFullPath(installRoot), "Medialog.SigningService.exe");
        if (!File.Exists(executable))
            throw new InvalidOperationException("Не найден исполняемый файл установленной версии. Безопасное сравнение версий невозможно.");

        var installedText = FileVersionInfo.GetVersionInfo(executable).FileVersion ?? "";
        if (!Version.TryParse(installedText, out var installedVersion))
            throw new InvalidOperationException($"Не удалось определить версию установленного сервера: '{installedText}'. Обновление остановлено.");

        if (installedVersion >= packageVersion)
            throw new InvalidOperationException(
                $"Обновление запрещено: установленная версия {installedVersion} не ниже версии пакета {packageVersion}. Для переустановки выберите один из режимов переустановки.");
    }

    private static void ResetApplicationDataPreservingPki()
    {
        if (!Directory.Exists(DataRoot)) return;

        foreach (var entry in Directory.EnumerateFileSystemEntries(DataRoot).ToArray())
        {
            var name = Path.GetFileName(entry);
            if (name.Equals("pki", StringComparison.OrdinalIgnoreCase) ||
                name.Equals("trust", StringComparison.OrdinalIgnoreCase))
                continue;

            if (name.Equals("data", StringComparison.OrdinalIgnoreCase) && Directory.Exists(entry))
            {
                foreach (var child in Directory.EnumerateFileSystemEntries(entry).ToArray())
                {
                    if (Path.GetFileName(child).Equals("pki-lifecycle.json", StringComparison.OrdinalIgnoreCase))
                        continue;
                    if (Directory.Exists(child)) DeleteDirectoryWithRetry(child);
                    else File.Delete(child);
                }
                continue;
            }

            if (Directory.Exists(entry)) DeleteDirectoryWithRetry(entry);
            else File.Delete(entry);
        }
    }

    private static void DeleteDirectoryWithRetry(string directory)
    {
        const int attempts = 20;
        for (var attempt = 1; ; attempt++)
        {
            try
            {
                if (Directory.Exists(directory))
                    Directory.Delete(directory, recursive: true);
                return;
            }
            catch (IOException) when (attempt < attempts)
            {
                Thread.Sleep(500);
            }
            catch (UnauthorizedAccessException) when (attempt < attempts)
            {
                Thread.Sleep(500);
            }
        }
    }

    private static string? ReadRetainedServiceAccount()
    {
        var path = Path.Combine(DataRoot, "trust", "service-identity.txt");
        if (!File.Exists(path)) return null;
        var account = File.ReadAllText(path).Trim();
        return string.IsNullOrWhiteSpace(account) ? null : account;
    }

    private static void PersistServiceIdentity(string account)
    {
        var directory = Path.Combine(DataRoot, "trust");
        Directory.CreateDirectory(directory);

        // Repair the trust directory ACL before opening any existing file.
        // Older installers could leave descendants with protected or empty DACLs;
        // writing first fails even when this process is elevated.
        ProtectTrustDirectory(directory);

        var path = Path.Combine(directory, "service-identity.txt");
        File.WriteAllText(path, account, new System.Text.UTF8Encoding(false));
    }

    private static void PreserveConfigurationForUninstall()
    {
        var installRoot = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, ".."));
        var configPath = Path.Combine(installRoot, "appsettings.json");
        if (!File.Exists(configPath)) return;

        var retainedPath = Path.Combine(DataRoot, "configuration", "appsettings.json");
        Directory.CreateDirectory(Path.GetDirectoryName(retainedPath)!);
        File.Copy(configPath, retainedPath, overwrite: true);
        WriteLog("Server appsettings.json preserved in ProgramData for future reinstall.");
    }

    private static void ExportSettings(string installRoot, string outputPath)
    {
        var installedConfig = Path.Combine(Path.GetFullPath(installRoot), "appsettings.json");
        var retainedConfig = Path.Combine(DataRoot, "configuration", "appsettings.json");

        // A fresh Server Setup already has the packaged appsettings.json in {app}.
        // Its localhost value is only a development default, not an existing user
        // choice. Import installed settings only when the Windows service exists.
        // After a normal uninstall the service is gone, but the retained ProgramData
        // configuration is still authoritative and must be reused on reinstall.
        string? configPath = null;
        if ((GetServiceAccount() is not null || GetServiceAccount(LegacyServiceName) is not null) && File.Exists(installedConfig))
            configPath = installedConfig;
        else if (File.Exists(retainedConfig))
            configPath = retainedConfig;

        if (configPath is null)
            return;

        var config = JsonNode.Parse(File.ReadAllText(configPath))?.AsObject()
            ?? throw new InvalidDataException("Не удалось прочитать текущую конфигурацию сервера.");
        var signing = config["SigningService"]?.AsObject();
        var https = signing?["Https"]?.AsObject();
        var pki = signing?["Pki"]?.AsObject();
        var bind = https?["BindAddress"]?.ToString() ?? "0.0.0.0";
        var port = https?["Port"]?.ToString() ?? "8443";
        var advertised = pki?["AdvertisedServerName"]?.ToString();
        if (string.IsNullOrWhiteSpace(advertised))
        {
            // Older installers stored the advertised endpoint only in ServerDnsNames.
            // Do not assume index 0 is the endpoint: the list may begin with localhost
            // or an IP address because it also contains automatically discovered SANs.
            var legacyNames = pki?["ServerDnsNames"] is JsonArray names
                ? names.Select(value => value?.ToString()?.Trim().TrimEnd('.'))
                    .Where(value => !string.IsNullOrWhiteSpace(value))
                    .Cast<string>()
                    .ToArray()
                : [];

            static bool IsLoopbackName(string value) =>
                value.Equals("localhost", StringComparison.OrdinalIgnoreCase) ||
                (IPAddress.TryParse(value, out var address) && IPAddress.IsLoopback(address));

            advertised = legacyNames.FirstOrDefault(value =>
                    !IsLoopbackName(value) &&
                    !IPAddress.TryParse(value, out _) &&
                    value.Contains('.', StringComparison.Ordinal))
                ?? legacyNames.FirstOrDefault(value =>
                    !IsLoopbackName(value) && !IPAddress.TryParse(value, out _))
                ?? legacyNames.FirstOrDefault(value =>
                    !IsLoopbackName(value) && IPAddress.TryParse(value, out _))
                ?? Environment.MachineName;
        }

        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(outputPath))!);
        File.WriteAllLines(outputPath, new[]
        {
            "[Network]",
            $"BindAddress={bind}",
            $"AdvertisedName={advertised}",
            $"Port={port}"
        }, new System.Text.UTF8Encoding(false));
    }

    private static void ConfigureServiceJson(string path, string defaultsPath, IPAddress bind, string advertised, int port)
    {
        var defaults = JsonNode.Parse(File.ReadAllText(defaultsPath))?.AsObject()
            ?? throw new InvalidDataException("Не удалось прочитать appsettings.defaults.json.");

        if (!File.Exists(path))
        {
            var retainedConfig = Path.Combine(DataRoot, "configuration", "appsettings.json");
            if (File.Exists(retainedConfig))
            {
                Directory.CreateDirectory(Path.GetDirectoryName(path)!);
                File.Copy(retainedConfig, path, overwrite: true);
                WriteLog("Restored server configuration from ProgramData.");
            }
        }

        JsonObject config;
        if (File.Exists(path))
        {
            config = JsonNode.Parse(File.ReadAllText(path))?.AsObject()
                ?? throw new InvalidDataException("Существующий appsettings.json повреждён или имеет неверный формат. Файл сохранён без изменений.");
            var backup = Path.Combine(DataRoot, "backups",
                $"appsettings-{DateTime.Now:yyyyMMdd-HHmmssfff}.json");
            Directory.CreateDirectory(Path.GetDirectoryName(backup)!);
            File.Copy(path, backup, overwrite: false);
        }
        else
        {
            config = new JsonObject();
        }

        MergeDefaults(config, defaults);
        var signing = config["SigningService"]?.AsObject()
            ?? throw new InvalidDataException("В конфигурации отсутствует SigningService.");
        var https = signing["Https"]?.AsObject()
            ?? throw new InvalidDataException("В конфигурации отсутствует SigningService:Https.");
        https["BindAddress"] = bind.ToString();
        https["Port"] = port;
        var pki = signing["Pki"]?.AsObject()
            ?? throw new InvalidDataException("В конфигурации отсутствует SigningService:Pki.");
        // Persist the primary client-facing address separately from SAN entries:
        // ServerDnsNames also contains localhost and other automatically discovered names.
        pki["AdvertisedServerName"] = advertised;
        var serverNames = pki["ServerDnsNames"] as JsonArray ?? new JsonArray();
        foreach (var name in CollectServerDnsNames(advertised))
        {
            if (!serverNames.Any(existing => string.Equals(
                existing?.ToString(), name, StringComparison.OrdinalIgnoreCase)))
                serverNames.Add(JsonValue.Create(name));
        }
        pki["ServerDnsNames"] = serverNames;
        var logging = signing["Logging"]?.AsObject();
        if (logging is not null) logging["RootPath"] = Path.Combine(DataRoot, "logs");
        var registry = signing["Registry"]?.AsObject();
        if (registry is not null)
        {
            registry["DatabasePath"] = Path.Combine(DataRoot, "data", "client-registry.db");
            registry["BackupDirectoryPath"] = Path.Combine(DataRoot, "backups");
        }
        var lifecycle = pki["Lifecycle"]?.AsObject();
        if (lifecycle is not null) lifecycle["StatePath"] = Path.Combine(DataRoot, "data", "pki-lifecycle.json");
        File.WriteAllText(path, config.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
    }

    private static IReadOnlyList<string> CollectServerDnsNames(string advertised)
    {
        var names = new SortedSet<string>(StringComparer.OrdinalIgnoreCase)
        {
            "localhost",
            "127.0.0.1",
            "::1"
        };

        static bool IsUsableAddress(IPAddress address)
        {
            if (IPAddress.Any.Equals(address) || IPAddress.IPv6Any.Equals(address) ||
                IPAddress.IsLoopback(address) || address.IsIPv6Multicast ||
                address.IsIPv6LinkLocal || address.IsIPv6SiteLocal)
                return false;

            if (address.AddressFamily == AddressFamily.InterNetwork)
            {
                var bytes = address.GetAddressBytes();
                if (bytes[0] == 169 && bytes[1] == 254)
                    return false;
                if (bytes[0] >= 224)
                    return false;
            }

            return address.AddressFamily is AddressFamily.InterNetwork or AddressFamily.InterNetworkV6;
        }

        void AddHost(string? value)
        {
            var host = value?.Trim().TrimEnd('.');
            if (string.IsNullOrWhiteSpace(host))
                return;

            if (IPAddress.TryParse(host, out var address))
            {
                if (IPAddress.IsLoopback(address) ||
                    (address.AddressFamily == AddressFamily.InterNetwork && address.Equals(IPAddress.Any)) ||
                    (address.AddressFamily == AddressFamily.InterNetworkV6 && address.Equals(IPAddress.IPv6Any)))
                    return;
                if (IsUsableAddress(address))
                    names.Add(address.ToString());
                return;
            }

            names.Add(host);
        }

        AddHost(advertised);
        AddHost(Environment.MachineName);

        try
        {
            var hostEntry = Dns.GetHostEntry(Dns.GetHostName());
            AddHost(hostEntry.HostName);
            foreach (var alias in hostEntry.Aliases)
                AddHost(alias);
            foreach (var address in hostEntry.AddressList)
                if (IsUsableAddress(address))
                    names.Add(address.ToString());
        }
        catch (SocketException ex)
        {
            WriteLog($"Could not resolve local DNS names while preparing TLS SAN: {ex.Message}");
        }

        try
        {
            foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (adapter.OperationalStatus != OperationalStatus.Up ||
                    adapter.NetworkInterfaceType == NetworkInterfaceType.Loopback)
                    continue;

                foreach (var unicast in adapter.GetIPProperties().UnicastAddresses)
                {
                    var address = unicast.Address;
                    if (IsUsableAddress(address))
                        names.Add(address.ToString());
                }
            }
        }
        catch (NetworkInformationException ex)
        {
            WriteLog($"Could not enumerate all network interface addresses for TLS SAN: {ex.Message}");
        }

        return names.ToArray();
    }

    private static void MergeDefaults(JsonObject target, JsonObject defaults)
    {
        foreach (var item in defaults)
        {
            if (!target.ContainsKey(item.Key) || target[item.Key] is null)
            {
                target[item.Key] = item.Value?.DeepClone();
                continue;
            }

            if (target[item.Key] is JsonObject targetObject && item.Value is JsonObject defaultObject)
                MergeDefaults(targetObject, defaultObject);
        }
    }

    private static SecurityIdentifier ResolveSid(string account)
    {
        var normalized = account.StartsWith(@".\", StringComparison.Ordinal)
            ? Environment.MachineName + account[1..] : account;
        try { return (SecurityIdentifier)new NTAccount(normalized).Translate(typeof(SecurityIdentifier)); }
        catch (IdentityNotMappedException ex)
        {
            throw new InvalidOperationException(
                $"Windows не нашла учётную запись «{account}». Проверьте её в оснастке «Локальные пользователи и группы».", ex);
        }
    }

    private static void ApplyAcl(string directory, SecurityIdentifier sid, string permissions)
    {
        var result = RunProcess("icacls.exe", $"\"{directory}\" /grant *{sid.Value}:{permissions} /T /C");
        if (result.ExitCode != 0)
            throw new InvalidOperationException($"Не удалось назначить разрешения для «{directory}». Код icacls: {result.ExitCode}.");
    }

    private static void CreateOrUpdateService(string exe, string requestedAccount, System.Security.SecureString? password)
    {
        var manager = Native.OpenSCManager(null, null, 0x0002);
        if (manager == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб Windows.");
        IntPtr service = IntPtr.Zero;
        try
        {
            service = Native.OpenService(manager, ServiceName, 0xF01FF);
            if (service != IntPtr.Zero)
            {
                var existingServiceAccount = GetServiceAccount();
                if (string.IsNullOrWhiteSpace(existingServiceAccount))
                    throw new InvalidOperationException("Не удалось определить текущую учётную запись службы. Обновление остановлено, чтобы не изменить identity неожиданно.");
                StopServiceByName(ServiceName);
                if (!Native.ChangeServiceConfig(service, 0xFFFFFFFF, 0x2, 0xFFFFFFFF,
                    $"\"{exe}\"", null, IntPtr.Zero, null, existingServiceAccount, IntPtr.Zero, ServiceDisplayName))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось обновить конфигурацию существующей службы.");
            }
            else
            {
                IntPtr passwordPointer = IntPtr.Zero;
                try
                {
                    if (password is not null)
                        passwordPointer = Marshal.SecureStringToGlobalAllocUnicode(password);
                    service = Native.CreateService(manager, ServiceName, ServiceDisplayName, 0xF01FF,
                        0x10, 0x2, 0x1, $"\"{exe}\"", null, IntPtr.Zero, null,
                        requestedAccount, passwordPointer);
                    if (service == IntPtr.Zero)
                    {
                        var error = Marshal.GetLastWin32Error();
                        var detail = error switch
                        {
                            1078 => "Имя службы или отображаемое имя уже занято другой зарегистрированной службой. Проверьте старую службу MedialogSigningService и её DisplayName.",
                            1057 => "Неверный пароль учётной записи службы.",
                            1069 => "Windows не смогла выполнить вход службы. Проверьте пароль и право «Вход в систему в качестве службы».",
                            _ => new Win32Exception(error).Message
                        };
                        throw new Win32Exception(error,
                            $"Не удалось зарегистрировать Windows-службу «{ServiceName}» под учётной записью «{requestedAccount}». {detail}");
                    }
                }
                finally
                {
                    if (passwordPointer != IntPtr.Zero)
                        Marshal.ZeroFreeGlobalAllocUnicode(passwordPointer);
                    password?.Dispose();
                }
            }
        }
        finally
        {
            if (service != IntPtr.Zero) Native.CloseServiceHandle(service);
            Native.CloseServiceHandle(manager);
        }
    }

    private static void ValidateServiceCredentials(string account, System.Security.SecureString password)
    {
        var userName = account;
        string? domain = null;
        var separator = account.IndexOf('\\');
        if (separator >= 0)
        {
            domain = account[..separator];
            userName = account[(separator + 1)..];
            if (domain == ".") domain = Environment.MachineName;
        }

        var passwordPointer = Marshal.SecureStringToGlobalAllocUnicode(password);
        try
        {
            if (!Native.LogonUser(userName, domain, passwordPointer, 5, 0, out var token))
                throw new Win32Exception(Marshal.GetLastWin32Error(),
                    "Windows не смогла проверить имя/пароль выбранной учётной записи для входа службы. Проверьте пароль и политику входа.");
            Native.CloseHandle(token);
        }
        finally
        {
            Marshal.ZeroFreeGlobalAllocUnicode(passwordPointer);
        }
    }

    private static void GrantServiceLogonRight(SecurityIdentifier accountSid)
    {
        const uint policyCreateAccount = 0x0010;
        var attributes = new Native.LsaObjectAttributes
        {
            Length = (uint)Marshal.SizeOf<Native.LsaObjectAttributes>()
        };
        var status = Native.LsaOpenPolicy(IntPtr.Zero, ref attributes, policyCreateAccount, out var policy);
        if (status != 0)
            throw new Win32Exception((int)Native.LsaNtStatusToWinError(status),
                "Не удалось открыть локальную политику безопасности для назначения права входа службы.");

        var sidBytes = new byte[accountSid.BinaryLength];
        accountSid.GetBinaryForm(sidBytes, 0);
        var sidPointer = Marshal.AllocHGlobal(sidBytes.Length);
        var rightBuffer = Marshal.StringToHGlobalUni("SeServiceLogonRight");
        try
        {
            Marshal.Copy(sidBytes, 0, sidPointer, sidBytes.Length);
            var right = new Native.LsaUnicodeString
            {
                Length = (ushort)("SeServiceLogonRight".Length * sizeof(char)),
                MaximumLength = (ushort)(("SeServiceLogonRight".Length + 1) * sizeof(char)),
                Buffer = rightBuffer
            };
            status = Native.LsaAddAccountRights(policy, sidPointer, ref right, 1);
            if (status != 0)
                throw new Win32Exception((int)Native.LsaNtStatusToWinError(status),
                    "Не удалось назначить учётной записи право «Вход в систему в качестве службы».");
        }
        finally
        {
            Marshal.FreeHGlobal(rightBuffer);
            Marshal.FreeHGlobal(sidPointer);
            Native.LsaClose(policy);
        }
    }

    private static System.Security.SecureString PromptForServicePassword(string account)
    {
        using var form = new Form
        {
            Text = "Учётные данные службы Medialog Sign",
            Width = 480,
            Height = 190,
            StartPosition = FormStartPosition.CenterScreen,
            FormBorderStyle = FormBorderStyle.FixedDialog,
            MaximizeBox = false,
            MinimizeBox = false
        };
        var label = new Label
        {
            Left = 16, Top = 16, Width = 430, Height = 38,
            Text = $"Введите пароль учётной записи {account}. Пароль не сохраняется в файлах и журналах."
        };
        var passwordBox = new TextBox
        {
            Left = 16, Top = 60, Width = 430,
            UseSystemPasswordChar = true
        };
        var ok = new Button { Text = "Продолжить", Left = 270, Top = 100, Width = 85, DialogResult = DialogResult.OK };
        var cancel = new Button { Text = "Отмена", Left = 361, Top = 100, Width = 85, DialogResult = DialogResult.Cancel };
        form.Controls.AddRange(new Control[] { label, passwordBox, ok, cancel });
        form.AcceptButton = ok;
        form.CancelButton = cancel;
        if (form.ShowDialog() != DialogResult.OK)
            throw new OperationCanceledException("Установка отменена пользователем.");
        if (string.IsNullOrEmpty(passwordBox.Text))
            throw new InvalidOperationException("Пароль пользовательской учётной записи не может быть пустым.");
        var secure = new System.Security.SecureString();
        foreach (var character in passwordBox.Text) secure.AppendChar(character);
        secure.MakeReadOnly();
        passwordBox.Clear();
        return secure;
    }

    private static void StartInstalledService()
    {
        var manager = Native.OpenSCManager(null, null, 0x0001);
        if (manager == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб Windows для запуска.");
        IntPtr service = IntPtr.Zero;
        try
        {
            service = Native.OpenService(manager, ServiceName, 0x0010);
            if (service == IntPtr.Zero)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть зарегистрированную службу для запуска.");
            if (!Native.StartService(service, 0, IntPtr.Zero))
            {
                var error = Marshal.GetLastWin32Error();
                if (error != 1056)
                    throw new Win32Exception(error, $"Не удалось запустить службу {ServiceName} под {GetServiceAccount() ?? ServiceAccount}.");
            }
        }
        finally
        {
            if (service != IntPtr.Zero) Native.CloseServiceHandle(service);
            Native.CloseServiceHandle(manager);
        }
    }

    private static void ConfigureFirewall(int port)
    {
        RunProcess("netsh.exe", $"advfirewall firewall delete rule name=\"{FirewallRuleName}\"");
        var result = RunProcess("netsh.exe",
            $"advfirewall firewall add rule name=\"{FirewallRuleName}\" dir=in action=allow protocol=TCP localport={port} remoteip=localsubnet profile=any");
        if (result.ExitCode != 0) throw new InvalidOperationException($"Не удалось создать правило брандмауэра. Код netsh: {result.ExitCode}.");
    }

    private static void WaitForHealth(IPAddress bind, int port)
    {
        var host = bind.Equals(IPAddress.Any) ? "127.0.0.1" :
            bind.Equals(IPAddress.IPv6Any) ? "::1" : bind.ToString();
        var authority = bind.AddressFamily == AddressFamily.InterNetworkV6 ? $"[{host}]" : host;
        var rootCertificatePath = Path.Combine(DataRoot, "pki", "root-ca.cer");
        if (!File.Exists(rootCertificatePath))
            throw new InvalidOperationException(
                $"Публичный сертификат Medialog Root CA не создан: {rootCertificatePath}");

        using var rootCertificate = X509CertificateLoader.LoadCertificateFromFile(rootCertificatePath);
        var issuingCertificatePath = Path.Combine(DataRoot, "pki", "issuing-ca.cer");
        if (!File.Exists(issuingCertificatePath))
            throw new InvalidOperationException(
                $"Публичный сертификат Medialog Issuing CA не создан: {issuingCertificatePath}");
        using var issuingCertificate = X509CertificateLoader.LoadCertificateFromFile(issuingCertificatePath);
        using var handler = new HttpClientHandler
        {
            ServerCertificateCustomValidationCallback = (request, certificate, platformChain, sslErrors) =>
            {
                if (certificate is null ||
                    (sslErrors & (SslPolicyErrors.RemoteCertificateNameMismatch |
                                  SslPolicyErrors.RemoteCertificateNotAvailable)) != 0)
                    return false;

                using var leaf = new X509Certificate2(certificate);
                using var customChain = new X509Chain();
                customChain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
                customChain.ChainPolicy.CustomTrustStore.Add(rootCertificate);
                customChain.ChainPolicy.ExtraStore.Add(issuingCertificate);
                customChain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
                customChain.ChainPolicy.VerificationFlags = X509VerificationFlags.NoFlag;
                customChain.ChainPolicy.DisableCertificateDownloads = true;
                customChain.ChainPolicy.ApplicationPolicy.Add(new Oid("1.3.6.1.5.5.7.3.1"));

                if (platformChain is not null)
                {
                    for (var index = 1; index < platformChain.ChainElements.Count; index++)
                        customChain.ChainPolicy.ExtraStore.Add(platformChain.ChainElements[index].Certificate);
                }

                return customChain.Build(leaf);
            }
        };
        using var client = new HttpClient(handler) { Timeout = TimeSpan.FromSeconds(3) };
        var endpoint = $"https://{authority}:{port}/api/v1/health";
        Exception? last = null;
        for (var i = 0; i < 40; i++)
        {
            try
            {
                var response = client.GetAsync(endpoint).GetAwaiter().GetResult();
                if (response.IsSuccessStatusCode)
                {
                    var body = response.Content.ReadAsStringAsync().GetAwaiter().GetResult();
                    if (body.Contains("\"status\":\"ok\"", StringComparison.OrdinalIgnoreCase)) return;
                }
            }
            catch (Exception ex) { last = ex; }
            Thread.Sleep(1500);
        }
        throw new InvalidOperationException(
            $"Служба зарегистрирована и запущена, но HTTPS health check не прошёл за 60 секунд. Endpoint: {endpoint}. Последняя ошибка: {last?.Message ?? "неизвестно"}. Данные ProgramData сохранены.");
    }

    private static void InstallMachineTrust()
    {
        EnsureAdministrator();

        var trustDirectory = Path.Combine(DataRoot, "trust");
        var protectedRootPath = Path.Combine(trustDirectory, "root-ca.cer");
        var protectedIssuingPath = Path.Combine(trustDirectory, "issuing-ca.cer");

        if (!File.Exists(protectedRootPath) && !File.Exists(protectedIssuingPath))
        {
            var sourceDirectory = Path.Combine(DataRoot, "pki");
            var sourceRootPath = Path.Combine(sourceDirectory, "root-ca.cer");
            var sourceIssuingPath = Path.Combine(sourceDirectory, "issuing-ca.cer");
            if (!File.Exists(sourceRootPath) || !File.Exists(sourceIssuingPath))
                throw new FileNotFoundException(
                    "Не найдены публичные сертификаты Root CA и Issuing CA. Установка системного доверия остановлена.");

            using var sourceRoot = X509CertificateLoader.LoadCertificateFromFile(sourceRootPath);
            using var sourceIssuing = X509CertificateLoader.LoadCertificateFromFile(sourceIssuingPath);
            ValidateMedialogCaCertificates(sourceRoot, sourceIssuing);

            Directory.CreateDirectory(trustDirectory);
            File.WriteAllBytes(protectedRootPath, sourceRoot.Export(X509ContentType.Cert));
            File.WriteAllBytes(protectedIssuingPath, sourceIssuing.Export(X509ContentType.Cert));
        }
        else if (!File.Exists(protectedRootPath) || !File.Exists(protectedIssuingPath))
        {
            throw new InvalidDataException(
                "Защищённое хранилище доверия содержит неполный набор CA-сертификатов. Автоматическая замена запрещена.");
        }

        // Read and validate all certificate files before tightening their ACLs.
        // This also avoids making the installer depend on inherited file ACL behavior.
        using var root = X509CertificateLoader.LoadCertificateFromFile(protectedRootPath);
        using var issuing = X509CertificateLoader.LoadCertificateFromFile(protectedIssuingPath);
        ValidateMedialogCaCertificates(root, issuing);

        var currentPkiDirectory = Path.Combine(DataRoot, "pki");
        using var currentRoot = X509CertificateLoader.LoadCertificateFromFile(Path.Combine(currentPkiDirectory, "root-ca.cer"));
        using var currentIssuing = X509CertificateLoader.LoadCertificateFromFile(Path.Combine(currentPkiDirectory, "issuing-ca.cer"));
        ValidateMedialogCaCertificates(currentRoot, currentIssuing);
        if (!string.Equals(root.Thumbprint, currentRoot.Thumbprint, StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(issuing.Thumbprint, currentIssuing.Thumbprint, StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                "Защищённые CA-сертификаты отличаются от текущей PKI службы. Автоматическое изменение системного доверия запрещено; требуется отдельная процедура ротации CA.");

        // Apply the restrictive ACL only after the protected certificates are loaded
        // and matched against the active PKI. The general ProgramData ACL is refreshed
        // earlier and would otherwise re-grant Modify to the service SID.
        ProtectTrustDirectory(trustDirectory);

        // Install the intermediate first: if adding the trust anchor fails, an
        // intermediate certificate alone does not create a new trust anchor.
        AddPublicCertificateToMachineStore(
            StoreName.CertificateAuthority, issuing, ManagedIssuingFriendlyName);
        AddPublicCertificateToMachineStore(
            StoreName.Root, root, ManagedRootFriendlyName);

        WriteLog(
            $"Machine certificate trust installed. Root={root.Thumbprint}; Issuing={issuing.Thumbprint}; stores=LocalMachine\\Root,LocalMachine\\CA.");
    }

    private static void ValidateMedialogCaCertificates(
        X509Certificate2 root, X509Certificate2 issuing)
    {
        if (!string.Equals(root.Subject, "CN=Medialog Root CA", StringComparison.OrdinalIgnoreCase) ||
            !root.SubjectName.RawData.SequenceEqual(root.IssuerName.RawData))
            throw new InvalidDataException(
                "Root CA имеет неожиданный Subject или не является самоподписанным Medialog Root CA.");

        if (!string.Equals(issuing.Subject, "CN=Medialog Issuing CA", StringComparison.OrdinalIgnoreCase) ||
            !issuing.IssuerName.RawData.SequenceEqual(root.SubjectName.RawData))
            throw new InvalidDataException(
                "Issuing CA имеет неожиданный Subject или выпущен не Medialog Root CA.");

        foreach (var certificate in new[] { root, issuing })
        {
            var constraints = certificate.Extensions
                .OfType<X509BasicConstraintsExtension>()
                .FirstOrDefault();
            var usage = certificate.Extensions
                .OfType<X509KeyUsageExtension>()
                .FirstOrDefault();
            if (constraints is null || !constraints.CertificateAuthority ||
                usage is null || (usage.KeyUsages & X509KeyUsageFlags.KeyCertSign) == 0)
                throw new InvalidDataException(
                    $"Сертификат '{certificate.Subject}' не имеет корректных CA Basic Constraints/Key Usage.");
        }

        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(root);
        chain.ChainPolicy.ExtraStore.Add(root);
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
        chain.ChainPolicy.VerificationFlags = X509VerificationFlags.NoFlag;
        chain.ChainPolicy.DisableCertificateDownloads = true;
        if (!chain.Build(issuing))
        {
            var status = string.Join("; ", chain.ChainStatus.Select(item =>
                $"{item.Status}: {item.StatusInformation.Trim()}"));
            throw new InvalidDataException(
                $"Цепочка Medialog Issuing CA не проходит криптографическую проверку: {status}");
        }
    }

    private static void ProtectTrustDirectory(string directory)
    {
        var serviceSid = ResolveSid(ServiceAccount);

        // Protect the trust directory itself. SYSTEM and Administrators receive
        // Full Control; the service SID is denied Full Control. These ACEs are
        // inherited by all descendants, so files keep the same ACL model as
        // their parent instead of receiving individually protected DACLs.
        var protectRoot = RunProcess(
            "icacls.exe",
            $"\"{directory}\" /inheritance:r /grant:r *S-1-5-18:(OI)(CI)F *S-1-5-32-544:(OI)(CI)F /deny *{serviceSid.Value}:(OI)(CI)F /C");
        if (protectRoot.ExitCode != 0)
            throw new InvalidOperationException(
                $"Не удалось защитить каталог PKI «{directory}». Код icacls: {protectRoot.ExitCode}. {protectRoot.Output}");

        // Remove stale explicit ACLs from existing descendants. /reset restores
        // inherited permissions from the parent. Process directories before
        // their children so every level inherits from the already repaired parent.
        var descendants = Directory.GetFileSystemEntries(
                directory, "*", SearchOption.AllDirectories)
            .OrderBy(path => path.Count(ch => ch == Path.DirectorySeparatorChar) +
                             path.Count(ch => ch == Path.AltDirectorySeparatorChar))
            .ToArray();

        foreach (var path in descendants)
        {
            var reset = RunProcess("icacls.exe", $"\"{path}\" /reset /C");
            if (reset.ExitCode != 0)
                throw new InvalidOperationException(
                    $"Не удалось восстановить наследование ACL для «{path}». Код icacls: {reset.ExitCode}. {reset.Output}");
        }
    }

    private static void AddPublicCertificateToMachineStore(
        StoreName storeName, X509Certificate2 certificate, string managedFriendlyName)
    {
        using var store = new X509Store(storeName, StoreLocation.LocalMachine);
        store.Open(OpenFlags.ReadWrite);

        var existing = store.Certificates
            .OfType<X509Certificate2>()
            .FirstOrDefault(item => string.Equals(
                item.Thumbprint, certificate.Thumbprint, StringComparison.OrdinalIgnoreCase));
        if (existing is not null)
        {
            // Do not claim ownership of a certificate that was already trusted manually.
            // It is already present in the correct machine store.
            return;
        }

        certificate.FriendlyName = managedFriendlyName;
        store.Add(certificate);
    }

    private static string GetMachineTrustDiagnostics()
    {
        // Diagnostics may run without elevation, so read the service-readable public
        // certificates rather than the ACL-protected copies used for installer ownership.
        var pkiDirectory = Path.Combine(DataRoot, "pki");
        var rootPath = Path.Combine(pkiDirectory, "root-ca.cer");
        var issuingPath = Path.Combine(pkiDirectory, "issuing-ca.cer");
        var lines = new List<string>();

        lines.Add(GetMachineStoreEntry(
            StoreName.Root, StoreLocation.LocalMachine, rootPath,
            "LocalMachine\\Root / Medialog Root CA"));
        lines.Add(GetMachineStoreEntry(
            StoreName.CertificateAuthority, StoreLocation.LocalMachine, issuingPath,
            "LocalMachine\\CA / Medialog Issuing CA"));
        return string.Join(Environment.NewLine, lines);
    }

    private static string GetMachineStoreEntry(
        StoreName storeName, StoreLocation location, string certificatePath, string label)
    {
        if (!File.Exists(certificatePath))
            return $"{label}: защищённая копия сертификата отсутствует.";

        try
        {
            using var expected = X509CertificateLoader.LoadCertificateFromFile(certificatePath);
            using var store = new X509Store(storeName, location);
            store.Open(OpenFlags.ReadOnly);
            var installed = store.Certificates
                .OfType<X509Certificate2>()
                .Any(item => string.Equals(
                    item.Thumbprint, expected.Thumbprint, StringComparison.OrdinalIgnoreCase));
            return $"{label}: {(installed ? "установлен" : "НЕ УСТАНОВЛЕН")}; SHA-1 thumbprint={expected.Thumbprint}.";
        }
        catch (Exception exception)
        {
            return $"{label}: ошибка проверки ({exception.GetType().Name}: {exception.Message}).";
        }
    }

    private static void RemoveMachineTrust(bool preserveProtectedCopy)
    {
        EnsureAdministrator();
        var trustDirectory = Path.Combine(DataRoot, "trust");
        RemoveManagedCertificateFromMachineStore(
            StoreName.Root, Path.Combine(trustDirectory, "root-ca.cer"),
            ManagedRootFriendlyName);
        RemoveManagedCertificateFromMachineStore(
            StoreName.CertificateAuthority, Path.Combine(trustDirectory, "issuing-ca.cer"),
            ManagedIssuingFriendlyName);

        // A normal uninstall keeps the protected public copies with the retained
        // ProgramData state, so a later reinstall never trusts service-writable files.
        if (!preserveProtectedCopy && Directory.Exists(trustDirectory))
            Directory.Delete(trustDirectory, recursive: true);
    }

    private static void RemoveManagedCertificateFromMachineStore(
        StoreName storeName, string certificatePath, string managedFriendlyName)
    {
        if (!File.Exists(certificatePath)) return;

        using var expected = X509CertificateLoader.LoadCertificateFromFile(certificatePath);
        using var store = new X509Store(storeName, StoreLocation.LocalMachine);
        store.Open(OpenFlags.ReadWrite);
        var matches = store.Certificates
            .OfType<X509Certificate2>()
            .Where(item =>
                string.Equals(item.Thumbprint, expected.Thumbprint, StringComparison.OrdinalIgnoreCase) &&
                string.Equals(item.FriendlyName, managedFriendlyName, StringComparison.Ordinal))
            .ToArray();

        foreach (var certificate in matches)
            store.Remove(certificate);
    }

    private static void StopService()
    {
        StopServiceByName(ServiceName);
        StopServiceByName(LegacyServiceName);
    }

    private static void StopServiceByName(string serviceName)
    {
        // Capture the process before issuing STOP. Once SCM reports STOPPED,
        // queryex may already return PID 0 even while the old process is exiting.
        var processId = GetServiceProcessId(serviceName);
        var result = RunProcess("sc.exe", $"stop {serviceName}");
        if (result.ExitCode != 0 && !result.Output.Contains("1062", StringComparison.OrdinalIgnoreCase))
        {
            var query = RunProcess("sc.exe", $"query {serviceName}");
            if (query.ExitCode == 0 && query.Output.Contains("STOPPED", StringComparison.OrdinalIgnoreCase))
            {
                WaitForServiceProcessExit(serviceName, processId);
                return;
            }
            if (query.ExitCode != 0) return;
            throw new InvalidOperationException($"Не удалось остановить службу {serviceName} перед обслуживанием.");
        }
        for (var i = 0; i < 40; i++)
        {
            var query = RunProcess("sc.exe", $"query {serviceName}");
            if (query.ExitCode != 0) return;
            if (query.Output.Contains("STOPPED", StringComparison.OrdinalIgnoreCase))
            {
                WaitForServiceProcessExit(serviceName, processId);
                return;
            }
            Thread.Sleep(500);
        }
        throw new InvalidOperationException($"Служба {serviceName} не остановилась за 20 секунд.");

    }

    private static int GetServiceProcessId(string serviceName)
    {
        var query = RunProcess("sc.exe", $"queryex {serviceName}");
        if (query.ExitCode != 0) return 0;

        var match = System.Text.RegularExpressions.Regex.Match(
            query.Output, @"(?im)^\s*PID\s*:\s*(\d+)\s*$");
        return match.Success && int.TryParse(match.Groups[1].Value, out var processId)
            ? processId
            : 0;
    }

    private static void WaitForServiceProcessExit(string serviceName, int processId)
    {
        // SCM can report STOPPED just before the service process has completed
        // teardown and released its file handles. Wait for the PID captured
        // before STOP instead of racing recursive deletion against shutdown.
        if (processId <= 0) return;

        try
        {
            using var process = Process.GetProcessById(processId);
            if (!process.WaitForExit(15000) && !process.HasExited)
                throw new InvalidOperationException(
                    $"Процесс службы {serviceName} (PID {processId}) не завершился после остановки.");
        }
        catch (ArgumentException)
        {
            // The process has already exited.
        }
    }

    private static void RemoveService()
    {
        RemoveServiceByName(ServiceName);
        RemoveServiceByName(LegacyServiceName);
    }

    private static void DisableLegacyService()
    {
        var query = RunProcess("sc.exe", $"query {LegacyServiceName}");
        if (query.ExitCode != 0) return;

        var disable = RunProcess("sc.exe", $"config {LegacyServiceName} start= disabled");
        if (disable.ExitCode != 0)
            throw new InvalidOperationException($"Новая служба запущена, но не удалось отключить автозапуск прежней службы {LegacyServiceName}. Код sc.exe: {disable.ExitCode}. {disable.Output}");

        WriteLog($"Legacy service {LegacyServiceName} was left registered but disabled for rollback. Remove it only after CryptoPro private-key access and signing have been verified under {GetServiceAccount() ?? ServiceAccount}.");
    }

    private static void RemoveServiceByName(string serviceName)
    {
        var query = RunProcess("sc.exe", $"query {serviceName}");
        if (query.ExitCode != 0)
        {
            if (IsServiceNotFound(query.Output)) return;
            throw new InvalidOperationException(
                $"Не удалось проверить регистрацию Windows-службы {serviceName}: {query.Output.Trim()}");
        }

        StopServiceByName(serviceName);

        // DeleteService is asynchronous from the installer's point of view:
        // SCM keeps the service name reserved until every open service handle is
        // closed. Creating the same service immediately can therefore fail with
        // ERROR_SERVICE_MARKED_FOR_DELETE (1072), especially during full reinstall.
        var delete = RunProcess("sc.exe", $"delete {serviceName}");
        if (delete.ExitCode != 0 &&
            !delete.Output.Contains("1072", StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                $"Не удалось удалить регистрацию Windows-службы {serviceName}: {delete.Output.Trim()}");

        for (var attempt = 0; attempt < 120; attempt++)
        {
            query = RunProcess("sc.exe", $"query {serviceName}");
            if (query.ExitCode != 0 && IsServiceNotFound(query.Output))
                return;
            if (query.ExitCode != 0 &&
                !query.Output.Contains("1072", StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException(
                    $"Не удалось подтвердить удаление Windows-службы {serviceName}: {query.Output.Trim()}");
            Thread.Sleep(250);
        }

        throw new TimeoutException(
            $"Windows не освободила имя службы {serviceName} за 30 секунд. " +
            "Возможно, другой процесс всё ещё держит открытый дескриптор службы. Повторите установку после перезагрузки.");
    }

    private static bool IsServiceNotFound(string output) =>
        output.Contains("1060", StringComparison.OrdinalIgnoreCase) ||
        output.Contains("does not exist", StringComparison.OrdinalIgnoreCase) ||
        output.Contains("не существует", StringComparison.OrdinalIgnoreCase);

    private static void RemoveFirewallRule() =>
        RunProcess("netsh.exe", $"advfirewall firewall delete rule name=\"{FirewallRuleName}\"");

    private static string ClassifyServiceAccount(string account)
    {
        if (account.StartsWith(@"NT SERVICE\", StringComparison.OrdinalIgnoreCase))
            return "Virtual Service Account (NT SERVICE)";
        if (account.Equals("LocalSystem", StringComparison.OrdinalIgnoreCase) ||
            account.Equals(@"NT AUTHORITY\LocalService", StringComparison.OrdinalIgnoreCase) ||
            account.Equals(@"NT AUTHORITY\NetworkService", StringComparison.OrdinalIgnoreCase))
            return "Встроенная системная учётная запись";
        return "Обычная пользовательская учётная запись";
    }

    private static void ShowDiagnostics()
    {
        var query = RunProcess("sc.exe", $"queryex {ServiceName}");
        var config = RunProcess("sc.exe", $"qc {ServiceName}");
        var serviceAccount = GetServiceAccount() ?? "Служба не зарегистрирована";
        var accountType = serviceAccount.StartsWith(@"NT SERVICE\", StringComparison.OrdinalIgnoreCase)
            ? "Virtual Service Account (NT SERVICE)"
            : serviceAccount.Equals("LocalSystem", StringComparison.OrdinalIgnoreCase) ||
              serviceAccount.Equals(@"NT AUTHORITY\LocalService", StringComparison.OrdinalIgnoreCase) ||
              serviceAccount.Equals(@"NT AUTHORITY\NetworkService", StringComparison.OrdinalIgnoreCase)
                ? "Встроенная системная учётная запись"
                : serviceAccount == "Служба не зарегистрирована"
                    ? "Не определено"
                    : "Обычная пользовательская учётная запись";
        MessageBox.Show($"Тип identity: {accountType}\nУчётная запись: {serviceAccount}\n\nСостояние службы:\n{query.Output}\n\nКонфигурация:\n{config.Output}\n\nХранилища публичных CA:\n{GetMachineTrustDiagnostics()}\n\nКаталог данных:\n{DataRoot}",
            "Medialog Sign: диагностика", MessageBoxButtons.OK, MessageBoxIcon.Information);
    }

    private static bool IsAdministrator()
    {
        using var identity = WindowsIdentity.GetCurrent();
        return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
    }

    private static void EnsureAdministrator()
    {
        if (!IsAdministrator())
            throw new UnauthorizedAccessException("Для установки серверной службы нужны права администратора.");
    }

    private static System.Text.Encoding GetWindowsCommandOutputEncoding()
    {
        // sc.exe, icacls.exe and netsh.exe write redirected console output using
        // the active Windows OEM code page, not UTF-8. Decode that byte stream
        // explicitly so localized Windows messages remain readable in diagnostics
        // and in installer error dialogs.
        System.Text.Encoding.RegisterProvider(System.Text.CodePagesEncodingProvider.Instance);
        var codePage = Native.GetOEMCP();
        if (codePage == 0)
            codePage = Native.GetACP();

        return System.Text.Encoding.GetEncoding(
            checked((int)codePage),
            System.Text.EncoderFallback.ReplacementFallback,
            System.Text.DecoderFallback.ReplacementFallback);
    }

    private static (int ExitCode, string Output) RunProcess(string file, string arguments)
    {
        var commandOutputEncoding = GetWindowsCommandOutputEncoding();
        using var process = new Process
        {
            StartInfo = new ProcessStartInfo(file, arguments)
            {
                UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardOutput = true, RedirectStandardError = true,
                StandardOutputEncoding = commandOutputEncoding,
                StandardErrorEncoding = commandOutputEncoding
            }
        };
        process.Start();
        var stdout = process.StandardOutput.ReadToEndAsync();
        var stderr = process.StandardError.ReadToEndAsync();
        process.WaitForExit();
        Task.WaitAll(stdout, stderr);
        return (process.ExitCode, stdout.Result + stderr.Result);
    }

    private static void RepairInstallerLogAcl()
    {
        var directory = Path.Combine(DataRoot, "logs");
        try
        {
            var result = RunProcess("icacls.exe",
                $"\"{directory}\" /grant:r *S-1-5-18:(OI)(CI)F *S-1-5-32-544:(OI)(CI)F /C");
            if (result.ExitCode != 0)
                WriteLog($"Could not refresh installer log directory ACL. icacls exit code={result.ExitCode}; output={result.Output.Trim()}");
        }
        catch (Exception ex)
        {
            WriteLog($"Could not refresh installer log directory ACL: {ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TryWriteResultFile(string? outputPath, string content)
    {
        if (string.IsNullOrWhiteSpace(outputPath))
            return;

        try
        {
            var fullPath = Path.GetFullPath(outputPath);
            var directory = Path.GetDirectoryName(fullPath);
            if (!string.IsNullOrWhiteSpace(directory))
                Directory.CreateDirectory(directory);
            File.WriteAllText(fullPath, content + Environment.NewLine,
                new System.Text.UTF8Encoding(true));
        }
        catch
        {
            // The result file is a best-effort channel to Inno Setup.
            // Never replace the original installation exception with an I/O error.
        }
    }

    private static void WriteLog(string message)
    {
        var line = $"{DateTimeOffset.Now:O} {message}{Environment.NewLine}";
        var primaryPath = Path.Combine(DataRoot, "logs", "installer.log");
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(primaryPath)!);
            File.AppendAllText(primaryPath, line);
            return;
        }
        catch (Exception primaryError)
        {
            // ProgramData can temporarily have stale/restrictive ACLs during a
            // full reinstall. Logging must never hide the actual provisioning error.
            var fallbackPath = Path.Combine(
                Path.GetTempPath(), "Medialog", "SigningService", "installer.log");
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(fallbackPath)!);
                File.AppendAllText(fallbackPath,
                    line + $"Primary log unavailable: {primaryError.GetType().Name}: {primaryError.Message}{Environment.NewLine}");
            }
            catch
            {
                // Logging is deliberately non-throwing, including the fallback.
            }
        }
    }

    private static class Native
    {
        [DllImport("kernel32.dll")]
        internal static extern uint GetOEMCP();

        [DllImport("kernel32.dll")]
        internal static extern uint GetACP();

        [StructLayout(LayoutKind.Sequential)]
        internal struct LsaObjectAttributes
        {
            public uint Length;
            public IntPtr RootDirectory;
            public IntPtr ObjectName;
            public uint Attributes;
            public IntPtr SecurityDescriptor;
            public IntPtr SecurityQualityOfService;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct LsaUnicodeString
        {
            public ushort Length;
            public ushort MaximumLength;
            public IntPtr Buffer;
        }

        [DllImport("advapi32.dll")]
        internal static extern uint LsaOpenPolicy(IntPtr systemName, ref LsaObjectAttributes objectAttributes,
            uint desiredAccess, out IntPtr policyHandle);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaAddAccountRights(IntPtr policyHandle, IntPtr accountSid,
            ref LsaUnicodeString userRights, uint countOfRights);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaClose(IntPtr policyHandle);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaNtStatusToWinError(uint status);

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        internal struct QueryServiceConfigData
        {
            public uint ServiceType;
            public uint StartType;
            public uint ErrorControl;
            public IntPtr BinaryPathName;
            public IntPtr LoadOrderGroup;
            public uint TagId;
            public IntPtr Dependencies;
            public IntPtr ServiceStartName;
            public IntPtr DisplayName;
        }

        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern bool LogonUser(string userName, string? domain, IntPtr password,
            int logonType, int logonProvider, out IntPtr token);
        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool CloseHandle(IntPtr handle);

        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern IntPtr OpenSCManager(string? machine, string? database, uint access);
        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern IntPtr OpenService(IntPtr manager, string name, uint access);
        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern bool QueryServiceConfig(IntPtr service, IntPtr config, uint bufferSize, out uint bytesNeeded);
        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern bool ChangeServiceConfig(IntPtr service, uint serviceType, uint startType,
            uint errorControl, string binaryPath, string? loadGroup, IntPtr tagId, string? dependencies,
            string? serviceStartName, IntPtr password, string displayName);
        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern IntPtr CreateService(IntPtr manager, string name, string display, uint access,
            uint serviceType, uint startType, uint errorControl, string binaryPath, string? loadGroup,
            IntPtr tagId, string? dependencies, string account, IntPtr password);
        [DllImport("advapi32.dll", SetLastError = true)]
        internal static extern bool StartService(IntPtr service, int argc, IntPtr argv);
        [DllImport("advapi32.dll", SetLastError = true)]
        internal static extern bool CloseServiceHandle(IntPtr handle);
    }
}
