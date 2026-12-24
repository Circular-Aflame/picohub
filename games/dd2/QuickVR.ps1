param([switch]$Inspect,[switch]$Preview,[switch]$Eye4K)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,System.Windows.Forms,System.Drawing
$root=$PSScriptRoot
$pref=Join-Path $root 'QuickVR.local.json'
function Read-Controls {
    $p=@(Get-Process DD2gether -ErrorAction SilentlyContinue)
    if($p.Count -ne 1 -or $p[0].Path -ne "$root\Launcher\DD2gether.exe" -or !$p[0].MainWindowHandle){throw '等待本目录的 DD2gether 窗口'}
    $window=[Windows.Automation.AutomationElement]::FromHandle($p[0].MainWindowHandle)
    $window.FindAll([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.Condition]::TrueCondition)
}
function Find-Control($items,$type,$name) {
    $found=@($items|Where-Object {$_.Current.ControlType.ProgrammaticName -eq "ControlType.$type" -and $_.Current.Name -ceq $name})
    if($found.Count -ne 1){throw "无法唯一识别 $name，请在原启动器中选择"}
    $found[0]
}
function Select-Control($items,$type,$name) {
    $item=Find-Control $items $type $name
    $pat=$item.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern)
    if(!$pat.Current.IsSelected){$pat.Select();Start-Sleep -Milliseconds 250}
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
    if(!(Get-Process DD2gether -ErrorAction SilentlyContinue)){
        $script=Join-Path $root 'Profile.ps1'
        if(!(Test-Path "$root\Launcher\DD2gether.exe")){throw '请从完整安装目录启动'}
        $quality=if($Eye4K){" -Eye4K"}else{""}
        $guard=Start-Process pwsh.exe -WindowStyle Hidden -WorkingDirectory $root -ArgumentList ('-NoProfile -File "'+$script+'" -Mode Play -VR -Stereo'+$quality) -PassThru
        for($i=0;$i -lt 160;$i++){
            if($guard.HasExited){throw '联机环境未就绪，请用 PlayVR.cmd 查看检查结果'}
            try{$items=Read-Controls;if('Save Management' -in $items.Current.Name){break}}catch{}
            Start-Sleep -Milliseconds 250
        }
    }
    if(!(Test-Path "$root\Hold\state.json")){throw '未找到本次环境备份'}
    $state=Get-Content "$root\Hold\state.json" -Raw|ConvertFrom-Json
    if($state.inVR -ne $true){throw '当前不是联机 VR 环境'}
    if([bool]$state.eye4K -ne [bool]$Eye4K){throw '请先关闭当前联机启动器，再切换画质入口。'}
    Select-Control (Read-Controls) TabItem 'Save Management'
    Select-Control (Read-Controls) TabItem 'Character Profiles & backups'
    $names=@(Get-CharacterNames (Read-Controls))
}else{$names=@('示例角色')}
$form=[Windows.Forms.Form]::new()
$form.Text='龙之信条 2 · 联机 VR'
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
elseif(Test-Path $pref){try{$list.SelectedItem=(Get-Content $pref -Raw|ConvertFrom-Json).character}catch{}}
function Open-Role($coop){
    try{
        if($Preview -or (Get-Process DD2 -ErrorAction SilentlyContinue)){return}
        if(!(Test-Path "$root\Hold\state.json") -or (Get-Content "$root\Hold\state.json" -Raw|ConvertFrom-Json).inVR -ne $true){throw "联机 VR 环境已关闭，请重新启动。"}
        $name=[string]$list.SelectedItem
        $items=Read-Controls
        $play=Confirm-Character $items $name
        if(!$play.Current.IsEnabled){throw '角色暂不可用'}
        @{character=$name}|ConvertTo-Json|Set-Content $pref -Encoding utf8
        if($coop){
            if($items.Current.Name -match 'needs a main pawn'){throw '需要主随从'}
            Select-Control $items TabItem Play
        }else{$play.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke()}
        $form.Close()
    }catch{$info.Text=$_.Exception.Message}
}
$go.add_Click({Open-Role $false})
$party.add_Click({Open-Role $true})
$manage.add_Click({try{Select-Control (Read-Controls) TabItem 'Save Management';$form.Close()}catch{$info.Text=$_.Exception.Message}})

if($Preview){
    $form.CreateControl()
    Set-LaunchState $true $true
    if($party.Enabled -or $form.AcceptButton -ne $go -or $go.Width -ne 472){throw '建角状态错误'}
    Set-LaunchState $false $true
    if(!$party.Enabled -or $form.AcceptButton -ne $party -or $go.Left -le $party.Right){throw '大厅状态错误'}
    $form.Dispose();'Preview OK';return
}
[void]$form.ShowDialog()
