using System.ComponentModel;
using System.Diagnostics;
using Microsoft.Win32;
using System.Net;
using System.Net.Http;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Security;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Medialog.ServiceProvisioner;

internal static class Program
{
    private const string ServiceName = "MedialogSigningService";
    private const string ServiceDisplayName = "Medialog CryptoPro Signing Service";
    private const string FirewallRuleName = "Medialog Signing Service HTTPS";

    [STAThread]
    private static int Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        Dictionary<string, string>? options = null;
        try
        {
            options = Parse(args);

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
            if (options.ContainsKey("uninstall"))
            {
                if (!options.ContainsKey("full-cleanup"))
                    PreserveConfigurationForUninstall();
                RemoveService();
                RemoveFirewallRule();
                if (options.ContainsKey("full-cleanup"))
                {
                    var data = DataRoot;
                    if (Directory.Exists(data)) Directory.Delete(data, recursive: true);
                }
                return 0;
            }
            if (options.ContainsKey("export-settings"))
            {
                ExportSettings(Required(options, "install-root"), Required(options, "output"));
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
            Install(installRoot, bind, advertised, port);
            return 0;
        }
        catch (OperationCanceledException)
        {
            if (options?.ContainsKey("install") == true)
            {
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
            try { WriteLog($"ERROR {ex.GetType().FullName}: {ex.Message}{Environment.NewLine}{ex}"); } catch { }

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
            if (key is "stop" or "uninstall" or "full-cleanup" or "diagnostics" or "export-settings" or "install" or "preflight")
                result[key] = "true";
            else if (i + 1 < args.Length)
                result[key] = args[++i];
            else
                throw new ArgumentException($"Для параметра --{key} не задано значение.");
        }
        return result;
    }

    private static void Install(string installRoot, string bind, string advertised, int port)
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

        using var portProbe = new Socket(bindAddress.AddressFamily, SocketType.Stream, ProtocolType.Tcp);
        try { portProbe.Bind(new IPEndPoint(bindAddress, port)); }
        catch (SocketException ex)
        {
            throw new InvalidOperationException($"Порт {port} на адресе {bind} недоступен. Возможно, он уже занят другой службой.", ex);
        }

        RunBridgePreflight(bridgePath);

        var existingAccount = GetServiceAccount();
        var localAccountExists = LocalServiceAccountExists();
        using var accountSelection = new ServiceAccountSelectionForm(existingAccount, localAccountExists);
        if (accountSelection.ShowDialog() != DialogResult.OK)
            throw new OperationCanceledException("Выбор учётной записи службы отменён пользователем.");

        var serviceAccount = accountSelection.SelectedAccount;
        var createLocalAccount = accountSelection.CreateLocalAccount;
        if (serviceAccount.Equals("LocalSystem", StringComparison.OrdinalIgnoreCase) ||
            serviceAccount.Equals("SYSTEM", StringComparison.OrdinalIgnoreCase) ||
            serviceAccount.Equals(@"NT AUTHORITY\SYSTEM", StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException("LocalSystem запрещён политикой Medialog Sign.");

        using var password = accountSelection.KeepExistingAccount ? null : PromptPassword(serviceAccount, createLocalAccount);
        if (password is not null)
        {
            if (createLocalAccount)
                CreateLocalServiceAccount(password);
            else
                ValidateCredentials(serviceAccount, password, 5);
        }

        var sid = ResolveSid(serviceAccount);
        EnsureServiceLogonRight(sid);

        Directory.CreateDirectory(Path.Combine(DataRoot, "data"));
        Directory.CreateDirectory(Path.Combine(DataRoot, "logs"));
        Directory.CreateDirectory(Path.Combine(DataRoot, "backups"));
        ConfigureServiceJson(configPath, defaultsPath, bindAddress, advertised, port);
        ApplyAcl(DataRoot, sid, "(OI)(CI)M");
        ApplyAcl(root, sid, "(OI)(CI)RX");

        CreateOrUpdateAndStartService(serviceExe, serviceAccount, password);
        ConfigureFirewall(port);
        WaitForHealth(bindAddress, port);
        WriteLog($"Service started and HTTPS health check passed. Identity={serviceAccount}; endpoint={advertised}:{port}.");
        MessageBox.Show(
            "Служба Windows запущена, HTTPS endpoint отвечает на /api/v1/health.\n\nЭто подтверждает запуск приложения, но ещё не подтверждает доступность CryptoPro, закрытых ключей и успешное тестовое подписание. Эти проверки выполняются отдельно в административной диагностике.",
            "Medialog Sign: установка службы завершена",
            MessageBoxButtons.OK, MessageBoxIcon.Information);
    }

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

    private static bool LocalServiceAccountExists()
    {
        try
        {
            _ = (SecurityIdentifier)new NTAccount(Environment.MachineName, "MedialogSign")
                .Translate(typeof(SecurityIdentifier));
            return true;
        }
        catch (IdentityNotMappedException)
        {
            return false;
        }
    }

    private static void CreateLocalServiceAccount(SecureString password)
    {
        var userName = Marshal.StringToHGlobalUni("MedialogSign");
        var passwordPtr = Marshal.SecureStringToGlobalAllocUnicode(password);
        var comment = Marshal.StringToHGlobalUni("Medialog Sign Windows service account");
        try
        {
            var info = new Native.UserInfo1
            {
                Name = userName,
                Password = passwordPtr,
                Privilege = 1,
                Comment = comment,
                Flags = 0x0001 | 0x0200
            };
            var status = Native.NetUserAdd(null, 1, ref info, out _);
            if (status == 2224)
                throw new InvalidOperationException(@"Локальная учётная запись .\MedialogSign уже существует. Повторите выбор учётной записи.");
            if (status != 0)
                throw new Win32Exception((int)status,
                    $"Не удалось создать локальную учётную запись .\\MedialogSign. Код Windows: {status}.");
        }
        finally
        {
            Marshal.FreeHGlobal(userName);
            Marshal.ZeroFreeGlobalAllocUnicode(passwordPtr);
            Marshal.FreeHGlobal(comment);
        }
    }

    private static SecureString PromptPassword(string account, bool creatingAccount = false)
    {
        using var form = new CredentialForm(account, creatingAccount);
        if (form.ShowDialog() != DialogResult.OK)
            throw new OperationCanceledException("Настройка службы отменена пользователем.");
        var password = form.Password;
        if (password.Length == 0)
        {
            password.Dispose();
            throw new InvalidOperationException("Пароль учётной записи не может быть пустым.");
        }
        return password;
    }

    private static string? GetServiceAccount()
    {
        var manager = Native.OpenSCManager(null, null, 0x0001);
        if (manager == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб для проверки существующей установки.");
        IntPtr service = IntPtr.Zero;
        IntPtr buffer = IntPtr.Zero;
        try
        {
            service = Native.OpenService(manager, ServiceName, 0x0001);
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
        var configPath = Path.Combine(Path.GetFullPath(installRoot), "appsettings.json");
        if (!File.Exists(configPath))
        {
            var retainedConfig = Path.Combine(DataRoot, "configuration", "appsettings.json");
            if (File.Exists(retainedConfig)) configPath = retainedConfig;
            else return;
        }

        var config = JsonNode.Parse(File.ReadAllText(configPath))?.AsObject()
            ?? throw new InvalidDataException("Не удалось прочитать текущую конфигурацию сервера.");
        var signing = config["SigningService"]?.AsObject();
        var https = signing?["Https"]?.AsObject();
        var pki = signing?["Pki"]?.AsObject();
        var bind = https?["BindAddress"]?.ToString() ?? "0.0.0.0";
        var port = https?["Port"]?.ToString() ?? "8443";
        var advertised = pki?["ServerDnsNames"] is JsonArray names && names.Count > 0
            ? names[0]?.ToString() ?? Environment.MachineName
            : Environment.MachineName;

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
        if (pki["ServerDnsNames"] is JsonArray serverNames)
        {
            if (!serverNames.Any(name => string.Equals(name?.ToString(), advertised, StringComparison.OrdinalIgnoreCase)))
                serverNames.Add(JsonValue.Create(advertised));
        }
        else
        {
            pki["ServerDnsNames"] = new JsonArray(JsonValue.Create(advertised));
        }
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

    private static void ValidateCredentials(string account, SecureString password, int logonType)
    {
        string domain;
        string user;
        var normalized = account.StartsWith(@".\", StringComparison.Ordinal)
            ? Environment.MachineName + account[1..] : account;
        var separator = normalized.IndexOf('\\');
        if (separator >= 0)
        {
            domain = normalized[..separator];
            user = normalized[(separator + 1)..];
        }
        else
        {
            domain = string.Empty;
            user = normalized;
        }

        var passwordPtr = Marshal.SecureStringToGlobalAllocUnicode(password);
        try
        {
            if (!Native.LogonUser(user, domain, passwordPtr, logonType, 0, out var token))
            {
                var error = Marshal.GetLastWin32Error();
                var explanation = error == 1385
                    ? "Учетной записи запрещён этот тип входа. Проверьте локальную и доменную политики «Вход в качестве службы» и «Запретить вход в качестве службы»."
                    : error == 1326
                        ? "Windows отклонила имя пользователя или пароль."
                        : new Win32Exception(error).Message;
                throw new InvalidOperationException($"Проверка учётных данных «{account}» не пройдена. {explanation} (код {error}).");
            }
            Native.CloseHandle(token);
        }
        finally { Marshal.ZeroFreeGlobalAllocUnicode(passwordPtr); }
    }

    private static void EnsureServiceLogonRight(SecurityIdentifier sid)
    {
        const string requiredRight = "SeServiceLogonRight";
        const string deniedRight = "SeDenyServiceLogonRight";
        var sidBytes = new byte[sid.BinaryLength];
        sid.GetBinaryForm(sidBytes, 0);
        var sidPtr = Marshal.AllocHGlobal(sidBytes.Length);
        Marshal.Copy(sidBytes, 0, sidPtr, sidBytes.Length);
        IntPtr policy = IntPtr.Zero;
        try
        {
            var attributes = new Native.LsaObjectAttributes { Length = Marshal.SizeOf<Native.LsaObjectAttributes>() };
            var status = Native.LsaOpenPolicy(IntPtr.Zero, ref attributes, 0x00000800 | 0x00000010, out policy);
            if (status != 0) throw new Win32Exception((int)Native.LsaNtStatusToWinError(status), "Не удалось открыть локальную политику безопасности Windows.");
            var rights = ReadRights(policy, sidPtr);
            if (rights.Contains(deniedRight, StringComparer.OrdinalIgnoreCase))
                throw new InvalidOperationException($"Для «{sid.Value}» назначено право «Запретить вход в качестве службы». Удалите конфликт в локальной или доменной политике безопасности.");
            if (!rights.Contains(requiredRight, StringComparer.OrdinalIgnoreCase))
            {
                var rightPtr = Marshal.StringToHGlobalUni(requiredRight);
                try
                {
                    var right = new Native.LsaUnicodeString
                    {
                        Length = (ushort)(requiredRight.Length * 2),
                        MaximumLength = (ushort)((requiredRight.Length + 1) * 2),
                        Buffer = rightPtr
                    };
                    status = Native.LsaAddAccountRights(policy, sidPtr, ref right, 1);
                    if (status != 0)
                        throw new Win32Exception((int)Native.LsaNtStatusToWinError(status), "Не удалось назначить право «Вход в качестве службы».");
                }
                finally { Marshal.FreeHGlobal(rightPtr); }
            }
        }
        finally
        {
            if (policy != IntPtr.Zero) Native.LsaClose(policy);
            Marshal.FreeHGlobal(sidPtr);
        }
    }

    private static HashSet<string> ReadRights(IntPtr policy, IntPtr sid)
    {
        var result = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var status = Native.LsaEnumerateAccountRights(policy, sid, out var buffer, out var count);
        if (status == 0xC0000034u) return result; // STATUS_OBJECT_NAME_NOT_FOUND
        if (status != 0) throw new Win32Exception((int)Native.LsaNtStatusToWinError(status), "Не удалось прочитать права учётной записи.");
        try
        {
            var itemSize = Marshal.SizeOf<Native.LsaUnicodeString>();
            for (var i = 0; i < count; i++)
            {
                var item = Marshal.PtrToStructure<Native.LsaUnicodeString>(IntPtr.Add(buffer, i * itemSize));
                result.Add(Marshal.PtrToStringUni(item.Buffer, item.Length / 2) ?? string.Empty);
            }
        }
        finally { Native.LsaFreeMemory(buffer); }
        return result;
    }

    private static void ApplyAcl(string directory, SecurityIdentifier sid, string permissions)
    {
        var result = RunProcess("icacls.exe", $"\"{directory}\" /grant *{sid.Value}:{permissions} /T /C");
        if (result.ExitCode != 0)
            throw new InvalidOperationException($"Не удалось назначить разрешения для «{directory}». Код icacls: {result.ExitCode}.");
    }

    private static void CreateOrUpdateAndStartService(string exe, string account, SecureString? password)
    {
        var manager = Native.OpenSCManager(null, null, 0x0002);
        if (manager == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб Windows.");
        IntPtr service = IntPtr.Zero;
        IntPtr passwordPtr = IntPtr.Zero;
        try
        {
            if (password is not null)
                passwordPtr = Marshal.SecureStringToGlobalAllocUnicode(password);

            service = Native.OpenService(manager, ServiceName, 0xF01FF);
            if (service != IntPtr.Zero)
            {
                StopService();
                var startName = password is null ? null : account;
                if (!Native.ChangeServiceConfig(service, 0xFFFFFFFF, 0x2, 0xFFFFFFFF,
                    $"\"{exe}\"", null, IntPtr.Zero, null, startName, passwordPtr, ServiceDisplayName))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось обновить конфигурацию существующей службы.");
            }
            else
            {
                if (password is null)
                    throw new InvalidOperationException("Служба не зарегистрирована, но пароль для её первой установки не был запрошен.");
                service = Native.CreateService(manager, ServiceName, ServiceDisplayName, 0xF01FF,
                    0x10, 0x2, 0x1, $"\"{exe}\"", null, IntPtr.Zero, null, account, passwordPtr);
                if (service == IntPtr.Zero)
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось зарегистрировать службу Windows.");
            }

            if (!Native.StartService(service, 0, IntPtr.Zero))
            {
                var error = Marshal.GetLastWin32Error();
                if (error == 1069 && password is null)
                {
                    using var correctionPassword = PromptPassword(account);
                    ValidateCredentials(account, correctionPassword, 5);
                    var correctionPtr = Marshal.SecureStringToGlobalAllocUnicode(correctionPassword);
                    try
                    {
                        if (!Native.ChangeServiceConfig(service, 0xFFFFFFFF, 0x2, 0xFFFFFFFF,
                            $"\"{exe}\"", null, IntPtr.Zero, null, account, correctionPtr, ServiceDisplayName))
                            throw new Win32Exception(Marshal.GetLastWin32Error(), "Windows не приняла новые учётные данные службы.");
                    }
                    finally { Marshal.ZeroFreeGlobalAllocUnicode(correctionPtr); }

                    if (!Native.StartService(service, 0, IntPtr.Zero))
                        throw new Win32Exception(Marshal.GetLastWin32Error(), "Служба не запустилась даже после повторной проверки пароля.");
                }
                else if (error != 1056)
                    throw new Win32Exception(error, "Служба зарегистрирована, но не запустилась.");
            }
        }
        finally
        {
            if (passwordPtr != IntPtr.Zero) Marshal.ZeroFreeGlobalAllocUnicode(passwordPtr);
            if (service != IntPtr.Zero) Native.CloseServiceHandle(service);
            Native.CloseServiceHandle(manager);
        }
    }

    private static void ConfigureFirewall(int port)
    {
        RunProcess("netsh.exe", $"advfirewall firewall delete rule name=\"{FirewallRuleName}\"");
        var result = RunProcess("netsh.exe",
            $"advfirewall firewall add rule name=\"{FirewallRuleName}\" dir=in action=allow protocol=TCP localport={port} remoteip=localsubnet profile=domain,private");
        if (result.ExitCode != 0) throw new InvalidOperationException($"Не удалось создать правило брандмауэра. Код netsh: {result.ExitCode}.");
    }

    private static void WaitForHealth(IPAddress bind, int port)
    {
        var host = bind.Equals(IPAddress.Any) ? "127.0.0.1" :
            bind.Equals(IPAddress.IPv6Any) ? "::1" : bind.ToString();
        var authority = bind.AddressFamily == AddressFamily.InterNetworkV6 ? $"[{host}]" : host;
        using var handler = new HttpClientHandler
        {
            ServerCertificateCustomValidationCallback = HttpClientHandler.DangerousAcceptAnyServerCertificateValidator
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

    private static void StopService()
    {
        var result = RunProcess("sc.exe", $"stop {ServiceName}");
        if (result.ExitCode != 0 && !result.Output.Contains("1062", StringComparison.OrdinalIgnoreCase))
        {
            // A stopped service is an acceptable state; query confirms it.
            var query = RunProcess("sc.exe", $"query {ServiceName}");
            if (query.ExitCode == 0 && query.Output.Contains("STOPPED", StringComparison.OrdinalIgnoreCase)) return;
            if (query.ExitCode != 0) return;
            throw new InvalidOperationException("Не удалось остановить службу перед обслуживанием.");
        }
        for (var i = 0; i < 40; i++)
        {
            var query = RunProcess("sc.exe", $"query {ServiceName}");
            if (query.ExitCode != 0 || query.Output.Contains("STOPPED", StringComparison.OrdinalIgnoreCase)) return;
            Thread.Sleep(500);
        }
        throw new InvalidOperationException("Служба не остановилась за 20 секунд.");
    }

    private static void RemoveService()
    {
        var query = RunProcess("sc.exe", $"query {ServiceName}");
        if (query.ExitCode != 0) return;
        StopService();
        var result = RunProcess("sc.exe", $"delete {ServiceName}");
        if (result.ExitCode != 0) throw new InvalidOperationException("Не удалось удалить регистрацию Windows-службы.");
    }

    private static void RemoveFirewallRule() =>
        RunProcess("netsh.exe", $"advfirewall firewall delete rule name=\"{FirewallRuleName}\"");

    private static void ShowDiagnostics()
    {
        var query = RunProcess("sc.exe", $"queryex {ServiceName}");
        var config = RunProcess("sc.exe", $"qc {ServiceName}");
        MessageBox.Show($"Состояние службы:\n{query.Output}\n\nКонфигурация:\n{config.Output}\n\nКаталог данных:\n{DataRoot}",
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

    private static (int ExitCode, string Output) RunProcess(string file, string arguments)
    {
        using var process = new Process
        {
            StartInfo = new ProcessStartInfo(file, arguments)
            {
                UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardOutput = true, RedirectStandardError = true,
                StandardOutputEncoding = System.Text.Encoding.UTF8,
                StandardErrorEncoding = System.Text.Encoding.UTF8
            }
        };
        process.Start();
        var stdout = process.StandardOutput.ReadToEndAsync();
        var stderr = process.StandardError.ReadToEndAsync();
        process.WaitForExit();
        Task.WaitAll(stdout, stderr);
        return (process.ExitCode, stdout.Result + stderr.Result);
    }

    private static void WriteLog(string message)
    {
        var path = Path.Combine(DataRoot, "logs", "installer.log");
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        File.AppendAllText(path, $"{DateTimeOffset.Now:O} {message}{Environment.NewLine}");
    }

    private sealed class ServiceAccountSelectionForm : Form
    {
        private readonly RadioButton _keepCurrent = new();
        private readonly RadioButton _useMedialog = new();
        private readonly RadioButton _createMedialog = new();
        private readonly RadioButton _useOther = new();
        private readonly TextBox _otherAccount = new();

        public string SelectedAccount { get; private set; } = string.Empty;
        public bool CreateLocalAccount { get; private set; }
        public bool KeepExistingAccount { get; private set; }

        public ServiceAccountSelectionForm(string? existingAccount, bool localAccountExists)
        {
            Text = "Учётная запись службы Medialog Sign";
            Font = new Font("Segoe UI", 9F);
            BackColor = Color.White;
            Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            AutoScaleMode = AutoScaleMode.Dpi;
            ClientSize = new Size(620, existingAccount is null ? 300 : 350);

            var layout = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                Padding = new Padding(20),
                ColumnCount = 1,
                RowCount = 6
            };
            layout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            for (var i = 0; i < 6; i++)
                layout.RowStyles.Add(new RowStyle(i == 4 ? SizeType.Percent : SizeType.AutoSize, i == 4 ? 100 : 0));

            var intro = new Label
            {
                AutoSize = true,
                MaximumSize = new Size(560, 0),
                Margin = new Padding(0, 0, 0, 12),
                Text = existingAccount is null
                    ? "Выберите учётную запись, от имени которой будет работать служба Windows."
                    : $"Сейчас служба работает от имени «{existingAccount}». Вы можете сохранить её или выбрать другую."
            };
            layout.Controls.Add(intro, 0, 0);

            var isCurrentMedialog = string.Equals(existingAccount, @".\MedialogSign", StringComparison.OrdinalIgnoreCase) ||
                                    string.Equals(existingAccount, Environment.MachineName + @"\MedialogSign", StringComparison.OrdinalIgnoreCase);
            var row = 1;
            if (existingAccount is not null)
            {
                _keepCurrent.Text = $"Оставить текущую учётную запись: {existingAccount}";
                _keepCurrent.AutoSize = true;
                _keepCurrent.Checked = true;
                layout.Controls.Add(_keepCurrent, 0, row++);
            }

            if (!isCurrentMedialog)
            {
                if (localAccountExists)
                {
                    _useMedialog.Text = @"Использовать существующую учётную запись .\MedialogSign";
                    _useMedialog.AutoSize = true;
                    _useMedialog.Checked = existingAccount is null;
                    layout.Controls.Add(_useMedialog, 0, row++);
                }
                else
                {
                    _createMedialog.Text = @"Создать локальную учётную запись .\MedialogSign";
                    _createMedialog.AutoSize = true;
                    _createMedialog.Checked = existingAccount is null;
                    layout.Controls.Add(_createMedialog, 0, row++);
                }
            }

            _useOther.Text = "Использовать другую учётную запись Windows:";
            _useOther.AutoSize = true;
            _useOther.Checked = false;
            layout.Controls.Add(_useOther, 0, row++);
            _otherAccount.Text = string.Empty;
            _otherAccount.Dock = DockStyle.Top;
            _otherAccount.Enabled = _useOther.Checked;
            layout.Controls.Add(_otherAccount, 0, row++);

            foreach (var radio in new[] { _keepCurrent, _useMedialog, _createMedialog, _useOther })
                radio.CheckedChanged += (_, _) => _otherAccount.Enabled = _useOther.Checked;

            var buttons = new FlowLayoutPanel
            {
                Dock = DockStyle.Fill,
                FlowDirection = FlowDirection.RightToLeft,
                AutoSize = true,
                Padding = new Padding(0, 12, 0, 0)
            };
            var ok = new Button { Text = "Продолжить", AutoSize = true };
            var cancel = new Button { Text = "Отмена", AutoSize = true, DialogResult = DialogResult.Cancel };
            buttons.Controls.Add(ok);
            buttons.Controls.Add(cancel);
            layout.Controls.Add(buttons, 0, 5);
            Controls.Add(layout);
            AcceptButton = ok;
            CancelButton = cancel;

            ok.Click += (_, e) =>
            {
                if (_keepCurrent.Checked && existingAccount is not null)
                {
                    SelectedAccount = existingAccount;
                    KeepExistingAccount = true;
                }
                else if (_useMedialog.Checked)
                    SelectedAccount = @".\MedialogSign";
                else if (_createMedialog.Checked)
                {
                    SelectedAccount = @".\MedialogSign";
                    CreateLocalAccount = true;
                }
                else if (_useOther.Checked && !string.IsNullOrWhiteSpace(_otherAccount.Text))
                    SelectedAccount = _otherAccount.Text.Trim();
                else
                {
                    MessageBox.Show(this, "Выберите учётную запись и заполните её имя.", "Medialog Sign",
                        MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }

                DialogResult = DialogResult.OK;
                Close();
            };
        }
    }

    private sealed class CredentialForm : Form
    {
        private readonly TextBox _account;
        private readonly TextBox _password;
        public SecureString Password
        {
            get
            {
                var value = ToSecureString(_password.Text);
                _password.Clear();
                return value;
            }
        }

        public CredentialForm(string account, bool creatingAccount = false)
        {
            Text = "Учётные данные службы Medialog Sign";
            Font = new Font("Segoe UI", 9F);
            BackColor = Color.White;
            Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.Sizable;
            MaximizeBox = true; MinimizeBox = false;
            AutoScaleMode = AutoScaleMode.Dpi;
            AutoScroll = true;

            // Keep the complete credential prompt visible on high-DPI and compact displays.
            // The form remains resizable if Windows text scaling or localization needs more room.
            var workingArea = Screen.FromPoint(Cursor.Position).WorkingArea;
            var targetWidth = Math.Max(420, Math.Min(640, workingArea.Width - 40));
            var targetHeight = Math.Max(260, Math.Min(380, workingArea.Height - 40));
            ClientSize = new Size(targetWidth, targetHeight);
            MinimumSize = new Size(Math.Min(480, targetWidth), Math.Min(300, targetHeight));

            var layout = new TableLayoutPanel
            {
                Dock = DockStyle.Fill, Padding = new Padding(22),
                ColumnCount = 2, RowCount = 4,
                AutoSize = false
            };
            layout.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 150));
            layout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));

            layout.Controls.Add(new Label { Text = "Учётная запись", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
            _account = new TextBox { Text = account, Dock = DockStyle.Fill, ReadOnly = true };
            layout.Controls.Add(_account, 1, 0);
            layout.Controls.Add(new Label { Text = "Пароль", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 1);
            _password = new TextBox { UseSystemPasswordChar = true, Dock = DockStyle.Fill };
            layout.Controls.Add(_password, 1, 1);

            var note = new Label
            {
                Text = creatingAccount
                    ? "Пароль будет задан новой локальной учётной записи Windows и использован для регистрации службы. Он не сохраняется в конфигурации, файлах ответов или журнале."
                    : "Пароль используется для проверки входа и регистрации службы Windows. Он не сохраняется в конфигурации, файлах ответов или журнале.",
                AutoSize = true, MaximumSize = new Size(targetWidth - 100, 0), Margin = new Padding(0, 16, 0, 12)
            };
            layout.Controls.Add(note, 0, 2); layout.SetColumnSpan(note, 2);

            var buttons = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.RightToLeft, AutoSize = true };
            var ok = new Button
            {
                Text = "Продолжить", AutoSize = true,
                BackColor = Color.FromArgb(18, 110, 210), ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat, Padding = new Padding(12, 4, 12, 4)
            };
            var cancel = new Button
            {
                Text = "Отмена", DialogResult = DialogResult.Cancel, AutoSize = true,
                FlatStyle = FlatStyle.Flat, Padding = new Padding(12, 4, 12, 4)
            };
            buttons.Controls.Add(ok); buttons.Controls.Add(cancel);
            layout.Controls.Add(buttons, 0, 3); layout.SetColumnSpan(buttons, 2);
            Controls.Add(layout);
            AcceptButton = ok; CancelButton = cancel;
            ok.Click += (_, _) =>
            {
                if (_password.Text.Length == 0)
                    MessageBox.Show(this, "Введите пароль учётной записи.", "Medialog Sign", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                else
                {
                    DialogResult = DialogResult.OK;
                    Close();
                }
            };
        }

        private static SecureString ToSecureString(string value)
        {
            var result = new SecureString();
            foreach (var ch in value) result.AppendChar(ch);
            result.MakeReadOnly();
            return result;
        }
    }

    private static class Native
    {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        internal struct UserInfo1
        {
            public IntPtr Name;
            public IntPtr Password;
            public uint PasswordAge;
            public uint Privilege;
            public IntPtr HomeDirectory;
            public IntPtr Comment;
            public uint Flags;
            public IntPtr ScriptPath;
        }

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

        [StructLayout(LayoutKind.Sequential)]
        internal struct LsaObjectAttributes
        {
            public int Length; public IntPtr RootDirectory; public IntPtr ObjectName;
            public uint Attributes; public IntPtr SecurityDescriptor; public IntPtr SecurityQualityOfService;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct LsaUnicodeString
        {
            public ushort Length; public ushort MaximumLength; public IntPtr Buffer;
        }

        [DllImport("netapi32.dll", CharSet = CharSet.Unicode)]
        internal static extern uint NetUserAdd(string? serverName, uint level, ref UserInfo1 userInfo, out uint parameterError);
        [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern bool LogonUser(string user, string domain, IntPtr password, int logonType, int logonProvider, out IntPtr token);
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
        [DllImport("advapi32.dll")]
        internal static extern uint LsaOpenPolicy(IntPtr systemName, ref LsaObjectAttributes attributes, uint access, out IntPtr policy);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaAddAccountRights(IntPtr policy, IntPtr sid, ref LsaUnicodeString rights, uint count);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaEnumerateAccountRights(IntPtr policy, IntPtr sid, out IntPtr rights, out uint count);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaFreeMemory(IntPtr buffer);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaClose(IntPtr policy);
        [DllImport("advapi32.dll")]
        internal static extern uint LsaNtStatusToWinError(uint status);
    }
}