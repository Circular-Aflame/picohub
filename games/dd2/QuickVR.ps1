param([switch]$Inspect,[switch]$Preview,[switch]$Eye4K,[switch]$Flat)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,System.Windows.Forms,System.Drawing
$root=$PSScriptRoot
$pref=Join-Path $root 'QuickVR.local.json'
$preferences=if(Test-Path -LiteralPath $pref){Get-Content -LiteralPath $pref -Raw|ConvertFrom-Json -AsHashtable}else{@{}}
$render='stereo'
if($Eye4K -and $Flat){throw '只能选择一种画质入口。'}
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class QuickVrWindow {
    private delegate bool Visit(IntPtr hwnd, IntPtr state);
    [DllImport("user32.dll")] private static extern bool EnumWindows(Visit visit, IntPtr state);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] private static extern int GetWindowText(IntPtr hwnd, StringBuilder name, int length);
    [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr hwnd, int command);
    public static IntPtr Find(uint process) {
        IntPtr found=IntPtr.Zero;
        EnumWindows((window,state)=>{
            GetWindowThreadProcessId(window,out uint pid);
            if (pid!=process) return true;
            var title=new StringBuilder(128);
            GetWindowText(window,title,title.Capacity);
            if (!title.ToString().StartsWith("DD2gether",StringComparison.Ordinal)) return true;
            found=window;
            return false;
        },IntPtr.Zero);
        return found;
    }
}
'@
function Get-BackendWindow {
    $p=@(Get-Process DD2gether -ErrorAction SilentlyContinue)
    if($p.Count -ne 1 -or $p[0].Path -ne "$root\Launcher\DD2gether.exe"){throw '等待本目录的联机服务'}
    $handle=[QuickVrWindow]::Find($p[0].Id)
    if(!$handle){throw '联机服务还在启动'}
    $handle
}
function Read-Controls {
    $window=[Windows.Automation.AutomationElement]::FromHandle((Get-BackendWindow))
    $window.FindAll([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.Condition]::TrueCondition)
}
function Find-ById($items,[string]$id) {
    $found=@($items|Where-Object {$_.Current.AutomationId -ceq $id})
    if($found.Count -ne 1){throw "联机组件未就绪（$id）"}
    $found[0]
}
function Find-Control($items,$type,$name) {
    $found=@($items|Where-Object {$_.Current.ControlType.ProgrammaticName -eq "ControlType.$type" -and $_.Current.Name -ceq $name})
    if($found.Count -ne 1){throw "联机组件未就绪（$name）"}
    $found[0]
}
function Invoke-Control($item) {
    if(!$item.Current.IsEnabled){throw '当前条件未满足，请核对角色、战役或房间码。'}
    $item.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke()
}
function Set-Text($item,[string]$text) {
    $item.GetCurrentPattern([Windows.Automation.ValuePattern]::Pattern).SetValue($text)
}
function Select-Item($item) {
    $state=$item.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern)
    if(!$state.Current.IsSelected){$state.Select();Start-Sleep -Milliseconds 200}
}
function Select-Control($items,$type,$name) {
    Select-Item (Find-Control $items $type $name)
}
function Read-Choices([string]$id,[string]$select='') {
    $combo=Find-ById (Read-Controls) $id
    $expand=$combo.GetCurrentPattern([Windows.Automation.ExpandCollapsePattern]::Pattern)
    $expand.Expand()
    try{
        Start-Sleep -Milliseconds 180
        $choices=@($combo.FindAll([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.Condition]::TrueCondition)|Where-Object {
            $_.Current.ControlType -eq [Windows.Automation.ControlType]::ListItem -and $_.Current.Name
        })
        if(!$choices.Count){
            $owner=[Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ProcessIdProperty,$combo.Current.ProcessId)
            $main=Get-BackendWindow
            foreach($popup in [Windows.Automation.AutomationElement]::RootElement.FindAll([Windows.Automation.TreeScope]::Children,$owner)){
                if($popup.Current.NativeWindowHandle -eq $main.ToInt64() -or $popup.Current.IsOffscreen){continue}
                $choices+=@($popup.FindAll([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.Condition]::TrueCondition)|Where-Object {
                    $_.Current.ControlType -eq [Windows.Automation.ControlType]::ListItem -and $_.Current.Name
                })
            }
        }
        if(!$select){$choices.Current.Name;return}
        $match=@($choices|Where-Object {$_.Current.Name -ceq $select -or $_.Current.Name.StartsWith("$select · ",[StringComparison]::Ordinal)})
        if($match.Count -ne 1){throw "未能核对所选角色或战役（$select）"}
        Select-Item $match[0]
    }finally{
        if($expand.Current.ExpandCollapseState -eq [Windows.Automation.ExpandCollapseState]::Expanded){$expand.Collapse()}
    }
}
function Get-CharacterNames($items){
    if('Character Profiles & backups' -notin $items.Current.Name -or 'Create New Character' -notin $items.Current.Name){throw '未打开角色页'}
    foreach($el in $items){if($el.Current.ControlType -eq [Windows.Automation.ControlType]::ListItem -and $el.Current.Name){$el.Current.Name}}
}
function Confirm-Character($items,$name){
    $el=Find-Control $items ListItem $name
    if(!$el.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Current.IsSelected -or
       !($items.Current.Name -cmatch ('^'+[regex]::Escape($name)+' · Level [0-9]+$')) -or
       'Uses this Character Profile''s saves with co-op switched off.' -notin $items.Current.Name){throw '未确认独立角色，已暂停'}
    Find-Control $items Button Play
}
if($Inspect){
    $items=Read-Controls
    foreach($name in Get-CharacterNames $items){
        $el=Find-Control $items ListItem $name
        if($el.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Current.IsSelected){
            $null=Confirm-Character $items $name
            "Verified current independent profile $name. No invocation."
        }
    }
    return
}
if(!$Preview){
    if(Get-Process DD2 -ErrorAction SilentlyContinue){throw '游戏正在运行，不重复启动。'}
    if($preferences.stopBackgroundSilverPalace -eq $true){
        Get-Process -Name SilverPalaceClient-Win64-Shipping -ErrorAction SilentlyContinue |
            Where-Object {$_.MainWindowHandle -eq 0} | Stop-Process -Force
    }
    if(!(Get-Process DD2gether -ErrorAction SilentlyContinue)){
        $script=Join-Path $root 'Profile.ps1'
        if(!(Test-Path "$root\Launcher\DD2gether.exe")){throw '请从完整安装目录启动'}
        $profileMode=if($Flat){' -Flat'}else{" -VR -RenderMode $render"}
        if($Eye4K){$profileMode+=' -Eye4K'}
        $guard=Start-Process pwsh.exe -WindowStyle Hidden -WorkingDirectory $root -ArgumentList ('-NoProfile -File "'+$script+'" -Mode Play -Background'+$profileMode) -PassThru
        for($i=0;$i -lt 160;$i++){
            if($guard.HasExited){throw '联机环境未就绪，请运行 Check.cmd 检查安装。'}
            try{$items=Read-Controls;if('Save Management' -in $items.Current.Name){break}}catch{}
            Start-Sleep -Milliseconds 250
        }
    }
    if(!(Test-Path "$root\Hold\state.json")){throw '未找到本次环境备份'}
    $state=Get-Content "$root\Hold\state.json" -Raw|ConvertFrom-Json
    if([bool]$state.inVR -eq [bool]$Flat){throw '请先结束当前会话，再换入口。'}
    if([bool]$state.eye4K -ne [bool]$Eye4K){throw '请先关闭当前联机启动器，再切换画质入口。'}
    if(!$Flat -and $state.renderMode -ne $render){throw '请先关闭旧版联机会话，再使用同帧双眼。'}
    [void][QuickVrWindow]::ShowWindowAsync((Get-BackendWindow),7)
    Select-Control (Read-Controls) TabItem 'Save Management'
    Select-Control (Read-Controls) TabItem 'Character Profiles & backups'
    $names=@(Get-CharacterNames (Read-Controls))
}else{$names=@('示例角色')}
$form=[Windows.Forms.Form]::new()
$form.Text=if($Flat){'龙之信条 2 · 联机'}elseif($Eye4K){'龙之信条 2 · 同帧双眼 · 4K 测试'}else{'龙之信条 2 · 联机 VR · 同帧双眼'}
$form.ClientSize=[Drawing.Size]::new(520,290)
$form.StartPosition='CenterScreen';$form.FormBorderStyle='FixedDialog';$form.MaximizeBox=$false
$form.BackColor=[Drawing.Color]::FromArgb(22,28,36)
$form.ForeColor=[Drawing.Color]::White
$form.Font=[Drawing.Font]::new('Microsoft YaHei UI',12)
function Add-Box($type,$caption,$x,$y,$width,$height){
    $item=New-Object "Windows.Forms.$type"
    $item.SetBounds($x,$y,$width,$height);$item.Text=$caption
    if($type -eq 'Button'){$item.FlatStyle='Flat';$item.BackColor=[Drawing.Color]::FromArgb(44,61,79)}
    $form.Controls.Add($item);$item
}
$label=Add-Box Label '选择角色' 24 20 470 35
$list=Add-Box ComboBox '' 24 68 472 42
$list.DropDownStyle='DropDownList'
foreach($name in $names){$null=$list.Items.Add($name)}
$info=Add-Box Label '首次使用，请在存档管理里创建或导入角色。' 24 116 472 60
$go=Add-Box Button '继续单人进度' 268 174 228 56

