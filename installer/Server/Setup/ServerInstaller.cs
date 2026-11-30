using System.ComponentModel;
using System.IO.Compression;
using System.Diagnostics;
using System.Net;
using System.Runtime.InteropServices;
using System.Security;
using System.Security.Principal;
using System.Text.Json.Nodes;

namespace Medialog.ServerSetup;

internal static class ServerInstaller
{
    private const string ServiceName = "MedialogSigningService";
    private const string ServiceDisplayName = "Medialog CryptoPro Signing Service";
    private const uint ScManagerCreateService = 0x0002;
    private const uint ServiceAllAccess = 0xF01FF;
    private const uint ServiceWin32OwnProcess = 0x10;
    private const uint ServiceAutoStart = 0x2;
    private const uint ServiceErrorNormal = 0x1;
    private const uint ServiceQueryStatus = 0x4;
    private const uint ServiceStart = 0x10;

    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr OpenSCManager(string? machine, string? database, uint access);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr CreateService(IntPtr manager, string name, string display, uint access,
        uint serviceType, uint startType, uint errorControl, string binaryPath, string? loadGroup,
        IntPtr tagId, string? dependencies, string account, IntPtr password);
    [DllImport("advapi32.dll", SetLastError = true)]
    private static extern bool StartService(IntPtr service, int argc, IntPtr argv);
    [DllImport("advapi32.dll", SetLastError = true)]
    private static extern bool CloseServiceHandle(IntPtr handle);

