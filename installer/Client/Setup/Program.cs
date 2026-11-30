namespace Medialog.ClientSetup;

internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        ApplicationConfiguration.Initialize();

        if (args.Contains("--uninstall", StringComparer.OrdinalIgnoreCase))
        {
            ClientInstaller.Uninstall(args.Contains("--machine", StringComparer.OrdinalIgnoreCase));
            return;
        }

        var machineInstall = Array.FindIndex(args, x => string.Equals(x, "--install-machine", StringComparison.OrdinalIgnoreCase));
        if (machineInstall >= 0)
        {
            var targetIndex = Array.FindIndex(args, x => string.Equals(x, "--target", StringComparison.OrdinalIgnoreCase));
            var target = targetIndex >= 0 && targetIndex + 1 < args.Length
                ? args[targetIndex + 1]
                : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "Medialog", "SigningClient");
            try
            {
                ClientInstaller.Install(Path.GetFullPath(target), machine: true);
                MessageBox.Show("Клиент установлен для всех пользователей.", "Medialog Sign", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message, "Ошибка установки", MessageBoxButtons.OK, MessageBoxIcon.Error);
                Environment.ExitCode = 1;
            }
            return;
        }

        Application.Run(new ClientSetupForm());
    }
}
