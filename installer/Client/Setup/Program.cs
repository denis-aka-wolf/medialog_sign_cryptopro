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

        Application.Run(new ClientSetupForm());
    }
}
