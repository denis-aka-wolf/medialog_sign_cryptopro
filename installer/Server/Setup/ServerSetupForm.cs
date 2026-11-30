using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Security;
using System.Security.Principal;
using System.Text.Json.Nodes;

namespace Medialog.ServerSetup;

internal sealed class ServerSetupForm : Form
{
    private readonly TextBox _bind = new() { Text = "0.0.0.0" };
    private readonly TextBox _advertised = new() { Text = Environment.MachineName };
    private readonly NumericUpDown _port = new() { Minimum = 1, Maximum = 65535, Value = 8443, Width = 140 };
    private readonly TextBox _account = new() { Text = @".\MedialogSvc" };
    private readonly TextBox _password = new() { UseSystemPasswordChar = true };
    private readonly Button _install = new() { Text = "Установить службу", AutoSize = true, MinimumSize = new Size(170, 38) };

    public ServerSetupForm()
    {
        Text = "Установка Medialog Signing Service";
        AutoScaleMode = AutoScaleMode.Dpi;
        ClientSize = new Size(820, 570);
        MinimumSize = new Size(760, 520);
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.Sizable;
        MaximizeBox = true;
        MinimizeBox = true;

        var scroll = new Panel
        {
            Dock = DockStyle.Fill,
            AutoScroll = true,
            Padding = new Padding(24),
        };
        var panel = new TableLayoutPanel
        {
            Dock = DockStyle.Top,
            AutoSize = true,
            AutoSizeMode = AutoSizeMode.GrowAndShrink,
            ColumnCount = 2,
            RowCount = 7,
            Padding = new Padding(0, 0, 0, 8),
        };
        panel.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 220));
        panel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));

        AddRow(panel, 0, "Адрес прослушивания", _bind);
        AddRow(panel, 1, "DNS/IP для клиентов и TLS", _advertised);
        AddRow(panel, 2, "HTTPS-порт", _port);
        AddRow(panel, 3, "Учётная запись службы", _account);
        AddRow(panel, 4, "Пароль учётной записи", _password);
        panel.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        panel.RowStyles.Add(new RowStyle(SizeType.AutoSize));

        var note = new Label
        {
            AutoSize = true,
            MaximumSize = new Size(690, 0),
            Margin = new Padding(0, 14, 0, 20),
            Text = "Служба не запускается от LocalSystem. Укажите отдельную Windows-учётную запись с правом входа в качестве службы. CryptoPro CSP и CAdES Runtime должны быть предварительно установлены.",
        };
        panel.Controls.Add(note, 0, 5);
        panel.SetColumnSpan(note, 2);

        _install.Anchor = AnchorStyles.Right;
        _install.Margin = new Padding(0, 4, 0, 4);
        panel.Controls.Add(_install, 1, 6);
        scroll.Controls.Add(panel);
        Controls.Add(scroll);

        _install.Click += async (_, _) => await InstallAsync();
    }

    private static void AddRow(TableLayoutPanel panel, int row, string label, Control control)
    {
        panel.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        var caption = new Label
        {
            Text = label,
            AutoSize = true,
            MaximumSize = new Size(205, 0),
            Anchor = AnchorStyles.Left,
            Margin = new Padding(0, 8, 12, 8),
        };
        control.Anchor = AnchorStyles.Left | AnchorStyles.Right;
        control.Margin = new Padding(0, 5, 0, 5);
        if (control is TextBox textBox)
            textBox.MinimumSize = new Size(0, 30);
        panel.Controls.Add(caption, 0, row);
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