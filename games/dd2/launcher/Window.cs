using DD2CoopLauncher;
using Riftkeeper;
using System.Globalization;
using System.Text.Json;
using System.Diagnostics;
using System.Drawing.Drawing2D;

namespace PicoTogether;
sealed partial class Window:Form{
 readonly InstallPaths? paths;
 readonly PayloadManifest? payload;
 readonly SaveProfiles? saves;
 readonly bool test,preview;
 readonly LauncherController ctrl=new();
 readonly System.Windows.Forms.Timer timer=new(){Interval=350};
 readonly Stopwatch clock=Stopwatch.StartNew();
 readonly Color ink=Color.FromArgb(239,238,230),dim=Color.FromArgb(179,189,197),gold=Color.FromArgb(232,200,137),surface=Color.FromArgb(39,47,58);
 readonly Label title=new(),state=new(),cap=new(),prompt=new(),message=new();
 readonly ComboBox chars=new(),campaign=new(),slots=new();
 readonly TextBox input=new();
 readonly Button main=new(),alt=new(),extra=new(),back=new();
 readonly Panel line=new(),accent=new();
 record Choice(string Id,string Label){public override string ToString()=>Label;}
 record Campaign(string Id,string Label,bool Blocked){public override string ToString()=>Label;}
 record Slot(int Id,string Label){public override string ToString()=>Label;}
 LobbySnapshot lobby=new();
 bool busy,pending,ready,started,everRan,shutdown,initialized,selecting;
 long deadline;
 string page="home",lastMsg="";
 ulong expected;
 SteamSaveLocation? import;
 bool InRoom=>lobby.InLobby;
 bool IsHost=>lobby.Members?.Any(m=>m.IsSelf && m.IsHost)==true;
 string OwnerId=>ctrl.SelfSteamId.ToString(CultureInfo.InvariantCulture);
 SaveProfile? current;
 internal int Result;
 public Window(InstallPaths? ap,PayloadManifest? pl,bool vr,bool check,bool fake=false){
   paths=ap;payload=pl;test=check;preview=fake;
   if(!fake)saves=new SaveProfiles(ap!.Dd2Root);
   AutoScaleMode=AutoScaleMode.Dpi;AutoScaleDimensions=new SizeF(96,96);
   Font=new Font("Microsoft YaHei UI",10.5f);BackColor=Color.FromArgb(21,27,35);ForeColor=ink;
   Text=vr?"龙之信条 2 · 联机 VR":"龙之信条 2 · 联机";
   StartPosition=FormStartPosition.CenterScreen;FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
   ClientSize=new Size(492,363);DoubleBuffered=true;
   if(test){ShowInTaskbar=false;StartPosition=FormStartPosition.Manual;Location=new Point(-20000,-20000);Opacity=0;}
   void Add(Control c,int x,int y,int w,int h){
    c.SetBounds(x,y,w,h);Controls.Add(c);
    if(c is Label l){l.TextAlign=ContentAlignment.MiddleLeft;l.AutoEllipsis=true;}
    if(c is ComboBox box){box.DropDownStyle=ComboBoxStyle.DropDownList;box.MaxDropDownItems=6;box.FlatStyle=FlatStyle.Flat;box.BackColor=surface;box.ForeColor=ink;box.Font=new Font(Font.FontFamily,12);}
    if(c is Button b){b.UseVisualStyleBackColor=false;b.FlatStyle=FlatStyle.Flat;b.FlatAppearance.BorderSize=0;b.BackColor=surface;b.Cursor=Cursors.Hand;b.ForeColor=ink;}
   }
   Add(accent,26,25,4,24);accent.BackColor=gold;
   Add(title,40,12,265,48);title.Text="龙之信条 2";title.Font=new Font(Font.FontFamily,17,FontStyle.Bold);
   Add(state,270,16,196,40);state.ForeColor=gold;state.TextAlign=ContentAlignment.MiddleRight;state.Text=vr?"联机 VR  ·  同帧双眼":"平面联机";state.Font=new Font(Font.FontFamily,10);
   Add(line,26,67,440,1);line.BackColor=Color.FromArgb(60,68,76);
   Add(cap,26,78,430,28);cap.ForeColor=dim;
   Add(chars,26,111,440,36);Add(campaign,26,111,440,36);Add(slots,26,111,440,36);
   Add(input,26,111,440,36);input.Font=new Font(Font.FontFamily,12);input.MaxLength=32;
   Add(prompt,26,151,440,45);prompt.ForeColor=dim;prompt.Font=new Font(Font.FontFamily,9.8f);
   Add(main,26,205,440,45);main.BackColor=gold;main.ForeColor=BackColor;main.Font=new Font(Font.FontFamily,11.5f,FontStyle.Bold);
   Add(alt,26,259,215,39);Add(extra,251,259,215,39);
   Add(back,26,310,110,32);back.Font=new Font(Font.FontFamily,9.5f);back.FlatAppearance.BorderSize=0;back.BackColor=BackColor;back.ForeColor=dim;
   Add(message,144,301,322,54);message.TextAlign=ContentAlignment.MiddleRight;message.Font=new Font(Font.FontFamily,9.25f);message.ForeColor=dim;
   main.Click+=async(_,_)=>await Execute(0);alt.Click+=async(_,_)=>await Execute(1);extra.Click+=async(_,_)=>await Execute(2);back.Click+=async(_,_)=>await Execute(3);
   chars.SelectedIndexChanged+=(_,_)=>{if(!selecting && initialized&&!preview&&!busy)Guard(()=>{RefreshCurrent();ShowPage("home");});};
   campaign.SelectedIndexChanged+=(_,_)=>{if(!selecting && page=="host")Buttons();};
   timer.Tick+=(_,_)=>Guard(Tick);
   FormClosing+=(_,e)=>{
     if(!test && (busy||Program.Game)){e.Cancel=true;Info("请先在游戏中正常退出。");return;}
     shutdown=true;timer.Stop();
   };
   FormClosed+=(_,_)=>{if(started){try{ctrl.Stop();}catch(Exception ex){Program.Note("stop "+ex.GetType().Name);}}};
   Shown+=(_,_)=>Guard(Boot);
   ShowPage("home");
 }
 void Guard(Action a){try{a();}catch(Exception ex){Problem(ex);}}
 void Problem(Exception ex){
   Program.Note("handled "+ex.GetType().Name+" "+(test?ex.Message:page));
   Info("操作未完成，请核对角色和连接状态。");
   if(test){Result=6;BeginInvoke(new Action(Close));}
 }
 void Post(Action action){if(!shutdown&&IsHandleCreated)try{BeginInvoke(new Action(()=>{if(!shutdown)Guard(action);}));}catch(InvalidOperationException){}}
 void Boot(){
   if(preview)return;
   ctrl.LobbyChanged+=l=>Post(()=>RoomChanged(l));
   ctrl.LobbyEntryRefused+=_=>Post(()=>{pending=false;Info("未能加入，请核对房间码和战役模式。");Buttons();});

   Reload();
   var report=IntegrityChecker.Run(paths!,IntegrityChecker.LoadManifest(paths!.ManifestPath));
   var version=ModVersion.ResolveLocal(paths!,report);
   ctrl.SetLocalBuild(version);
   started=ctrl.Start();
   if(!started)throw new InvalidOperationException("controller did not start");
   initialized=true;ShowPage("home");Info("正在连接 Steam…");timer.Start();
   Program.Note($"native core ready; characters={chars.Items.Count}; eligible={Eligible}; build={version.Version}; sync={version.InSync}; legacy={Program.Legacy}; coop={report.CoopState}");
 }
 void Tick(){
   if(test){
     if(ctrl.SteamReady && ctrl.SelfSteamId>0 && clock.ElapsedMilliseconds>1800){
       LoadCampaigns();
       if(current!=null && Program.Preferred().Length>0 && current.Name!=Program.Preferred())throw new Exception("unexpected selection");
       if(Program.Legacy||Program.Game||InRoom)throw new Exception("unexpected test session");
       Program.Note($"PASS native Steam, selected saved profile={current!=null}, hasPawn={current?.HasMainPawn}, campaigns={campaign.Items.Count}, no Alpha, no game or lobby");
       Close();
     }else if(clock.ElapsedMilliseconds>14000){Result=7;Program.Note("Steam timed out");Close();}
     return;
   }
   bool running=Program.Game;
   if(running&&!everRan){everRan=true;WindowState=FormWindowState.Minimized;}
   if(!running&&everRan&&!busy){
      everRan=false;
      saves!.FinishCreatedCharacters(); Reload();
      if(!InRoom)ShowPage("home");
      WindowState=FormWindowState.Normal;Info("游戏已退出，可以关闭窗口。");
   }
   if(ready!=ctrl.SteamReady){
      ready=ctrl.SteamReady;
      if(ready && !busy && !InRoom && !pending && page=="home" && !test){saves!.FinishCreatedCharacters();Reload();}
      if(!busy&&!pending&&!InRoom){if(page=="home")ShowPage("home");Info(ready?"Steam 已连接":"等待 Steam 连接");}
   }
   if(pending&&clock.ElapsedMilliseconds>deadline){pending=false;Info("暂未确认房间状态，请稍后重试。");}
   Buttons();
 }
 bool Eligible=>current!=null && !current.IsUnfinished && string.IsNullOrEmpty(current.CoopRequirement);
 void RefreshCurrent(){
   current=chars.SelectedItem is Choice p?saves!.List().Single(x=>x.Id==p.Id):null;
 }
 void Reload(){
   selecting=true;
   try{
     var prefer=(chars.SelectedItem as Choice)?.Id??saves!.SelectedId();
     var list=saves!.List().Where(x=>x.State==SaveProfile.Ready || x.IsUnfinished).ToList();
     chars.Items.Clear();
     int choice=-1;
     foreach(var p in list){
       var suffix=list.Count(x=>x.Name==p.Name)>1?"  ·  "+p.SourceSlotLabel+"  "+p.Id[..Math.Min(p.Id.Length,5)]:"";
       int i=chars.Items.Add(new Choice(p.Id,p.Name+suffix));
       if(p.Id==prefer)choice=i;
     }
     var preferred=Program.Preferred();
     if(list.Count(x=>x.Name==preferred)==1)choice=list.FindIndex(x=>x.Name==preferred);
     if(choice<0&&list.Count==1)choice=0;
     chars.SelectedIndex=choice;RefreshCurrent();
   }finally{selecting=false;}
 }
 void LoadCampaigns(){
    selecting=true;
    try{
      campaign.Items.Clear();
      foreach(JsonElement e in saves!.OwnedCampaigns(OwnerId)){
       string id=e.GetProperty("Id").GetString()!;
       var label=e.GetProperty("Name").GetString()!;
       bool blocked=!string.IsNullOrEmpty(saves.CampaignRecoveryBlock(id));
       campaign.Items.Add(new Campaign(id,label+(blocked?" · 待恢复":""),blocked));
      }
      if(campaign.Items.Count==1)campaign.SelectedIndex=0;
    }finally{selecting=false;}
 }
 void Info(string s){if(s!=lastMsg){lastMsg=message.Text=s;}}
 void Buttons(){
   bool open=!busy&&!pending&&!everRan&&initialized;
   main.Enabled=alt.Enabled=extra.Enabled=back.Enabled=open;
   chars.Enabled=campaign.Enabled=input.Enabled=slots.Enabled=open;
   if(!open)return;
   if(page=="home"){
     main.Enabled=chars.Items.Count==0||current!=null&&ready;
     if(Eligible){main.Enabled=alt.Enabled=extra.Enabled=ready;}
   }
   if(page=="host")main.Enabled=ready && (campaign.Items.Count==0 || campaign.SelectedItem is Campaign{Blocked:false});
   if(page=="join")main.Enabled=ready;
   if(page=="room"){
     main.Enabled=ready && InRoom && lobby.Members.Any(m=>m.IsSelf) && lobby.Members.Any(m=>!m.IsSelf);

   }
 }
 void ShowPage(string p){
   page=p;lastMsg=message.Text="";AcceptButton=main;
   chars.Visible=p=="home";campaign.Visible=p=="host";slots.Visible=p=="import";
   input.Visible=p=="join"||p=="new"||p=="newchar"||p=="room";input.ReadOnly=p=="room";input.Clear();
   main.Visible=true;alt.Visible=extra.Visible=false;
   back.Visible=p!="room";back.Text=p=="home"?"管理角色":"‹  返回";
   switch(p){
    case "home":
      cap.Text="当前角色";
      if(chars.Items.Count==0){prompt.Text="创建新角色，或导入已有存档。";main.Text="添加角色";back.Visible=false;break;}
      if(Eligible){
        prompt.Text="房主选择战役，好友用房间码加入。";
        main.Text="我来开房";alt.Visible=extra.Visible=true;alt.Text="加入好友";extra.Text="继续单人进度";
      }else{
        main.Text=current?.IsUnfinished==true?"继续创建角色":"继续游戏";
        prompt.Text=current==null?"请选择要使用的角色。":current.HasMainPawn==false?"先在营地创建主随从，保存后退出游戏。回来就能开房或加入好友。":"先完成角色创建并保存进度。";
      }
      break;
    case "manage":
      cap.Text="管理角色";prompt.Text="已有角色可在主页直接选择。当前角色和战役会保留。";
      main.Text="创建新角色";alt.Visible=true;alt.Text="导入已有存档";break;
    case "host":
      cap.Text="私人房间  /  选择战役";
      prompt.Text="好友使用房间码加入。续玩时请选择原来的战役。";main.Text=campaign.Items.Count==0?"新建战役":"创建私人房间";
      alt.Visible=campaign.Items.Count>0;alt.Text="新建战役";break;
    case "join":
      cap.Text="加入好友";input.PlaceholderText="输入好友的房间码";prompt.Text="请确认好友已在同一版本的剧情战役中开房。";main.Text="加入房间";break;
    case "room":
      cap.Text=IsHost?"私人房间  /  房间码":"已加入好友的房间";input.Text=lobby.LobbyId.ToString();
      prompt.Text=IsHost?$"已加入 {lobby.Members.Count} 人，好友到齐后开始。":"等待房主开始战役，然后进入游戏。";
      main.Text=IsHost?"开始战役":"进入战役";alt.Visible=IsHost;alt.Text="复制房间码";extra.Visible=true;extra.Text="离开房间";break;
    case "new":
      cap.Text="新建战役";input.PlaceholderText="战役名称";prompt.Text="使用当前角色的旅店存档建立独立战役。";main.Text="确认新建";break;
    case "newchar":
      cap.Text="创建新角色";input.PlaceholderText="角色名称";prompt.Text="新角色会保存在独立档案中。";main.Text="创建角色";break;
    case "import":
      cap.Text="选择本机 Steam 存档";prompt.Text="会创建独立角色，不替换正在使用的档案。";main.Text="确认导入";break;
   }
   Buttons();
 }
}
