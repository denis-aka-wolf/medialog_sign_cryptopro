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

        Run("icacls.exe", $"\"{dataRoot}\" /grant \"{account}:(OI)(CI)M\" /T /C");
        Run("icacls.exe", $"\"{programRoot}\" /grant \"{account}:(OI)(CI)RX\" /T /C");

        var manager = OpenSCManager(null, null, ScManagerCreateService);
        if (manager == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось открыть диспетчер служб.");
        IntPtr service = IntPtr.Zero;
        IntPtr passwordPtr = IntPtr.Zero;
        try
        {
            passwordPtr = Marshal.SecureStringToGlobalAllocUnicode(password);
            service = CreateService(manager, ServiceName, ServiceDisplayName,
                ServiceAllAccess, ServiceWin32OwnProcess, ServiceAutoStart, ServiceErrorNormal,
                $"\"{serviceExe}\"", IntPtr.Zero, IntPtr.Zero, null, account, passwordPtr);
            if (service == IntPtr.Zero)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "Не удалось зарегистрировать службу. Проверьте учётную запись и право «Вход в качестве службы».");

            Run("netsh.exe", $"advfirewall firewall add rule name=\"Medialog Signing Service HTTPS\" dir=in action=allow protocol=TCP localport={port} remoteip=localsubnet profile=domain,private");
            if (!StartService(service, 0, IntPtr.Zero))
            {
                var error = Marshal.GetLastWin32Error();
                throw new Win32Exception(error, "Служба зарегистрирована, но не запустилась. Проверьте журналы Windows и CryptoPro под выбранной учётной записью.");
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

    private static bool ServiceExists()
    {
        using var process = Process.Start(new ProcessStartInfo("sc.exe", $"query {ServiceName}") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true })!;
        process.WaitForExit();
        return process.ExitCode == 0;
    }

    private static void Run(string file, string arguments)
    {
        using var process = Process.Start(new ProcessStartInfo(file, arguments) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true })
            ?? throw new InvalidOperationException($"Не удалось запустить {file}.");
        var stdout = process.StandardOutput.ReadToEnd();
        var stderr = process.StandardError.ReadToEnd();
        process.WaitForExit();
        if (process.ExitCode != 0) throw new InvalidOperationException($"{file} завершился с кодом {process.ExitCode}: {stdout} {stderr}");
    }
}
