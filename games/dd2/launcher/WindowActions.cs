using DD2CoopLauncher;
using Riftkeeper;
using System.Text.Json;
using System.Globalization;
namespace PicoTogether;
partial class Window {
 void RoomChanged(LobbySnapshot snapshot){
  if(!snapshot.InLobby){
    if(InRoom){lobby=snapshot;pending=false;ShowPage("home");Info("已离开房间。");}return;
  }
  if((!pending && !InRoom) || snapshot.Mode!=LobbyMode.Story || (expected!=0 && snapshot.LobbyId!=expected)){
    ctrl.Leave();pending=false;Info("房间与请求不符，已取消。");return;
  }
  lobby=snapshot;pending=false;
  if(!busy&&!everRan)ShowPage("room");
 }
 void BeginRoom(){
   pending=true;deadline=clock.ElapsedMilliseconds+18000;Buttons();Info("正在连接房间…");
 }
 void RequireProfile(bool coop){
    if(current==null)throw new InvalidOperationException();
    var old=current.Id;RefreshCurrent();
    if(current?.Id!=old || (coop && (!Eligible || !ctrl.SteamReady || ctrl.SelfSteamId==0)))throw new InvalidOperationException();
    if(current.SteamId.HasValue && ctrl.SelfSteamId!=0 && current.SteamId.Value!=ctrl.SelfSteamId)throw new InvalidOperationException("account mismatch");
    Program.Remember(current.Name);
 }
 void EnableCoop(){
   var state=CoopToggle.Detect(paths!,payload!);
   if(state==CoopModState.Disabled){
     var result=CoopToggle.SetEnabled(paths!,true,payload!);
     if(!result.Ok)throw new InvalidOperationException("coop switch failed");
   }
   if(CoopToggle.Detect(paths!,payload!)!=CoopModState.Enabled)throw new InvalidOperationException("coop files");
   var report=IntegrityChecker.Run(paths!,IntegrityChecker.LoadManifest(paths!.ManifestPath));
   ctrl.SetLocalBuild(ModVersion.ResolveLocal(paths!,report));
 }
 static bool IsCode(string code,out ulong id)=>ulong.TryParse(code.Trim(),NumberStyles.None,CultureInfo.InvariantCulture,out id)&&id>0;
 async Task Execute(int action){
   if(busy||pending||everRan||Program.Game||test||preview||!initialized)return;
   busy=true;Buttons();Info("");
   try{
     if(action==3){ShowPage(page=="home"?"manage":page=="new"?"host":page is "newchar" or "import"?"manage":"home");return;}
     if(page=="home"){
       if(chars.Items.Count==0){ShowPage("manage");return;}
       bool solo=!Eligible||action==2;
       RequireProfile(!solo);
       if(solo){
        Info("正在启动游戏…");saves!.Select(current!.Id);
        await ProfileLauncher.LaunchSingleplayer(paths!.Dd2Root,current.Id);
        Info("游戏已启动。");return;
       }
       if(action==0){LoadCampaigns();ShowPage("host");}else ShowPage("join");
       return;
     }
     if(page=="manage"){
       if(action==0){ShowPage("newchar");return;}
       if(!ready){Info("请先登录 Steam。");return;}
       import=SteamDiscovery.FindSaveFolder(paths!.Dd2Root,OwnerId);slots.Items.Clear();
       if(import!=null)foreach(var slot in import.Slots)if(slot.HasMainPawn==true)slots.Items.Add(new Slot(slot.Number,slot.Name));
       if(slots.Items.Count==0){Info("未找到已创建主随从的存档。");return;}
       if(slots.Items.Count==1)slots.SelectedIndex=0;ShowPage("import");return;
     }
     if(page=="newchar" || page=="import"){
       if(!ready){Info("请先登录 Steam。");return;}
       var name=page=="newchar"?input.Text.Trim():(slots.SelectedItem as Slot)?.Label;
       if(string.IsNullOrWhiteSpace(name)||saves!.List().Any(x=>x.Name==name)){Info("请选择存档，或使用未占用的名称。");return;}
       SaveProfile p=page=="newchar"?saves.CreateCharacter(name,ctrl.SelfSteamId):saves.Import(import!.DirectoryPath,name,((Slot)slots.SelectedItem!).Id,ctrl.SelfSteamId,true);
       saves.Select(p.Id);Program.Remember(p.Name);Reload();ShowPage("home");return;
     }
     if(page=="room"&&action==2){ctrl.Leave();BeginRoom();return;}
     if(page=="room"&&action==1){if(InRoom && IsHost){Clipboard.SetText(lobby.LobbyId.ToString());Info("房间码已复制。");}return;}
     RequireProfile(true);
     if(page=="new"){
       string name=input.Text.Trim();
       if(name.Length==0 || campaign.Items.OfType<Campaign>().Any(c=>c.Label==name)){Info("请输入未使用的战役名称。");return;}
       if(!string.IsNullOrEmpty(current!.CampaignSourceRequirement)){Info("请先在旅店休息并保存。");return;}
       var e=saves!.CreateOwnedCampaign(current.Id,OwnerId,4,name);var id=e.GetProperty("Id").GetString()!;
       LoadCampaigns();campaign.SelectedItem=campaign.Items.OfType<Campaign>().Single(c=>c.Id==id);ShowPage("host");return;
     }
     if(page=="host"){
        if(action==1||campaign.Items.Count==0){ShowPage("new");return;}
        if(campaign.SelectedItem is not Campaign c||c.Blocked||InRoom){Info("请先选择可用战役。");return;}
        EnableCoop();expected=0;BeginRoom();ctrl.Host(false,null,c.Label,LobbyMode.Story,null);return;
     }
     if(page=="join"){
        if(!IsCode(input.Text,out var id)){Info("请输入完整的数字房间码。");return;}
        if(InRoom)return;
        EnableCoop();expected=id;BeginRoom();ctrl.Join(id,LobbyMode.Story);return;
     }
     if(page=="room" && InRoom && action==0){
       if(!lobby.Members.Any(x=>x.IsSelf)||!lobby.Members.Any(x=>!x.IsSelf)){Info("请等好友加入。");return;}
       Info("正在准备战役…");
       if(IsHost){
        if(campaign.SelectedItem is not Campaign c || c.Blocked || !string.IsNullOrEmpty(saves!.CampaignRecoveryBlock(c.Id)))throw new InvalidOperationException();
        ctrl.UpdateHostedLobby(c.Label,true);
        var result=await ctrl.RunSelectedCampaignHostAsync(paths!,current!.Id,c.Id,current.Name,payload);
        if(!result.RoutingRestored)throw new InvalidOperationException("campaign recovery");
       }else{
        var result=await ctrl.RunSelectedCampaignGuestAsync(paths!,current!.Id,current.Name,payload);
        if(!result.RoutingRestored)throw new InvalidOperationException("campaign recovery");
       }
       if(InRoom)ShowPage("room");else ShowPage("home");
     }
   }catch(Exception e){pending=false;Problem(e);}
   finally{busy=false;Buttons();}
 }
 public static int Preview(string path){
    using var w=new Window(null,null,true,true,true);
    w.CreateControl();w.initialized=w.ready=true;
    w.current=new SaveProfile{Id="fixture",Name="旅行者",State=SaveProfile.Ready,HasMainPawn=false};
    w.chars.Items.Add(new Choice("fixture","旅行者"));w.chars.SelectedIndex=0;w.ShowPage("home");
    void Capture(string variant){
       if(Environment.GetEnvironmentVariable("PICO_TOGETHER_PREVIEW")!="1")return;
       using var img=new Bitmap(w.ClientSize.Width,w.ClientSize.Height);
       w.Show();w.PerformLayout();
       using var full=new Bitmap(w.Width,w.Height);
       w.DrawToBitmap(full,new Rectangle(Point.Empty,full.Size));
       var pos=w.PointToScreen(Point.Empty);var src=new Rectangle(pos.X-w.Left,pos.Y-w.Top,img.Width,img.Height);
       using(var g=Graphics.FromImage(img))g.DrawImage(full,new Rectangle(Point.Empty,img.Size),src,GraphicsUnit.Pixel);
       img.Save(Path.Combine(Program.Root,"preview-"+variant+".png"),System.Drawing.Imaging.ImageFormat.Png);
    }
    w.Info("Steam 已连接");Capture("progress");
    if(w.main.Text!="继续游戏"||!w.main.Enabled)throw new Exception("missing pawn");
    w.current.HasMainPawn=true;w.ShowPage("home");
    w.Info("Steam 已连接");Capture("coop");
    if(w.main.Text!="我来开房"||w.alt.Text!="加入好友")throw new Exception("host");
    foreach(var mode in new[]{"home","host","join","manage","new","import","newchar"})w.ShowPage(mode);
    if(IsCode("123x",out _)||IsCode("0",out _)||!IsCode(" 1234 ",out _))throw new Exception("code");
    w.pending=true;w.Buttons();if(w.main.Enabled)throw new Exception("busy");
    var snap=new LobbySnapshot{LobbyId=12345678912345UL,Mode=LobbyMode.Story,MySlot=0};
    snap.Members.Add(new LobbyMemberInfo{IsHost=true,IsSelf=true});w.RoomChanged(snap);
    if(w.page!="room"||w.main.Enabled || w.input.Text!="12345678912345")throw new Exception("private host alone");
    snap.Members.Add(new LobbyMemberInfo{IsSelf=false,IsHost=false});w.RoomChanged(snap);
    if(!w.main.Enabled || w.main.Text!="开始战役")throw new Exception("host ready");
    Capture("room");
    snap.Members[0].IsSelf=false;snap.Members[1].IsSelf=true;snap.MySlot=1;w.RoomChanged(snap);
    if(!w.main.Enabled||w.main.Text!="进入战役")throw new Exception("guest ready");
    w.RoomChanged(new LobbySnapshot());if(w.page!="home"||w.InRoom)throw new Exception("leave");
    Program.Note("PASS character, host, guest, import, private lobby action guards");return 0;
 }
}
