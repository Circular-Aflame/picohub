using System;
using System.Drawing;
using System.Windows.Forms;

internal sealed class ConnectWindow : Form
{
    readonly Label status = new Label { AutoSize = true, Margin = new Padding(0, 0, 0, 12) };
    readonly Label network = new Label { AutoSize = true, MaximumSize = new Size(430, 0) };
    readonly Button startup = new Button { AutoSize = true };
    readonly Button check = new Button { AutoSize = true, Text = "检查账号网络" };
    readonly Button show = new Button { AutoSize = true, Text = "打开官方互联" };

    ConnectWindow()
    {
        Text = "PICO Studio · 互联";
        Font = new Font("Microsoft YaHei UI", 10);
        AutoScaleMode = AutoScaleMode.Dpi;
        StartPosition = FormStartPosition.CenterScreen;
        ClientSize = new Size(490, 212);
        MinimumSize = Size;
        var body = new FlowLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(18),
            FlowDirection = FlowDirection.TopDown, WrapContents = false, AutoScroll = true };
        var actions = new FlowLayoutPanel { AutoSize = true };
        actions.Controls.AddRange(new Control[] { startup, check, show });
        body.Controls.AddRange(new Control[] { status, actions, network });
        Controls.Add(body);
        startup.Click += delegate {
            try { ConnectCore.Configure(!ConnectCore.Managed); network.Text = "已更新当前用户的启动项。"; }
            catch (Exception e) { network.Text = e.Message; }
            UpdateState();
        };
        check.Click += async delegate {
            check.Enabled = false;
            network.Text = "正在检查…";
            network.Text = await ConnectCore.Ready() ? "登录和配置服务可访问，证书校验通过。" : "请检查网络、校园网认证和系统时间。";
            check.Enabled = true;
            UpdateState();
        };
        show.Click += delegate {
            try { ConnectCore.Launch(ConnectCore.Client, true); }
            catch { network.Text = "请检查互联安装目录和启动设置。"; }
        };
        Activated += delegate { UpdateState(); };
        UpdateState();
    }

    void UpdateState()
    {
        bool managed = ConnectCore.Managed;
        string path = ConnectCore.Client;
        startup.Text = managed ? "恢复官方启动" : "等待网络就绪";
        startup.Enabled = managed || path != "";
        show.Enabled = path != "";
        if (path == "")
        {
            status.Text = "请在官方 PICO 互联中开启开机启动，再返回这里。";
            return;
        }
        string account;
        switch (ConnectCore.Account(path))
        {
            case "signed": account = "互联已登录"; break;
            case "login": account = "需要登录"; break;
            case "certificate": account = "账号服务证书验证失败"; break;
            case "off": account = "互联未启动"; break;
            default: account = "登录状态待确认"; break;
        }
        status.Text = account + Environment.NewLine + (managed ? "开机后等待账号网络就绪，最多 10 分钟。" : "当前由官方互联直接启动。");
    }

    [STAThread]
    static int Main(string[] args)
    {
        System.Net.ServicePointManager.SecurityProtocol = System.Net.SecurityProtocolType.Tls12;
        if (args.Length == 1 && args[0] == "--connect-ready")
        {
            try { ConnectCore.WaitForNetwork().GetAwaiter().GetResult(); return 0; }
            catch { return 1; }
        }
        if (args.Length == 1 && args[0] == "--check")
            return ConnectCore.Ready().GetAwaiter().GetResult() ? 0 : 1;
        Application.EnableVisualStyles();
        Application.Run(new ConnectWindow());
        return 0;
    }
}
