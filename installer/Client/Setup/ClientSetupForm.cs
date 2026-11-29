using System.Diagnostics;
using System.IO.Compression;
using System.Reflection;
using System.Security.Principal;
using Microsoft.Win32;

namespace Medialog.ClientSetup;

internal sealed class ClientSetupForm : Form
{
    private readonly RadioButton _perUser = new() { Text = "Только для текущего пользователя", Checked = true, AutoSize = true };
    private readonly RadioButton _perMachine = new() { Text = "Для всех пользователей (требуются права администратора)", AutoSize = true };
    private readonly TextBox _folder = new() { ReadOnly = true, Dock = DockStyle.Fill };
    private readonly Button _browse = new() { Text = "Изменить…", AutoSize = true };
    private readonly Button _install = new() { Text = "Установить", AutoSize = true };
    private readonly Label _status = new() { AutoSize = true, Text = "Выберите область установки." };

    public ClientSetupForm()
    {
        Text = "Установка Medialog Sign";
        Width = 620;
        Height = 330;
        MinimumSize = new Size(620, 330);
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;

        var heading = new Label
        {
            Text = "Medialog Sign CryptoPro",
            Font = new Font("Segoe UI", 18, FontStyle.Bold),
            AutoSize = true,
            Location = new Point(24, 20)
        };
        var description = new Label
        {
            Text = "Установка клиентского приложения для Windows x64.",
            AutoSize = true,
            Location = new Point(26, 62)
        };
        _perUser.Location = new Point(28, 110);
        _perMachine.Location = new Point(28, 145);
        var pathLabel = new Label { Text = "Папка приложения:", AutoSize = true, Location = new Point(28, 190) };
        _folder.Location = new Point(28, 216);
        _folder.Width = 430;
        _browse.Location = new Point(468, 213);
        _install.Location = new Point(468, 255);
        _status.Location = new Point(28, 263);
        _status.MaximumSize = new Size(420, 42);

        Controls.AddRange([heading, description, _perUser, _perMachine, pathLabel, _folder, _browse, _install, _status]);
        _perUser.CheckedChanged += (_, _) => UpdateFolder();
        _perMachine.CheckedChanged += (_, _) => UpdateFolder();
        _browse.Click += (_, _) => Browse();
        _install.Click += (_, _) => Install();
        UpdateFolder();
    }

    private bool MachineScope => _perMachine.Checked;

    private string DefaultFolder => MachineScope
        ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "Medialog", "SigningClient")
        : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", "Medialog", "SigningClient");

    private void UpdateFolder() => _folder.Text = DefaultFolder;

    private void Browse()
    {
        using var dialog = new FolderBrowserDialog { Description = "Выберите папку установки", SelectedPath = _folder.Text, ShowNewFolderButton = true };
        if (dialog.ShowDialog(this) == DialogResult.OK) _folder.Text = dialog.SelectedPath;
    }

    private void Install()
    {
        try
        {
            if (MachineScope && !ClientInstaller.IsAdministrator())
            {
                var start = new ProcessStartInfo(Application.ExecutablePath)
                {
                    UseShellExecute = true,
                    Verb = "runas",
                    ArgumentList = { "--install-machine", "--target", _folder.Text }
                };
                using var process = Process.Start(start);
                if (process is null) throw new InvalidOperationException("Не удалось запустить установщик с повышенными правами.");
                Close();
                return;
            }

            var target = Path.GetFullPath(_folder.Text);
            ClientInstaller.Install(target, MachineScope);
            MessageBox.Show(this, "Клиент установлен. Запустить приложение можно из меню «Пуск». Адрес сервера задаётся в самом клиенте.", "Medialog Sign", MessageBoxButtons.OK, MessageBoxIcon.Information);
            Close();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "Ошибка установки", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }
}

internal static class ClientInstaller
{
    private const string ProductName = "Medialog Sign CryptoPro";
    private const string ExecutableName = "medialog_signing_client.exe";
    private const string ManifestName = ".medialog-installed-files.txt";

    public static bool IsAdministrator()
    {
        using var identity = WindowsIdentity.GetCurrent();
        return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
    }

