param([switch]$Inspect,[switch]$Preview)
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
        $guard=Start-Process pwsh.exe -WindowStyle Hidden -WorkingDirectory $root -ArgumentList ('-NoProfile -File "'+$script+'" -Mode Play -VR') -PassThru
        for($i=0;$i -lt 160;$i++){
            if($guard.HasExited){throw '联机环境未就绪，请用 PlayVR.cmd 查看检查结果'}
            try{$items=Read-Controls;if('Save Management' -in $items.Current.Name){break}}catch{}
            Start-Sleep -Milliseconds 250
        }
    }
    if(!(Test-Path "$root\Hold\state.json")){throw '未找到本次环境备份'}
    if((Get-Content "$root\Hold\state.json" -Raw|ConvertFrom-Json).inVR -ne $true){throw '当前不是联机 VR 环境'}
    Select-Control (Read-Controls) TabItem 'Save Management'
    Select-Control (Read-Controls) TabItem 'Character Profiles & backups'
    $names=@(Get-CharacterNames (Read-Controls))
}else{$names=@('Preview A','Preview B')}
$form=[Windows.Forms.Form]::new()
$form.Text='PICO  /  DD2gether VR'
$form.ClientSize=[Drawing.Size]::new(520,324)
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
$label=Add-Box Label '龙之信条 2     /     联机 VR' 24 20 470 35
$list=Add-Box ComboBox '' 24 68 472 42
$list.DropDownStyle='DropDownList'
foreach($name in $names){$null=$list.Items.Add($name)}
$info=Add-Box Label '选择已有角色。首次联机需要先创建主随从。' 24 116 472 60
$go=Add-Box Button '继续角色 · 单人' 24 182 228 54
$go.BackColor=[Drawing.Color]::FromArgb(10,105,104)
$party=Add-Box Button '联机 · 建房或加入' 267 182 229 54
$manage=Add-Box Button '存档管理' 24 252 228 46
$close=Add-Box Button '返回原启动器' 267 252 229 46
$go.Enabled=$party.Enabled=$false
$list.add_SelectedIndexChanged({
    $go.Enabled=$party.Enabled=$false
    if($Preview){return}
    try{
        $name=[string]$list.SelectedItem
        Select-Control (Read-Controls) ListItem $name
        $items=Read-Controls
        $play=Confirm-Character $items $name
        $go.Enabled=$play.Current.IsEnabled
        $party.Enabled=!($items.Current.Name -match 'needs a main pawn')
        $info.Text=if(!$party.Enabled){'尚缺主随从。先继续角色，到营地创建并存档。'}else{'联机时请在游戏大厅复核角色和房主战役。'}
    }catch{$info.Text=$_.Exception.Message}
})
if($Preview -or $names.Count -eq 1){$list.SelectedIndex=0}
elseif(Test-Path $pref){try{$list.SelectedItem=(Get-Content $pref -Raw|ConvertFrom-Json).character}catch{}}
function Open-Role($coop){
    try{
        if($Preview -or (Get-Process DD2 -ErrorAction SilentlyContinue)){return}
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
$close.add_Click({$form.Close()})
if($Preview){$form.CreateControl();$form.Dispose();'Preview OK';return}
[void]$form.ShowDialog()