    public static void Install(IPAddress bind, string advertised, int port, string account, SecureString password)
    {
        using var identity = WindowsIdentity.GetCurrent();
        if (!new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator))
            throw new UnauthorizedAccessException("Запустите Server Setup с правами администратора.");
        if (string.IsNullOrWhiteSpace(account) || account.Length > 256 || !System.Text.RegularExpressions.Regex.IsMatch(account, @"^[A-Za-z0-9._\\@-]+$") ||
            account.Equals("LocalSystem", StringComparison.OrdinalIgnoreCase) ||
            account.Equals("SYSTEM", StringComparison.OrdinalIgnoreCase) ||
            account.Equals("NT AUTHORITY\\SYSTEM", StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Укажите допустимую отдельную Windows-учётную запись. LocalSystem запрещён.", nameof(account));

        // Resolve the account before touching Program Files or ProgramData. icacls accepts a SID
        // reliably regardless of Windows display language and avoids name-lookup ambiguity.
        var accountSid = ResolveAccountSid(account);

        var payload = typeof(ServerInstaller).Assembly.GetManifestResourceStream("ServerPayload.zip")
            ?? throw new InvalidOperationException("Серверный payload не встроен. Пересоберите release artifacts.");
        var programRoot = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "Medialog", "SigningService");
        var dataRoot = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), "Medialog", "SigningService");
        var serviceExe = Path.Combine(programRoot, "Medialog.SigningService.exe");
        var serviceConfig = Path.Combine(programRoot, "appsettings.json");

        if (ServiceExists())
            throw new InvalidOperationException("Служба уже зарегистрирована. Обновление существующей установки пока не поддерживается, чтобы не затронуть её данные.");

        Directory.CreateDirectory(programRoot);
        Directory.CreateDirectory(Path.Combine(dataRoot, "data"));
        Directory.CreateDirectory(Path.Combine(dataRoot, "logs"));
        Directory.CreateDirectory(Path.Combine(dataRoot, "backups"));

        using (var archive = new System.IO.Compression.ZipArchive(payload, System.IO.Compression.ZipArchiveMode.Read))
        {
            foreach (var entry in archive.Entries)
            {
                if (string.IsNullOrEmpty(entry.Name)) continue;
                var destination = Path.GetFullPath(Path.Combine(programRoot, entry.FullName));
                if (!destination.StartsWith(Path.GetFullPath(programRoot) + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("Серверный пакет содержит недопустимый путь.");
                Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
                entry.ExtractToFile(destination, overwrite: true);
            }
        }

        if (!File.Exists(serviceExe) || !File.Exists(serviceConfig) ||
            !File.Exists(Path.Combine(programRoot, "cryptopro_native_bridge.exe")))
            throw new InvalidOperationException("Серверный пакет неполон: отсутствуют EXE, appsettings.json или Native Bridge.");

        var config = JsonNode.Parse(File.ReadAllText(serviceConfig))?.AsObject()
            ?? throw new InvalidDataException("Не удалось прочитать appsettings.json.");
        var signing = config["SigningService"]?.AsObject()
            ?? throw new InvalidDataException("В appsettings.json отсутствует SigningService.");
        var https = signing["Https"]?.AsObject() ?? throw new InvalidDataException("Отсутствует SigningService:Https.");
        https["BindAddress"] = bind.ToString();
        https["Port"] = port;
        var pki = signing["Pki"]?.AsObject() ?? throw new InvalidDataException("Отсутствует SigningService:Pki.");
        pki["ServerDnsNames"] = new System.Text.Json.Nodes.JsonArray(System.Text.Json.Nodes.JsonValue.Create(advertised));
        var logging = signing["Logging"]?.AsObject();
        if (logging is not null) logging["RootPath"] = Path.Combine(dataRoot, "logs");
        var registry = signing["Registry"]?.AsObject();
        if (registry is not null)
        {
            registry["DatabasePath"] = Path.Combine(dataRoot, "data", "client-registry.db");
            registry["BackupDirectoryPath"] = Path.Combine(dataRoot, "backups");
        }
        var lifecycle = pki["Lifecycle"]?.AsObject();
        if (lifecycle is not null) lifecycle["StatePath"] = Path.Combine(dataRoot, "data", "pki-lifecycle.json");
        File.WriteAllText(serviceConfig, config.ToJsonString(new System.Text.Json.JsonSerializerOptions { WriteIndented = true }));

        RunAcl(dataRoot, accountSid, "(OI)(CI)M");
        RunAcl(programRoot, accountSid, "(OI)(CI)RX");

        var manager = OpenSCManager(null, null, ScManagerCreateService);
        if (manager == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб.");
        IntPtr service = IntPtr.Zero;
        IntPtr passwordPtr = IntPtr.Zero;
        try
        {
            passwordPtr = Marshal.SecureStringToGlobalAllocUnicode(password);
            service = CreateService(manager, ServiceName, ServiceDisplayName,
                ServiceAllAccess, ServiceWin32OwnProcess, ServiceAutoStart, ServiceErrorNormal,
                $"\"{serviceExe}\"", null, IntPtr.Zero, null, account, passwordPtr);
            if (service == IntPtr.Zero)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось зарегистрировать службу. Проверьте учётную запись и право «Вход в качестве службы».");

            Run("netsh.exe", $"advfirewall firewall add rule name=\"Medialog Signing Service HTTPS\" dir=in action=allow protocol=TCP localport={port} remoteip=localsubnet profile=domain,private");
            if (!StartService(service, 0, IntPtr.Zero))
            {
                var error = Marshal.GetLastWin32Error();
                var details = error switch
                {
                    2 or 3 => "Windows не нашла исполняемый файл службы или один из необходимых файлов.",
                    5 => "Отказано в доступе. Проверьте разрешения на папку установки и доступ служебной учётной записи к файлам.",
                    1069 => "Windows не смогла выполнить вход под указанной учётной записью. Проверьте пароль и наличие права «Вход в качестве службы» (SeServiceLogonRight). Локальная или доменная политика безопасности может запрещать этот вход.",
                    1053 => "Служба не ответила на запрос запуска вовремя. Проверьте журнал Application и журнал Medialog Signing Service.",
                    193 => "Неверный формат EXE или несовпадение архитектуры приложения и Windows.",
                    _ => "Откройте Просмотр событий → Журналы Windows → Система и Application. Найдите события Service Control Manager и .NET Runtime на момент запуска."
                };
                throw new InvalidOperationException(
                    $"Служба зарегистрирована, но не запустилась. Код Windows: {error} ({new Win32Exception(error).Message}). {details}\n\nИмя службы: {ServiceName}\nУчётная запись: {account}\nИсполняемый файл: {serviceExe}");
            }
        }
        catch
        {
            if (service != IntPtr.Zero) { /* Keep failed service registration for diagnosis; never delete ProgramData. */ }
            throw;
        }
        finally
        {
            if (passwordPtr != IntPtr.Zero) Marshal.ZeroFreeGlobalAllocUnicode(passwordPtr);
            if (service != IntPtr.Zero) CloseServiceHandle(service);
            CloseServiceHandle(manager);
            password.Dispose();
        }
    }

    private static SecurityIdentifier ResolveAccountSid(string account)
    {
        var normalized = account.StartsWith(".\\", StringComparison.Ordinal)
            ? Environment.MachineName + account[1..]
            : account;

        try
        {
            return (SecurityIdentifier)new NTAccount(normalized).Translate(typeof(SecurityIdentifier));
        }
        catch (IdentityNotMappedException ex)
        {
            throw new InvalidOperationException(
                $"Windows не нашла учётную запись «{account}». Создайте локального пользователя Windows с таким именем либо укажите существующую учётную запись в формате ИМЯ_КОМПЬЮТЕРА\\пользователь или ДОМЕН\\пользователь. Проверьте имя в оснастке «Локальные пользователи и группы».",
                ex);
        }
        catch (SystemException ex)
        {
            throw new InvalidOperationException(
                $"Не удалось проверить учётную запись «{account}». Убедитесь, что она существует и Windows может разрешить её имя.",
                ex);
        }
    }

    private static void RunAcl(string directory, SecurityIdentifier accountSid, string permissions)
    {
        var sid = accountSid.Value;
        Run("icacls.exe", $"\"{directory}\" /grant *{sid}:{permissions} /T /C",
            $"Не удалось назначить права «{permissions}» для каталога «{directory}». Код icacls: ");
    }

    private static bool ServiceExists()
    {
        using var process = Process.Start(new ProcessStartInfo("sc.exe", $"query {ServiceName}") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true })!;
        process.WaitForExit();
        return process.ExitCode == 0;
    }

    private static void Run(string file, string arguments, string? errorPrefix = null)
    {
        using var process = Process.Start(new ProcessStartInfo(file, arguments)
        {
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = System.Text.Encoding.UTF8,
            StandardErrorEncoding = System.Text.Encoding.UTF8
        }) ?? throw new InvalidOperationException($"Не удалось запустить системную утилиту {file}.");

        // Drain both streams to avoid blocking, but do not display localized console output:
        // its OEM code page varies by Windows language and is a common source of mojibake.
        var stdoutTask = process.StandardOutput.ReadToEndAsync();
        var stderrTask = process.StandardError.ReadToEndAsync();
        process.WaitForExit();
        Task.WaitAll(stdoutTask, stderrTask);

        if (process.ExitCode != 0)
        {
            var prefix = errorPrefix ?? $"Системная утилита {file} завершилась с ошибкой. ";
            throw new InvalidOperationException($"{prefix}Код завершения: {process.ExitCode}. Проверьте права администратора и параметры установки.");
        }
    }
}
