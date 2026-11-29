using System.Diagnostics;
using System.IO.Compression;
using System.Reflection;
using System.Runtime.InteropServices;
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

        var heading = new Label { Text = "Medialog Sign CryptoPro", Font = new Font("Segoe UI", 18, FontStyle.Bold), AutoSize = true, Location = new Point(24, 20) };
        var description = new Label { Text = "Установка клиентского приложения для Windows x64.", AutoSize = true, Location = new Point(26, 62) };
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
                var start = new ProcessStartInfo(Application.ExecutablePath) { UseShellExecute = true, Verb = "runas" };
                start.ArgumentList.Add("--install-machine");
                start.ArgumentList.Add("--target");
                start.ArgumentList.Add(_folder.Text);
                using var process = Process.Start(start);
                if (process is null) throw new InvalidOperationException("Не удалось запустить установщик с повышенными правами.");
                Close();
                return;
            }

            ClientInstaller.Install(Path.GetFullPath(_folder.Text), MachineScope);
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
    private const string UninstallKeyPath = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient";
    private const int MoveFileDelayUntilReboot = 0x4;

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool MoveFileEx(string existingFileName, string? newFileName, int flags);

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

        var uninstallerPath = Path.Combine(target, "Uninstall-Medialog.exe");
        File.Copy(Application.ExecutablePath, uninstallerPath, overwrite: true);
        File.WriteAllLines(Path.Combine(target, ManifestName), installed.OrderBy(x => x, StringComparer.OrdinalIgnoreCase));

        var programs = Environment.GetFolderPath(machine ? Environment.SpecialFolder.CommonPrograms : Environment.SpecialFolder.Programs);
        var shortcutDirectory = Path.Combine(programs, "Medialog");
        Directory.CreateDirectory(shortcutDirectory);
        CreateShortcut(Path.Combine(shortcutDirectory, "Medialog Sign.lnk"), Path.Combine(target, ExecutableName), target);

        using var uninstallRoot = RegistryKey.OpenBaseKey(
            machine ? RegistryHive.LocalMachine : RegistryHive.CurrentUser,
            machine ? RegistryView.Registry64 : RegistryView.Default);
        using var uninstall = uninstallRoot.CreateSubKey(UninstallKeyPath);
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
            var start = new ProcessStartInfo(Application.ExecutablePath) { UseShellExecute = true, Verb = "runas" };
            start.ArgumentList.Add("--uninstall");
            start.ArgumentList.Add("--machine");
            Process.Start(start);
            return;
        }

        using var root = RegistryKey.OpenBaseKey(
            machine ? RegistryHive.LocalMachine : RegistryHive.CurrentUser,
            machine ? RegistryView.Registry64 : RegistryView.Default);
        string? target;
        using (var uninstall = root.OpenSubKey(UninstallKeyPath))
            target = uninstall?.GetValue("InstallLocation") as string;
        if (string.IsNullOrWhiteSpace(target) || !Directory.Exists(target)) return;

        var manifest = Path.Combine(target, ManifestName);
        if (File.Exists(manifest))
        {
            foreach (var relative in File.ReadAllLines(manifest))
            {
                var full = Path.GetFullPath(Path.Combine(target, relative));
                var prefix = Path.GetFullPath(target) + Path.DirectorySeparatorChar;
                if (full.StartsWith(prefix, StringComparison.OrdinalIgnoreCase) && File.Exists(full))
                    File.Delete(full);
            }
            File.Delete(manifest);
        }

        var programs = Environment.GetFolderPath(machine ? Environment.SpecialFolder.CommonPrograms : Environment.SpecialFolder.Programs);
        var shortcutDirectory = Path.Combine(programs, "Medialog");
        var shortcut = Path.Combine(shortcutDirectory, "Medialog Sign.lnk");
        if (File.Exists(shortcut)) File.Delete(shortcut);
        if (Directory.Exists(shortcutDirectory) && !Directory.EnumerateFileSystemEntries(shortcutDirectory).Any())
            Directory.Delete(shortcutDirectory);

        root.DeleteSubKeyTree(UninstallKeyPath, throwOnMissingSubKey: false);
        var self = Application.ExecutablePath;
        MoveFileEx(self, null, MoveFileDelayUntilReboot);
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
        Marshal.FinalReleaseComObject(shortcut);
        Marshal.FinalReleaseComObject(shell);
    }
}