$party=Add-Box Button '进入联机大厅' 24 174 228 56
$manage=Add-Box Button '存档管理' 24 237 472 40
$manage.FlatAppearance.BorderSize=0
$manage.ForeColor=[Drawing.Color]::LightBlue
$manage.BackColor=$form.BackColor
function Set-LaunchState([bool]$needsPawn,[bool]$canPlay){
    $party.Visible=!$needsPawn
    $party.Enabled=(!$needsPawn -and $canPlay)
    $go.Enabled=$canPlay
    $go.Text=if($needsPawn){"继续游戏 · 创建主随从"}else{"继续单人进度"}
    $go.SetBounds($(if($needsPawn){24}else{268}),174,$(if($needsPawn){472}else{228}),56)
    $go.BackColor=if($needsPawn){[Drawing.Color]::FromArgb(10,105,104)}else{[Drawing.Color]::FromArgb(44,61,79)}
    $party.BackColor=[Drawing.Color]::FromArgb(10,105,104)
    $form.AcceptButton=if($needsPawn){$go}else{$party}
}
$go.Enabled=$party.Enabled=$false
$list.add_SelectedIndexChanged({
    $go.Enabled=$party.Enabled=$false
    if($Preview){return}
    try{
        $name=[string]$list.SelectedItem
        Select-Control (Read-Controls) ListItem $name
        $items=Read-Controls
        $play=Confirm-Character $items $name
        Set-LaunchState ([bool]($items.Current.Name -match 'needs a main pawn')) $play.Current.IsEnabled

        $info.Text=if(!$play.Current.IsEnabled){"角色暂不可用，请在存档管理里核对。"}elseif(!$party.Enabled){'先到营地创建主随从并存档，再与好友联机。'}else{'房主选战役，好友输入房间码。请在大厅核对角色。'}
    }catch{$info.Text=$_.Exception.Message}
})
if(!$names.Count){$list.Enabled=$false;$go.Hide();$party.Hide();$manage.Text="创建或导入角色";$manage.SetBounds(24,174,472,56);$manage.BackColor=[Drawing.Color]::FromArgb(10,105,104);$form.AcceptButton=$manage}
elseif($Preview -or $names.Count -eq 1){$list.SelectedIndex=0}
elseif($preferences.character){$list.SelectedItem=$preferences.character}
$mainControls=@($label,$list,$info,$go,$party,$manage)
$chooseHost=Add-Box Button '我来开房' 24 20 228 44
$chooseJoin=Add-Box Button '加入好友' 268 20 228 44
$campaign=Add-Box ComboBox '' 24 80 472 38
$campaign.DropDownStyle='DropDownList'
$code=Add-Box TextBox '' 24 80 472 38
$code.PlaceholderText='输入好友的房间码'
$newName=Add-Box TextBox '' 24 128 286 38
$newName.PlaceholderText='首次开房时填写战役名称'
$newCampaign=Add-Box Button '新建战役' 324 128 172 38
$status=Add-Box Label '' 24 177 472 49
$action=Add-Box Button '' 24 230 305 50
$back=Add-Box Button '返回' 343 230 153 50
$copy=Add-Box Button '复制房间码' 24 293 228 43
$leave=Add-Box Button '退出房间' 268 293 228 43
$create=Add-Box Button '创建角色' 24 20 228 44
$import=Add-Box Button '导入角色' 268 20 228 44
$roomControls=@($chooseHost,$chooseJoin,$campaign,$code,$newName,$newCampaign,$status,$action,$back,$copy,$leave)
$saveControls=@($create,$import,$status,$back)
$roomControls+$saveControls|ForEach-Object {$_.Hide()}
$session=@{screen='home';role='';joined=$false;launchAt=$null;seenGame=$false}
function Start-Playing {
    $session.launchAt=Get-Date
    $session.seenGame=$false
    $form.WindowState=[Windows.Forms.FormWindowState]::Minimized
}
function Open-Characters {
    Select-Control (Read-Controls) TabItem 'Save Management'
    Select-Control (Read-Controls) TabItem 'Character Profiles & backups'
}
function Switch-Screen([string]$screen) {
    $session.screen=$screen
    $mainControls+$roomControls+$saveControls|ForEach-Object {$_.Hide()}
    switch($screen){
        'home' {
            $mainControls|ForEach-Object {$_.Show()}
            $name=[string]$list.SelectedItem
            Open-Characters
            $names=@(Get-CharacterNames (Read-Controls))
            $list.Items.Clear()
            foreach($choice in $names){$null=$list.Items.Add($choice)}
            $list.Enabled=$names.Count -gt 0
            $manage.Text=if($names.Count){'存档管理'}else{'创建或导入角色'}
            $manage.SetBounds(24,$(if($names.Count){237}else{174}),472,$(if($names.Count){40}else{56}))
            if($name -and $names -ccontains $name){$list.SelectedItem=$name}
            elseif($names.Count -eq 1){$list.SelectedIndex=0}
            if(!$names.Count){$go.Hide();$party.Hide();$form.AcceptButton=$manage}
        }
        'room' {
            $roomControls|ForEach-Object {$_.Show()}
            $form.AcceptButton=$action
        }
        'saves' {
            $saveControls|ForEach-Object {$_.Show()}
            $status.Text='选择创建或导入角色。完成后按返回刷新列表。'
            $form.AcceptButton=$back
        }
    }
    $height=if($screen -eq 'room'){357}else{290}
    $form.ClientSize=[Drawing.Size]::new(520,$height)
}
function Update-Room {
    $items=Read-Controls
    $session.joined='Leave' -in $items.Current.Name
    $copy.Visible=$leave.Visible=$session.joined
    $back.Enabled=$chooseHost.Enabled=$chooseJoin.Enabled=!$session.joined
    $campaign.Visible=$newName.Visible=$newCampaign.Visible=$session.role -eq 'host' -and !$session.joined
    $code.Visible=$session.role -eq 'join' -and !$session.joined
    if(!$session.joined){
        $action.Text=if($session.role -eq 'host'){'创建私人房间'}else{'加入房间'}
        $action.Enabled=$true
        return
    }
    $launch=@($items|Where-Object {$_.Current.AutomationId -ceq 'LaunchCampaignButton' -and $_.Current.IsEnabled})
    $start=@($items|Where-Object {$_.Current.ControlType.ProgrammaticName -eq 'ControlType.Button' -and $_.Current.Name -ieq 'Start hosting' -and $_.Current.IsEnabled})
    $action.Enabled=$launch.Count -eq 1 -or $start.Count -eq 1
    $action.Text=if($launch.Count -eq 1){'开始游戏'}elseif($start.Count -eq 1){'启动房主会话'}else{'准备战役中'}
}
function Select-Role([string]$role){
    Select-Control (Read-Controls) TabItem Play
    $selector=if($role -eq 'host'){'HostModeButton'}else{'JoinModeButton'}
    Select-Item (Find-ById (Read-Controls) $selector)
    $session.role=$role
    $status.Text=if($role -eq 'host'){'选择已有战役，或为第一次联机新建一个。'}else{'请输入房间码。'}
    if($role -eq 'host'){
        $old=[string]$campaign.SelectedItem
        $campaign.Items.Clear()
        foreach($name in Read-Choices 'CampaignSelector'){$null=$campaign.Items.Add($name)}
        if($old -and $campaign.Items.Contains($old)){$campaign.SelectedItem=$old}
        elseif($campaign.Items.Count -eq 1){$campaign.SelectedIndex=0}
    }
    Update-Room
}
$chooseHost.add_Click({try{Select-Role host}catch{$status.Text=$_.Exception.Message}})
$chooseJoin.add_Click({try{Select-Role join}catch{$status.Text=$_.Exception.Message}})
$back.add_Click({try{Switch-Screen home}catch{$status.Text=$_.Exception.Message}})
$newCampaign.add_Click({
    try{
        $name=$newName.Text.Trim()
        if(!$name){throw '请输入战役名称。'}
        Select-Control (Read-Controls) TabItem 'Save Management'
        Select-Control (Read-Controls) TabItem 'Campaigns'
        $items=Read-Controls
        if('NewCampaignNameBox' -notin $items.Current.AutomationId){
            Invoke-Control (Find-Control $items Button 'Create a campaign')
            Start-Sleep -Milliseconds 250
        }
        Read-Choices 'CampaignSourceSelector' ([string]$list.SelectedItem)
        Set-Text (Find-ById (Read-Controls) 'NewCampaignNameBox') $name
        Invoke-Control (Find-ById (Read-Controls) 'CreateCampaignButton')
        Start-Sleep -Milliseconds 600
        Select-Role host
        if($campaign.Items.Contains($name)){$campaign.SelectedItem=$name;$newName.Clear()}
    }catch{$status.Text=$_.Exception.Message}
})
$action.add_Click({
    try{
        if(Get-Process DD2 -ErrorAction SilentlyContinue){throw '游戏正在运行。'}
        $items=Read-Controls
        if($session.joined){
            $launch=@($items|Where-Object {$_.Current.AutomationId -ceq 'LaunchCampaignButton' -and $_.Current.IsEnabled})
            if($launch.Count -eq 1){Invoke-Control $launch[0];Start-Playing;return}
            Invoke-Control (Find-Control $items Button 'Start hosting')
        }else{
            Read-Choices 'CharacterSelector' ([string]$list.SelectedItem)
            if($session.role -eq 'host'){
                if(!$campaign.SelectedItem){throw '先选择一个战役。'}
                Read-Choices 'CampaignSelector' ([string]$campaign.SelectedItem)
                $items=Read-Controls
                $privacy=(Find-Control $items CheckBox 'List this lobby publicly').GetCurrentPattern([Windows.Automation.TogglePattern]::Pattern)
                if($privacy.Current.ToggleState -ne [Windows.Automation.ToggleState]::Off){$privacy.Toggle()}
                Invoke-Control (Find-ById (Read-Controls) 'HostLobbyButton')
            }else{
                if(!$code.Text.Trim()){throw '请输入房间码。'}
                Set-Text (Find-ById (Read-Controls) 'JoinLobbyCode') $code.Text.Trim()
                Invoke-Control (Find-Control (Read-Controls) Button 'Join lobby')
            }
        }
        $status.Text='正在准备联机…'
    }catch{$status.Text=$_.Exception.Message}
})
$copy.add_Click({
    try{Invoke-Control (Find-Control (Read-Controls) Button 'Copy ID');$status.Text='已复制房间码。'}
    catch{$status.Text=$_.Exception.Message}
})
$leave.add_Click({
    try{Invoke-Control (Find-Control (Read-Controls) Button 'Leave');$status.Text='已退出房间。'}
    catch{$status.Text=$_.Exception.Message}
})
$create.add_Click({
    try{Open-Characters;Invoke-Control (Find-Control (Read-Controls) Button 'Create New Character');Start-Playing}
    catch{$status.Text=$_.Exception.Message}
})
$import.add_Click({
    try{Open-Characters;Invoke-Control (Find-ById (Read-Controls) 'AddProfileButton');$status.Text='导入结束后，按返回刷新角色列表。'}
    catch{$status.Text=$_.Exception.Message}
})
$timer=[Windows.Forms.Timer]::new()
$timer.Interval=650
$timer.add_Tick({
    if(!$session.launchAt -and $session.screen -eq 'room' -and (Get-Process DD2 -ErrorAction SilentlyContinue)){
        Start-Playing
        $session.seenGame=$true
        return
    }
    if($session.launchAt){
        if(Get-Process DD2 -ErrorAction SilentlyContinue){$session.seenGame=$true;return}
        if(!$session.seenGame -and ((Get-Date)-$session.launchAt).TotalSeconds -lt 20){return}
        $session.launchAt=$null
        $form.WindowState=[Windows.Forms.FormWindowState]::Normal
        $message=if($session.seenGame){'游戏已退出。关闭简化启动器即可还原原游戏文件。'}else{'未检测到游戏窗口，请核对 Steam 登录和联机状态。'}
        $info.Text=$status.Text=$message
    }
    if($session.screen -eq 'room'){try{Update-Room}catch{$status.Text=$_.Exception.Message}}
})
$form.add_FormClosing({
    param($sender,$eventArgs)
    if(Get-Process DD2 -ErrorAction SilentlyContinue){
        $eventArgs.Cancel=$true
        $info.Text=$status.Text='游戏正在运行，请先退出游戏。'
    }
})
function Open-Role($coop){
    try{
        if($Preview -or (Get-Process DD2 -ErrorAction SilentlyContinue)){return}
        if(!(Test-Path "$root\Hold\state.json")){throw '联机环境已关闭，请重新启动。'}
        $name=[string]$list.SelectedItem
        $items=Read-Controls
        $play=Confirm-Character $items $name
        if(!$play.Current.IsEnabled){throw '角色暂不可用'}
        $preferences.character=$name
        $preferences|ConvertTo-Json|Set-Content $pref -Encoding utf8
        if($coop){
            if($items.Current.Name -match 'needs a main pawn'){throw '需要主随从'}
            Switch-Screen room
            Select-Role host
        }else{Invoke-Control $play;Start-Playing}
    }catch{$info.Text=$status.Text=$_.Exception.Message}
}
$go.add_Click({Open-Role $false})
$party.add_Click({Open-Role $true})
$manage.add_Click({try{Open-Characters;Switch-Screen saves}catch{$info.Text=$_.Exception.Message}})

if($Preview){
    $form.CreateControl()
    Set-LaunchState $true $true
    if($party.Enabled -or $form.AcceptButton -ne $go -or $go.Width -ne 472){throw '建角状态错误'}
    Set-LaunchState $false $true
    if(!$party.Enabled -or $form.AcceptButton -ne $party -or $go.Left -le $party.Right){throw '大厅状态错误'}
    Switch-Screen room
    if($session.screen -ne 'room' -or $form.AcceptButton -ne $action){throw '中文联机页状态错误'}
    $form.Dispose();'Preview OK';return
}
try{
    $timer.Start()
    [void]$form.ShowDialog()
}finally{
    $timer.Dispose()
    if(!(Get-Process DD2 -ErrorAction SilentlyContinue)){
        try{
            $native=[Windows.Automation.AutomationElement]::FromHandle((Get-BackendWindow))
            $native.GetCurrentPattern([Windows.Automation.WindowPattern]::Pattern).Close()
        }catch{}
    }
}
