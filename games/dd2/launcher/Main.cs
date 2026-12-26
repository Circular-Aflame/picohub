using System.Diagnostics;
using System.Reflection;
using System.Runtime.Loader;
using System.Text.Json;
using System.Text.Json.Nodes;
using DD2CoopLauncher;
using Riftkeeper;
using System.Globalization;
using System.Security.Cryptography;

namespace PicoTogether;

internal static class Program {
 internal static string Bin=Directory.Exists(Path.Combine(AppContext.BaseDirectory,"Launcher"))?Path.Combine(AppContext.BaseDirectory,"Launcher"):AppContext.BaseDirectory.TrimEnd('\\');
 internal static string Root=Path.GetDirectoryName(Bin)!;
 internal static string Pref=>Path.Combine(Root,"QuickVR.local.json");
 internal static string Audit=>Path.Combine(Root,"QuickVR.health.txt");
 internal static bool checking;
 internal static void Note(string s){
    try{File.AppendAllText(Audit,DateTime.Now.ToString("HH:mm:ss")+" "+s+Environment.NewLine);}catch{}
 }
 internal static bool Game=>Process.GetProcessesByName("DD2").Length>0;
 internal static bool Legacy=>Process.GetProcessesByName("DD2gether").Length>0;
 static void LoadCore(){
    var deps=new Dictionary<string,string>{
     ["DD2CoopLauncher.Core"]="BB2D35457B82BEE9524ED9BA2B8962B6B6E62C74C094189698B0B39579025AD7",
     ["Riftkeeper.Core"]="E53A327A3797F5D17135C8CEE7D197367771708F292B5D4BB81D8DA467D353DD",
     ["Steamworks.NET"]="32806BCB74749881A1D08192224DBBA8522954D45A4C960D32BAB1551FB22EC2",
     ["steam_api64"]="1ADD7F151FA644870A735AE86E68D1F019F296130D8E7C0A7ED3ECC7482DCCBC"
    };
    foreach(var kv in deps){
     var file=Path.Combine(Bin,kv.Key+".dll");
     if((File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0 || Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(file)))!=kv.Value)
         throw new InvalidOperationException("组件版本不匹配");
    }
    AssemblyLoadContext.Default.Resolving+=(ctx,a)=>a.Name is "DD2CoopLauncher.Core" or "Riftkeeper.Core" or "Steamworks.NET" ?
     ctx.LoadFromAssemblyPath(Path.Combine(Bin,a.Name+".dll")) : null;
 }
 internal static void Remember(string name){
    var old=File.Exists(Pref)?JsonNode.Parse(File.ReadAllText(Pref))!.AsObject():new JsonObject();
    if(old["character"]?.GetValue<string>()==name)return;
    old["character"]=name;
    string tmp=Pref+"."+Guid.NewGuid().ToString("N")+".tmp";
    try{File.WriteAllText(tmp,old.ToJsonString());File.Move(tmp,Pref,true);}
    finally{if(File.Exists(tmp))File.Delete(tmp);}
 }
 internal static string Preferred(){
    return File.Exists(Pref)?JsonNode.Parse(File.ReadAllText(Pref))?["character"]?.GetValue<string>()??"":"";
 }
 static void Hint(string text){
    if(!checking)MessageBox.Show(text,"龙之信条 2 · 联机",MessageBoxButtons.OK,MessageBoxIcon.Information);
 }
 static int Open(bool flat){
    using var gate=new Mutex(false,@"Local\PicoTogether.Entry");
    try{if(!gate.WaitOne(0)){Hint("中文启动器已打开。");return 2;}}catch(AbandonedMutexException){}
    try{
     if(Game||Legacy){Hint("请先退出正在运行的龙之信条 2 和联机会话。");return 2;}
     if(Directory.Exists(Path.Combine(Root,"Hold"))){Hint("上一次会话还在还原。若等待后仍未完成，请使用还原入口。");return 2;}
     if(!flat && (Process.GetProcessesByName("vrserver").Any()||Process.GetProcessesByName("vrmonitor").Any())){Hint("请先退出 SteamVR，使用 PICO 互联。");return 2;}
     if(!Process.GetProcessesByName("steam").Any()){
       string? steam=Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamExe",null) as string;
       if(string.IsNullOrEmpty(steam)||!Path.IsPathFullyQualified(steam)||!Path.GetFileName(steam).Equals("steam.exe",StringComparison.OrdinalIgnoreCase))
           steam=null;
       if(File.Exists(steam))Process.Start(new ProcessStartInfo(steam,"-silent"){UseShellExecute=false,CreateNoWindow=true});
       for(int i=0;i<35&&!Process.GetProcessesByName("steam").Any();i++)Thread.Sleep(200);
       if(!Process.GetProcessesByName("steam").Any()){Hint("请先登录 Steam。");return 2;}
     }
     var ps=new ProcessStartInfo("pwsh.exe"){WorkingDirectory=Root,UseShellExecute=false,CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden,RedirectStandardOutput=true,RedirectStandardError=true};
     foreach(var arg in new[]{"-NoLogo","-NonInteractive","-NoProfile","-File",Path.Combine(Root,"Profile.ps1"),"-Mode",checking?"VerifyClient":"Play",flat?"-Flat":"-VR","-Background"})ps.ArgumentList.Add(arg);
     using var p=Process.Start(ps)!;
     var o=p.StandardOutput.ReadToEndAsync();var e=p.StandardError.ReadToEndAsync();p.WaitForExit();
     if(p.ExitCode!=0){Note("profile guard failed "+p.ExitCode);File.WriteAllText(Path.Combine(Root,"QuickVR-errors.log"),e.Result);
        Hint(Directory.Exists(Path.Combine(Root,"Hold"))?"游戏文件还未还原。请先关闭游戏，再点还原入口。":"启动检查未通过。请确认 Steam 已登录，游戏和旧启动器已退出。");}
     return p.ExitCode;
    }finally{gate.ReleaseMutex();}
 }
 [STAThread] static int Main(string[] args){
    ApplicationConfiguration.Initialize();
    checking=args.Contains("--probe")||args.Contains("--verify")||args.Contains("--preview");
    try{
     if(args.Length==0 || args[0]=="--flat"||args[0]=="--verify")return Open(args.Contains("--flat"));
     if(args[0]!="--session" && args[0]!="--probe" && args[0]!="--preview")return 3;
     LoadCore();
     return Run(args);
    }catch(Exception e){Note("startup failure "+e.GetType().Name+" "+e.Message);Hint("无法打开联机组件，请核对安装版本。");return 5;}
 }
 [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
 static int Run(string[] args){
    if(args[0]=="--preview")return Window.Preview(Bin);
    using var json=JsonDocument.Parse(File.ReadAllText(Path.Combine(Root,"Hold","state.json")));
    var j=json.RootElement;var vr=j.GetProperty("inVR").GetBoolean();
    if(j.GetProperty("owner").GetString()!="PicoHubQuickVR"||j.GetProperty("profileKey").GetString()!=(vr?"VRProfile":"Profile")||
       j.GetProperty("guardProcess").GetInt32().ToString()!=args[1]||Game||Legacy)throw new Exception("guard mismatch");
    var guard=Process.GetProcessById(int.Parse(args[1]));
    if(!guard.ProcessName.Equals("pwsh",StringComparison.OrdinalIgnoreCase))throw new Exception("unexpected guard");
    Directory.SetCurrentDirectory(Bin);
    var paths=InstallPaths.Detect();
    if(!paths.Dd2RootValid || !Path.GetFullPath(paths.Dd2Root).Equals(j.GetProperty("gameRoot").GetString(),StringComparison.OrdinalIgnoreCase) || !Path.GetFullPath(paths.ExeDir).TrimEnd('\\').Equals(Bin,StringComparison.OrdinalIgnoreCase))throw new Exception("invalid root");
    var payload=PayloadBuilder.Load(Path.Combine(Bin,"payload"));
    if(payload==null||payload.Files.Count!=296)throw new Exception("payload");
    using var w=new Window(paths,payload,vr,checking);
    Application.Run(w);
    return w.Result;
 }
}
