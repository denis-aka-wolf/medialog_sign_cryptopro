using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Security;
using System.Security.Principal;
using System.Text.Json.Nodes;

namespace Medialog.ServerSetup;

internal sealed class ServerSetupForm : Form
{
    private readonly TextBox _bind = new() { Text = "0.0.0.0", Width = 390 };
    private readonly TextBox _advertised = new() { Text = Environment.MachineName, Width = 390 };
    private readonly NumericUpDown _port = new() { Minimum = 1, Maximum = 65535, Value = 8443, Width = 120 };
    private readonly TextBox _account = new() { Text = @".\MedialogSvc", Width = 390 };
    private readonly TextBox _password = new() { UseSystemPasswordChar = true, Width = 390 };
    private readonly Button _install = new() { Text = "Установить службу", AutoSize = true };

    public ServerSetupForm()
    {
        Text = "Установка Medialog Signing Service";
        Width = 600; Height = 470; MinimumSize = new Size(600, 470);
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false;
        var panel = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(22), ColumnCount = 2, RowCount = 7, AutoSize = true };
        panel.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 170));
        panel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
        AddRow(panel, 0, "Адрес прослушивания", _bind);
        AddRow(panel, 1, "DNS/IP для клиентов и TLS", _advertised);
        AddRow(panel, 2, "HTTPS-порт", _port);
        AddRow(panel, 3, "Учётная запись службы", _account);
        AddRow(panel, 4, "Пароль учётной записи", _password);
        var note = new Label { AutoSize = true, MaximumSize = new Size(510, 80), Text = "Служба не запускается от LocalSystem. Укажите отдельную Windows-учётную запись с правом входа в качестве службы. CryptoPro CSP и CAdES Runtime должны быть предварительно установлены." };
        panel.Controls.Add(note, 0, 5); panel.SetColumnSpan(note, 2);
        panel.Controls.Add(_install, 1, 6);
        _install.Click += async (_, _) => await InstallAsync();
        Controls.Add(panel);
    }

    private static void AddRow(TableLayoutPanel panel, int row, string label, Control control)
    {
        panel.RowStyles.Add(new RowStyle(SizeType.Absolute, 48));
        panel.Controls.Add(new Label { Text = label, AutoSize = true, Anchor = AnchorStyles.Left }, 0, row);
        control.Anchor = AnchorStyles.Left | AnchorStyles.Right;
        panel.Controls.Add(control, 1, row);
    }

    private async Task InstallAsync()
    {
        _install.Enabled = false;
        try
        {
            var bindText = _bind.Text.Trim();
            if (!IPAddress.TryParse(bindText, out var bindAddress))
                throw new InvalidOperationException("Адрес прослушивания должен быть IP-адресом. Для всех интерфейсов используйте 0.0.0.0.");
            var advertised = _advertised.Text.Trim();
            if (string.IsNullOrWhiteSpace(advertised) || advertised == "0.0.0.0" || advertised.Contains('*'))
                throw new InvalidOperationException("Укажите конкретный DNS-адрес или IP. Адрес 0.0.0.0 нельзя использовать как адрес сервера или TLS SAN.");
            if (!IPAddress.TryParse(advertised, out _) &&
                (!Uri.CheckHostName(advertised).Equals(UriHostNameType.Dns) || advertised.Contains('/')))
                throw new InvalidOperationException("Некорректное DNS-имя сервера.");
            var account = _account.Text.Trim();
            if (string.IsNullOrWhiteSpace(account) || account.Equals("LocalSystem", StringComparison.OrdinalIgnoreCase) ||
                account.Equals("NT AUTHORITY\\SYSTEM", StringComparison.OrdinalIgnoreCase) ||
                account.Equals("SYSTEM", StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("LocalSystem запрещён. Укажите отдельную Windows-учётную запись.");
            if (string.IsNullOrEmpty(_password.Text))
                throw new InvalidOperationException("Введите пароль учётной записи службы.");
            var port = (int)_port.Value;
            using (var probe = new Socket(bindAddress.AddressFamily, SocketType.Stream, ProtocolType.Tcp))
            {
                try { probe.Bind(new IPEndPoint(bindAddress, port)); }
                catch (SocketException ex) { throw new InvalidOperationException($"Не удалось занять {bindText}:{port}. Порт занят или адрес недоступен.", ex); }
            }

            var confirm = MessageBox.Show(this,
                $"Будет установлена Windows-служба под учётной записью {account}.\nАдрес: {bindText}\nTLS SAN / endpoint: {advertised}\nПорт: {port}\n\nПродолжить?",
                "Подтверждение установки", MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
            if (confirm != DialogResult.Yes) return;

            var password = new SecureString();
            foreach (var ch in _password.Text) password.AppendChar(ch);
            password.MakeReadOnly();
            _password.Clear();
            await Task.Run(() => ServerInstaller.Install(bindAddress, advertised, port, account, password));
            MessageBox.Show(this,
                "Файлы сервера установлены и служба зарегистрирована. Автоматическая проверка CryptoPro под служебной учётной записью и реальное тестовое подписание ещё должны быть выполнены администратором перед эксплуатацией.",
                "Установка завершена с проверками", MessageBoxButtons.OK, MessageBoxIcon.Information);
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "Ошибка установки", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally { _install.Enabled = true; }
    }
}
