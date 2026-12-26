using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Win32;

// Shared by Studio and the standalone Windows helper. No account data is stored.
internal static class ConnectCore
{
    const string Run = @"Software\Microsoft\Windows\CurrentVersion\Run";
    const string Settings = @"Software\PicoStudio\Connect";
    const string Item = "PICOConnect";
    const string Hidden = " --openAsHidden";
    static string Command
    {
        get
        {
            using (var process = Process.GetCurrentProcess())
            {
                var module = process.MainModule;
                if (module == null) throw new InvalidOperationException("无法确定启动程序位置。");
                return "\"" + module.FileName + "\" --connect-ready";
            }
        }
    }

    static string Read(string path, string name)
    {
        using (var key = Registry.CurrentUser.OpenSubKey(path))
            return key == null ? "" : Convert.ToString(key.GetValue(name)) ?? "";
    }

    public static bool Managed { get { return Read(Run, Item) == Command; } }
    public static string Client
    {
        get
        {
            var value = Read(Run, Item);
            if (value == Command) value = Read(Settings, "Original");
            if (!value.EndsWith(Hidden, StringComparison.OrdinalIgnoreCase)) return "";
            var path = value.Substring(0, value.Length - Hidden.Length).Trim().Trim('"');
            if (!Path.IsPathRooted(path) || !File.Exists(path)) return "";
            var file = Path.GetFileNameWithoutExtension(path);
            return file == "PICO Connect TMP" || file == "PICO Connect" ? path : "";
        }
    }

    public static void Configure(bool enable)
    {
        using (var key = Registry.CurrentUser.OpenSubKey(Run, true))
        {
            if (key == null) throw new InvalidOperationException("请先在官方互联启用开机启动。");
            string current = Read(Run, Item);
            if (enable == (current == Command)) return;
            if (enable)
            {
                if (Client == "" || Command.Length > 260)
                    throw new InvalidOperationException("请先在官方互联启用开机启动，并检查安装路径。");
                using (var settings = Registry.CurrentUser.CreateSubKey(Settings))
                    settings.SetValue("Original", current);
                if (Read(Run, Item) != current) throw new InvalidOperationException("启动项已变化，请刷新。");
                key.SetValue(Item, Command);
            }
            else
            {
                var original = Read(Settings, "Original");
                if (original == "" || Read(Run, Item) != Command)
                    throw new InvalidOperationException("原启动项无法确认，请从官方互联重新设置。");
                key.SetValue(Item, original);
            }
        }
    }

    static async Task<bool> Reachable(HttpClient client, string host)
    {
        try
        {
            using (var request = new HttpRequestMessage(HttpMethod.Get, "https://" + host + "/"))
            using (var reply = await client.SendAsync(request, HttpCompletionOption.ResponseHeadersRead).ConfigureAwait(false))
            {
                // The configuration service has no index page and returns 404.
                return reply.IsSuccessStatusCode || reply.StatusCode == System.Net.HttpStatusCode.NotFound;
            }
        }
        catch (HttpRequestException) { return false; }
        catch (OperationCanceledException) { return false; }
    }

    public static async Task<bool> Ready()
    {
        using (var client = new HttpClient(new HttpClientHandler { AllowAutoRedirect = false, UseCookies = false }))
        {
            client.Timeout = TimeSpan.FromSeconds(5);
            var checks = await Task.WhenAll(Reachable(client, "pico-streaming-sso.picoxr.com"),
                Reachable(client, "pico-setting-cn.picovr.com")).ConfigureAwait(false);
            return checks.All(ok => ok);
        }
    }

    public static DateTime Started(string path)
    {
        var first = DateTime.MaxValue;
        if (String.IsNullOrEmpty(path)) return first;
        foreach (var process in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(path)))
        using (process)
        {
            try
            {
                var module = process.MainModule;
                if (module != null && String.Equals(module.FileName, path, StringComparison.OrdinalIgnoreCase)
                    && process.StartTime < first) first = process.StartTime;
            }
            catch (InvalidOperationException) { }
            catch (System.ComponentModel.Win32Exception) { }
        }
        return first;
    }

    public static void Launch(string path, bool show)
    {
        using (var gate = new Mutex(false, @"Local\PicoStudio.Connect.Launch"))
        {
            try { if (!gate.WaitOne(0)) return; }
            catch (AbandonedMutexException) { }
            try
            {
                if (!show && Started(path) != DateTime.MaxValue) return;
                using (Process.Start(new ProcessStartInfo(path, show ? "" : Hidden.Trim())
                    { UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(path) })) { }
            }
            finally { gate.ReleaseMutex(); }
        }
    }

    public static async Task WaitForNetwork()
    {
        var clock = Stopwatch.StartNew();
        int consecutive = 0;
        while (Managed && clock.Elapsed < TimeSpan.FromMinutes(10))
        {
            string path = Client;
            if (path == "" || Started(path) != DateTime.MaxValue) return;
            consecutive = await Ready().ConfigureAwait(false) ? consecutive + 1 : 0;
            if (consecutive >= 2 && clock.Elapsed >= TimeSpan.FromSeconds(8))
            {
                if (Managed && Client == path) Launch(path, false);
                return;
            }
            await Task.Delay(clock.Elapsed.TotalSeconds < 60 ? 4000 : 15000).ConfigureAwait(false);
        }
    }

    public static string Parse(string line, string previous)
    {
        if (line.Contains("app version: ")) return "unknown";
        if (line.Contains("get user profile failed:") && line.Contains("self signed certificate")) return "certificate";
        if (line.Contains("\"user_is_login\": true")) return "signed";
        if (line.Contains("fail to get token")) return "login";
        if (line.Contains("show_login_popup") || line.Contains("\"user_is_login\": false"))
            return previous == "certificate" ? previous : "login";
        return previous;
    }

    static readonly object LogLock = new object();
    static DateTime session, lastWrite;
    static string account = "unknown";
    public static string Account(string path)
    {
        DateTime started = Started(path);
        if (started == DateTime.MaxValue) return "off";
        var folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
            Path.GetFileNameWithoutExtension(path), "logs");
        lock (LogLock)
        {
            try
            {
                var current = new FileInfo(Path.Combine(folder, "pico_connect.log"));
                if (!current.Exists || current.LastWriteTime < started) return "unknown";
                if (session == started && current.LastWriteTimeUtc == lastWrite) return account;
                string result = session == started ? account : "unknown";
                var files = new DirectoryInfo(folder).GetFiles("pico_connect*.log")
                    .Where(f => !f.Name.Contains("sdk") && f.LastWriteTime >= started)
                    .OrderByDescending(f => f.LastWriteTimeUtc);
                foreach (var file in files)
                {
                    bool start = false;
                    string found = "unknown";
                    using (var input = new FileStream(file.FullName, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                    using (var reader = new StreamReader(input))
                    {
                        while (!reader.EndOfStream)
                        {
                            string line = reader.ReadLine() ?? "";
                            if (line.Contains("app version: ")) start = true;
                            found = Parse(line, found);
                        }
                    }
                    if (start || found != "unknown") { result = found; break; }
                    if (session == started) break;
                }
                session = started;
                lastWrite = current.LastWriteTimeUtc;
                account = result;
                return result;
            }
            catch (IOException) { return "unknown"; }
            catch (UnauthorizedAccessException) { return "unknown"; }
        }
    }
}