    public static void Install(string target, bool machine)
    {
        if (machine && !IsAdministrator()) throw new UnauthorizedAccessException("Для установки для всех пользователей запустите установщик с правами администратора.");
        var payload = Assembly.GetExecutingAssembly().GetManifestResourceStream("ClientPayload.zip")
            ?? throw new InvalidOperationException("В установщик не встроен клиентский пакет. Пересоберите release artifacts.");
        Directory.CreateDirectory(target);

        var installed = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        using (var archive = new ZipArchive(payload, ZipArchiveMode.Read, leaveOpen: false))
        {
            foreach (var entry in archive.Entries)
            {
                if (string.IsNullOrEmpty(entry.Name)) continue;
                var destination = Path.GetFullPath(Path.Combine(target, entry.FullName));
                var prefix = Path.GetFullPath(target) + Path.DirectorySeparatorChar;
                if (!destination.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("Пакет содержит недопустимый путь.");
                Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
                entry.ExtractToFile(destination, overwrite: true);
                installed.Add(Path.GetRelativePath(target, destination));
            }
        }

        var setupPath = Application.ExecutablePath;
        var uninstallerPath = Path.Combine(target, "Uninstall-Medialog.exe");
        File.Copy(setupPath, uninstallerPath, overwrite: true);
        installed.Add("Uninstall-Medialog.exe");
        File.WriteAllLines(Path.Combine(target, ManifestName), installed.OrderBy(x => x, StringComparer.OrdinalIgnoreCase));

        var common = machine;
        var startMenu = Environment.GetFolderPath(common ? Environment.SpecialFolder.CommonPrograms : Environment.SpecialFolder.Programs);
        var shortcutDirectory = Path.Combine(startMenu, "Medialog");
        Directory.CreateDirectory(shortcutDirectory);
        var shortcutPath = Path.Combine(shortcutDirectory, "Medialog Sign.lnk");
        CreateShortcut(shortcutPath, Path.Combine(target, ExecutableName), target);

        using var key = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64)
            .CreateSubKey(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient");
        using var userKey = RegistryKey.OpenBaseKey(RegistryHive.CurrentUser, RegistryView.Default);
        var uninstallRoot = machine
            ? RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64)
            : userKey;
        using var uninstall = uninstallRoot.CreateSubKey(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient");
        uninstall.SetValue("DisplayName", ProductName);
        uninstall.SetValue("DisplayVersion", "1.0.0");
        uninstall.SetValue("Publisher", "Medialog");
        uninstall.SetValue("InstallLocation", target);
        uninstall.SetValue("UninstallString", $"\\"{uninstallerPath}\\" --uninstall {(machine ? "--machine" : "--user")}");
        uninstall.SetValue("NoModify", 1, RegistryValueKind.DWord);
        uninstall.SetValue("NoRepair", 1, RegistryValueKind.DWord);
    }

    public static void Uninstall(bool machine)
    {
        if (machine && !IsAdministrator())
        {
            var start = new ProcessStartInfo(Application.ExecutablePath)
            {
                UseShellExecute = true,
                Verb = "runas",
                ArgumentList = { "--uninstall", "--machine" }
            };
            Process.Start(start);
            return;
        }

        var root = machine
            ? RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64)
            : RegistryKey.OpenBaseKey(RegistryHive.CurrentUser, RegistryView.Default);
        using var uninstall = root.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient");
        var target = uninstall?.GetValue("InstallLocation") as string;
        if (string.IsNullOrWhiteSpace(target) || !Directory.Exists(target)) return;

        var manifest = Path.Combine(target, ManifestName);
        if (File.Exists(manifest))
        {
            foreach (var relative in File.ReadAllLines(manifest))
            {
                var full = Path.GetFullPath(Path.Combine(target, relative));
                var prefix = Path.GetFullPath(target) + Path.DirectorySeparatorChar;
                if (!full.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) continue;
                if (File.Exists(full)) File.Delete(full);
            }
            File.Delete(manifest);
        }

        var programs = Environment.GetFolderPath(machine ? Environment.SpecialFolder.CommonPrograms : Environment.SpecialFolder.Programs);
        var shortcutDirectory = Path.Combine(programs, "Medialog");
        var shortcut = Path.Combine(shortcutDirectory, "Medialog Sign.lnk");
        if (File.Exists(shortcut)) File.Delete(shortcut);
        if (Directory.Exists(shortcutDirectory) && !Directory.EnumerateFileSystemEntries(shortcutDirectory).Any())
            Directory.Delete(shortcutDirectory);
        try { Directory.Delete(target, recursive: false); } catch { }
        root.DeleteSubKeyTree(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient", throwOnMissingSubKey: false);
    }

    private static void CreateShortcut(string shortcutPath, string targetPath, string workingDirectory)
    {
        var shellType = Type.GetTypeFromProgID("WScript.Shell")
            ?? throw new InvalidOperationException("Windows Script Host недоступен для создания ярлыка.");
        dynamic shell = Activator.CreateInstance(shellType)!;
        dynamic shortcut = shell.CreateShortcut(shortcutPath);
        shortcut.TargetPath = targetPath;
        shortcut.WorkingDirectory = workingDirectory;
        shortcut.Description = ProductName;
        shortcut.Save();
        System.Runtime.InteropServices.Marshal.FinalReleaseComObject(shortcut);
        System.Runtime.InteropServices.Marshal.FinalReleaseComObject(shell);
    }
}
