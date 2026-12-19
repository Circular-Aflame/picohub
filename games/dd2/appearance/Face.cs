using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Diagnostics;
using System.Security.Cryptography;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;
using System.Threading.Tasks;

class Face:Form{
    static readonly string home=AppDomain.CurrentDomain.BaseDirectory;
    static readonly string coop=Path.GetFullPath(Path.Combine(home,".."));
    static string dd;
    static void ReadInstall(){
        string config=File.ReadAllText(Path.Combine(coop,"install.json"));
        var settings=new System.Web.Script.Serialization.JavaScriptSerializer().Deserialize<System.Collections.Generic.Dictionary<string,string>>(config);
        dd=Path.GetFullPath(Path.Combine(settings["game"],"DD2.exe"));
        if(!File.Exists(dd)||!File.Exists(Path.Combine(coop,"PlayVR.cmd")))
            throw new Exception("请在 PicoHub-DD2 安装目录运行。找不到游戏或 PlayVR.cmd。");
    }
    static string FileAt(string f){ return Path.Combine(home,f); }
    static void Verify(string file,string expected){
        using(var h=SHA256.Create())using(var input=File.OpenRead(FileAt(file)))
            if(BitConverter.ToString(h.ComputeHash(input)).Replace("-","")!=expected)throw new Exception(file+" 已变化，请先重新生成并验证预设。");
    }
    static string LoadPlan(){
        Verify("plan.txt","87B7B54CA36213C32C3F9917F68F684787C2C524F829E4B810CC17140C5C5444");
        Verify("Megumin.ini","F2E21ABD2D621D859A265FF6CDEB81DEEBAE826F46AA6756D4950CCEE5207642");
        string k=File.ReadAllText(FileAt("plan.txt"));
        if(k.Length!=1748 || k.Any(x=>"ADS EX".IndexOf(x)<0)||k.Count(x=>x==' ')!=16||k.Last()!='X')throw new Exception("预设不完整");
        return k;
    }
    [DllImport("user32.dll")]static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")]static extern uint GetWindowThreadProcessId(IntPtr hwnd,out uint proc);
    [DllImport("user32.dll")]static extern short GetAsyncKeyState(int key);
    [DllImport("user32.dll")]static extern uint MapVirtualKey(uint key,uint mode);
    [DllImport("user32.dll")]static extern void keybd_event(byte key,byte scan,uint flags,UIntPtr extra);
    [DllImport("user32.dll")]static extern bool SetProcessDPIAware();
    static bool Down(int key){return GetAsyncKeyState(key)<0;}
    static bool Target(IntPtr h,int id){
        uint p;
        return h!=IntPtr.Zero && GetForegroundWindow()==h && GetWindowThreadProcessId(h,out p)!=0 && p==id;
    }
    static bool CheckGame(out IntPtr window,out int id){
        window=IntPtr.Zero;id=0;
        try{
            var a=Process.GetProcessesByName("DD2");
            if(a.Length!=1||!File.Exists(Path.Combine(coop,@"Hold\state.json"))||!File.Exists(Path.Combine(Path.GetDirectoryName(dd),@"reframework\autorun\riftkeeper.lua")))return false;
            using(Process p=a[0]){
                if(!String.Equals(p.MainModule.FileName,dd,StringComparison.OrdinalIgnoreCase)||p.MainModule.FileVersionInfo.FileVersion!="4.2.0.0")return false;
                id=p.Id;window=p.MainWindowHandle;return Target(window,id);
            }
        }catch{return false;}
    }
    static void Send(char c,Func<bool> safe){
        byte v=(byte)(c=='X'?27:c);byte sc=(byte)MapVirtualKey(v,0);
        int ms=c=='D'||c=='A'?35:95;
        if(!safe())throw new OperationCanceledException();
        try{keybd_event(v,sc,0,UIntPtr.Zero);Thread.Sleep(ms);}
        finally{keybd_event(v,sc,2,UIntPtr.Zero);}
        Thread.Sleep(ms);
    }
    static void Execute(string steps,Func<bool> safe,Action<char> issue,Action<int> progress){
        for(int i=0;i<steps.Length;i++){
            if(!safe())throw new OperationCanceledException();
            issue(steps[i]);progress(i+1);
        }
    }
    volatile bool stop;
    volatile int done;
    bool armed,busy,held;
    Button arm,open;
    Label state;
    readonly System.Windows.Forms.Timer clock=new System.Windows.Forms.Timer();
    string plan;
    Font FontAt(float size,bool bold){return new Font("Microsoft YaHei UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);}
    Label TextAt(int x,int y,int w,int h,string title,int size,Color col,bool bold=false){
        var a=new Label{Bounds=new Rectangle(x,y,w,h),Text=title,Font=FontAt(size,bold),ForeColor=col,TextAlign=ContentAlignment.MiddleLeft};
        Controls.Add(a);return a;
    }
    Button ActionAt(int x,int y,int w,string title,Action cb,bool gold=false){
        var a=new Button{Bounds=new Rectangle(x,y,w,46),Text=title,Font=FontAt(15,true),Cursor=Cursors.Hand,FlatStyle=FlatStyle.Flat,BackColor=gold?Color.FromArgb(240,193,123):Color.FromArgb(56,49,47),ForeColor=gold?Color.FromArgb(36,26,19):Color.White};
        a.FlatAppearance.BorderSize=0;
        a.Click+=(s,e)=>{try{cb();}catch(Exception ex){state.Text=ex.Message;}};
        Controls.Add(a);return a;
    }
    [DllImport("user32.dll")]static extern bool ShowWindowAsync(IntPtr w,int cmd);
    [DllImport("user32.dll")]static extern bool IsIconic(IntPtr w);
    [DllImport("user32.dll")]static extern bool SetForegroundWindow(IntPtr w);
    void Launch(){
        if(armed)Arm();
        var live=Process.GetProcessesByName("DD2gether");
        if(live.Length>0){
            using(var inst=live[0]){
                var hwnd=inst.MainWindowHandle;
                if(hwnd==IntPtr.Zero||!String.Equals(inst.MainModule.FileName,coop+@"\Launcher\DD2gether.exe",StringComparison.OrdinalIgnoreCase)){
                    state.Text="另一个启动器正在运行，未重复启动。";return;
                }
                if(IsIconic(hwnd))ShowWindowAsync(hwnd,9);
                state.Text=SetForegroundWindow(hwnd)?"已切回 DD2gether，请继续 Megumin。":"启动器已在运行，请从任务栏切换到 DD2gether。";
            }
            return;
        }
        if(Directory.Exists(coop+@"\Hold")||Process.GetProcessesByName("DD2").Length>0){state.Text="检测到未结束的游戏或配置切换，暂不重复启动。";return;}
        Process.Start(new ProcessStartInfo(coop+@"\PlayVR.cmd"){UseShellExecute=true,WorkingDirectory=coop,WindowStyle=ProcessWindowStyle.Hidden});
        state.Text="正在启动 DD2gether。选 Save Management，新建或继续角色。";
    }
    Label native,step1,step2,step3,tip1,tip2,tip3;
    int mode=-1;
    long refreshAt=0;
    static string CMFolder(){
        string active=Path.Combine(Path.GetDirectoryName(dd),@"reframework\data\CharacterManager");
        string idle=Path.Combine(coop,@"VRProfile\reframework\data\CharacterManager");
        return Directory.Exists(idle)?idle:File.Exists(Path.Combine(coop,@"Hold\state.json"))&&File.Exists(Path.Combine(Path.GetDirectoryName(dd),@"reframework\autorun\riftkeeper.lua"))?active:"";
    }
    static int Detect(string folder){
        if(!Directory.Exists(folder))return 0;
        var path=Path.Combine(folder,"Megumin.json");
        if(!File.Exists(path))return 1;
        try{
            var size=new FileInfo(path).Length;
            if(size==0||size>8000000)return 3;
            var obj=new System.Web.Script.Serialization.JavaScriptSerializer{MaxJsonLength=8000000}.DeserializeObject(File.ReadAllText(path)) as System.Collections.Generic.Dictionary<string,object>;
            foreach(var k in new[]{"HeadFaceEditor._Context","BodyEditor._BodyEditContext","BodyEditor._PretenderContext","PartSwapper._HumanContext","BodyDetailEditor._Context"}){
                if(obj==null||!obj.ContainsKey(k))return 3;
                var block=obj[k] as System.Collections.Generic.Dictionary<string,object>;
                if(block==null||block.Count==0)return 3;
            }
            return 2;
        }catch{return 3;}
    }
    void RefreshCM(){
        int now=Detect(CMFolder());
        if(now==mode)return;
        mode=now;armed=false;
        arm.Text=mode==2?"查看直接加载步骤":"准备套用预设";
        arm.Enabled=mode!=3;
        native.Text=mode==2?"已识别 Megumin.json 的五组外观数据。进入详细编辑，按 Insert 后选 CharacterManager → Megumin → Load。":
            mode==3?"Megumin.json 暂时无法读取或数据不全。请先备份并检查文件，不要覆盖。":
            mode==1?"首次保存外观    退回能看到「完成」的页面，按 Insert → Script Generated UI → CharacterManager。\n在保存框填 Megumin，点 Save。下次进入详细编辑就能选它并点 Load。":
            "可用 F8 套用滑杆。要保存和加载外观 JSON，请先运行仓库内的 SetupAppearance.cmd 安装 Character Manager。";
        step1.Text=mode==2?"01    进入详细编辑":"01    继续创建角色";
        tip1.Text=mode==2?"选择人类女性，打开详细编辑。已有 JSON，可以跳过自动调滑杆。":"在 Save Management 新建或继续角色。选默认人类女性，打开详细编辑。";
        step2.Text=mode==2?"02    打开 CharacterManager":"02    核对默认起点";
        tip2.Text=mode==2?"按 Insert，在 Script Generated UI 下展开 CharacterManager，点 Refresh。":"身高 160、头型 17、发型 3。不同就先别运行。使用默认键鼠绑定，切换到英文输入。";
        step3.Text=mode==2?"03    直接加载外观":"03    在游戏里按 F8";
        tip3.Text=mode==2?"选中 Megumin，点 Load。检查外观后手动确认，职业和姓名仍需另选。":"点下方准备按钮，再回到最左列「身体」。按 F8 后松手，约 2 分半。按 F9 或切窗停止。";
        state.Text=mode==2?"已切换为 JSON 模式。请在游戏内加载并确认实际效果。":mode==3?"检测到异常预设，已暂停自动调节。":"工具不会识别游戏菜单，应用时请留意滑杆是否错位。";
    }
    void Arm(){
        if(!busy){
            RefreshCM();
            if(mode==3)return;
            if(mode==2){
                MessageBox.Show(this,"详细编辑 → Insert → Script Generated UI → CharacterManager → Refresh → Megumin → Load。\n如需保留当前装备，请勾选 Ignore Equipments。","直接加载外观");
                return;
            }
        }
        if(busy||armed){stop=true;armed=false;state.Text="已取消。重新应用前请还原默认外观。";arm.Text="准备套用预设";return;}
        plan=LoadPlan();armed=true;stop=false;held=Down(119);
        arm.Text="取消准备";
        state.Text="已就绪。请在 DD2 详细编辑最左列选中「身体」，核对默认值后按 F8。";
    }
    async void Tick(){
        if(busy){
            if(Down(120))stop=true;
            state.Text="正在调整外观   "+(100*done/plan.Length)+"%     ·     F9 停止，切换窗口也会停止";return;
        }
        if(DateTime.UtcNow.Ticks>refreshAt){RefreshCM();refreshAt=DateTime.UtcNow.AddSeconds(2).Ticks;}
        if(!armed)return;
        if(Down(120)){Arm();return;}
        bool now=Down(119);bool pressed=now&&!held;held=now;
        if(!pressed)return; RefreshCM();if(!armed)return;
        IntPtr h;int id;
        if(!CheckGame(out h,out id)){state.Text="未发送按键。请用本安装的 PlayVR 启动 DD2 4.2 并切到捏脸界面。";return;}
        armed=false;busy=true;done=0;arm.Text="停止调整";open.Enabled=false;
        try{
            Func<bool> safe=()=>!stop&&Target(h,id)&&!Down(120)&&!Down(16)&&!Down(17)&&!Down(18)&&!Down(1)&&!Down(2);
            await Task.Run(()=>{
                for(int i=0;i<30;i++){if(!safe())throw new OperationCanceledException();Thread.Sleep(30);}
                if(Down(119))throw new OperationCanceledException();
                Execute(plan,safe,k=>Send(k,safe),n=>done=n);
            });
            state.Text="请核对身高 162、头型 26、发型 31 和红瞳。满意后退回上一级，用下方步骤保存外观。";
        }catch(OperationCanceledException){state.Text="已停止。可能有部分滑杆改变，请重置后再试。";}
        catch(Exception e){state.Text=e.Message;}
        finally{armed=busy=false;arm.Text="准备套用预设";open.Enabled=true;}
    }
    Face(){
        Text="DD2 角色预设  ·  Megumin";
        ClientSize=new Size(960,646);BackColor=Color.FromArgb(27,24,23);
        AutoScaleMode=AutoScaleMode.None;StartPosition=FormStartPosition.CenterScreen;FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        var gold=Color.FromArgb(238,193,126);var light=Color.FromArgb(245,240,234);var soft=Color.FromArgb(207,197,187);
        var img=Image.FromFile(FileAt("Megumin-concept.png"));
        var picture=new PictureBox{Bounds=new Rectangle(24,26,492,328),SizeMode=PictureBoxSizeMode.Zoom,Image=img,Cursor=Cursors.Hand};
        picture.Click+=(s,e)=>Process.Start(new ProcessStartInfo(FileAt("Megumin-concept.png")){UseShellExecute=true});
        Controls.Add(picture);
        TextAt(24,363,492,28,"造型概念图   ·   点击放大   ·   游戏内效果待核对",14,soft);
        TextAt(544,22,394,24,"DRAGON’S DOGMA  2      /      角色预设",14,gold,true);
        TextAt(542,51,385,56,"Megumin",38,light,true);
        TextAt(544,111,390,28,"人类女性   /   162 cm   /   黑发红瞳   /   法师",16,soft);
        step1=TextAt(544,156,392,31,"01    继续创建角色",18,gold,true);
        tip1=TextAt(544,189,394,48,"在 Save Management 新建或继续角色。选默认人类女性，打开详细编辑。",15,light);
        step2=TextAt(544,246,390,31,"02    核对默认起点",18,gold,true);
        tip2=TextAt(544,278,390,51,"身高 160、头型 17、发型 3。不同就先别运行。使用默认键鼠绑定，切换到英文输入。",15,light);
        step3=TextAt(544,339,390,31,"03    在游戏里按 F8",18,gold,true);
        tip3=TextAt(544,372,390,56,"点下方准备按钮，再回到最左列「身体」。按 F8 后松手，约 2 分半。按 F9 或切窗停止。",15,light);
        TextAt(24,400,492,32,"仅自动调滑杆。职业、姓名及最终保存需在游戏内确认。",14,soft);
        open=ActionAt(24,451,190,"打开联机 VR",Launch);
        ActionAt(226,451,135,"复制名字",()=>{Clipboard.SetText("Megumin");state.Text="已复制 Megumin。";});
        ActionAt(373,451,143,"查看参数",()=>Process.Start("notepad.exe","\""+FileAt("Megumin.ini")+"\""));
        arm=ActionAt(544,451,392,"准备套用预设",Arm,true);
        state=TextAt(24,506,912,36,"预设已载入。工具不会识别游戏菜单，应用时请留意滑杆是否错位。",15,gold);
        Controls.Add(new Panel{Bounds=new Rectangle(24,548,912,1),BackColor=Color.FromArgb(87,73,63)});
        native=TextAt(24,560,715,68,"",14,light);
        ActionAt(751,570,185,"打开 JSON 目录",()=>{
            string folder=CMFolder();
            if(Directory.Exists(folder))Process.Start(new ProcessStartInfo(folder){UseShellExecute=true});
            else state.Text="找不到联机 VR 的 CharacterManager 数据目录。";
        });
        RefreshCM();
        plan=LoadPlan();
        clock.Interval=33;clock.Tick+=(s,e)=>Tick();clock.Start();
        FormClosing+=(s,e)=>{stop=true;if(busy){e.Cancel=true;state.Text="正在停止，请稍后关闭。";}};
        FormClosed+=(s,e)=>{clock.Stop();img.Dispose();};
    }
    [STAThread]static int Main(string[] args){
        SetProcessDPIAware();Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        try{
            ReadInstall();
            if(args.Length==1&&args[0]=="--self-test"){
                if(Detect(FileAt("fixtures\\missing"))!=0)throw new Exception("missing");
                if(Directory.Exists(FileAt("fixtures"))){
                    if(Detect(FileAt("fixtures\\empty"))!=1||Detect(FileAt("fixtures\\valid"))!=2||Detect(FileAt("fixtures\\broken"))!=3)throw new Exception("json mode");
                }
                string steps=LoadPlan();int count=0;
                Execute(steps,()=>true,k=>count++,p=>{});
                if(count!=1748)throw new Exception("step count");
                foreach(int limit in new int[]{0,7,1747}){
                    count=0;
                    try{Execute(steps,()=>count<limit,k=>count++,p=>{});throw new Exception("guard");}
                    catch(OperationCanceledException){if(count!=limit)throw;}
                }
                if(Target(IntPtr.Zero,0))throw new Exception("window");
                using(var f=new Face())using(var bitmap=new Bitmap(f.Width,f.Height)){
                    f.Opacity=0;f.ShowInTaskbar=false;f.StartPosition=FormStartPosition.Manual;f.Location=new Point(-30000,-30000);f.Show();f.Update();f.DrawToBitmap(bitmap,new Rectangle(Point.Empty,f.Size));bitmap.Save(FileAt("preview.png"));
                }
                File.WriteAllText(FileAt("test.log"),"PASS 1748 simulated keys, guards 0 7 1747, no-window check, form snapshot");
                return 0;
            }
            using(var single=new Mutex(false,@"Local\DD2MeguminPanel1")){
                if(!single.WaitOne(0)){MessageBox.Show("角色预设已经打开，请从任务栏切换。");return 0;}
                try{Application.Run(new Face());}finally{single.ReleaseMutex();}
            }
        }catch(Exception ex){
            if(args.Length>0)File.WriteAllText(FileAt("test.log"),ex.ToString());
            else MessageBox.Show(ex.Message);return 1;
        }
        return 0;
    }
}
