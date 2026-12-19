#Requires -Version 7.2
[CmdletBinding()]
param([string]$Target,[string]$ManagerZip,[string]$Hotkeys,[switch]$PanelOnly,[switch]$Interactive,[switch]$Auto)

$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot\Tools.ps1"
if(!$IsWindows -or ![Environment]::Is64BitProcess){throw 'Windows x64 required'}
if(!$Target){
    $found=@(Find-PicoHub)
    if($found.Count -eq 1){$Target=$found[0]}
    elseif($Interactive){$Target=(Read-Host '输入已安装 PicoHub-DD2 的目录（包含 PlayVR.cmd）').Trim(' ','"')}
}
if(!$Target){throw '请通过 -Target 指定已安装的 PicoHub-DD2 目录。'}
$Target=(Get-Item -LiteralPath $Target).FullName
$rf="$Target\VRProfile\reframework"
Assert-OrdinaryPath $Target
foreach($name in 'install.json','PlayVR.cmd','VRProfile\reframework\autorun\riftkeeper.lua','Launcher\DD2gether.exe'){
    if(!(Test-Path -LiteralPath "$Target\$name" -PathType Leaf)){throw "请先安装联机 VR 并退出游戏和启动器，缺少 $name"}
}
$game=(Get-Content -LiteralPath "$Target\install.json" -Raw|ConvertFrom-Json).game
function Assert-AppearanceIdle{
    if(Test-Path -LiteralPath "$Target\Hold"){throw '有待还原的联机配置，请先结束联机会话。'}
    foreach($proc in Get-Process DD2,DD2gether,DD2Preset -ErrorAction SilentlyContinue){
        if(!$proc.Path -or $proc.Path -eq "$game\DD2.exe" -or $proc.Path.StartsWith("$Target\",[StringComparison]::OrdinalIgnoreCase)){
            throw '请先关闭此安装的 DD2、联机启动器和角色面板。'
        }
    }
}
Assert-AppearanceIdle
$panel="$Target\Appearance"
$shortcut="$Target\Appearance.cmd"
$cmd="@echo off`r`nstart `"`" `"%~dp0Appearance\DD2Preset.exe`"`r`n"
if((Test-Path -LiteralPath $shortcut) -and [IO.File]::ReadAllText($shortcut) -ne $cmd){throw "已有不同的入口 $shortcut"}
if((Test-Path -LiteralPath $panel) -and !(Test-Path -LiteralPath "$panel\picohub-panel.txt")){throw "已有其它目录 $panel"}
$stamp=[guid]::NewGuid().ToString('N')
$backup="$Target\Backup\Appearance-$stamp"
Assert-OrdinaryPath $backup
Assert-OrdinaryPath $panel
$next="$Target\Appearance.build-$stamp"
$null=New-Item -ItemType Directory -Path $next
Build-Panel $next
'PicoHub DD2 appearance v1'|Set-Content -LiteralPath "$next\picohub-panel.txt"
Assert-AppearanceIdle
if(Test-Path -LiteralPath $panel){
    $null=[IO.Directory]::CreateDirectory($backup)
    [IO.Directory]::Move($panel,"$backup\panel")
}
try{[IO.Directory]::Move($next,$panel)}
catch{
    if(Test-Path -LiteralPath "$backup\panel"){[IO.Directory]::Move("$backup\panel",$panel)}
    throw
}
if(!(Test-Path -LiteralPath $shortcut)){[IO.File]::WriteAllText($shortcut,$cmd,[Text.Encoding]::ASCII)}
Write-Host "角色预设面板已通过离线自检  $shortcut"
if($PanelOnly){return}

$dirs=@("$env:USERPROFILE\Downloads","$env:LOCALAPPDATA\PicoHub\Cache","$PSScriptRoot\downloads")
$packages=@(foreach($folder in $dirs){
    if(Test-Path -LiteralPath $folder){Get-ChildItem -LiteralPath $folder -File}
})
$installed=$true
foreach($part in $hashes.Keys){
    if(!(Test-FileHash "$rf\$part" $hashes[$part])){$installed=$false}
}
if($installed -and !$ManagerZip -and !$Hotkeys -and (Test-Path -LiteralPath "$rf\data\CharacterManager" -PathType Container)){
    Write-Host '已检测到匹配的 Character Manager 和 Hotkeys，保留原有设置及外观。'
    return
}
if(!$ManagerZip){
    $ManagerZip=$packages|Where-Object {$_.Name -match '(?i)character.?manager.*\.zip$' -and (Test-FileHash $_.FullName $managerHash)}|Select-Object -First 1 -ExpandProperty FullName
    if(!$ManagerZip -and $Interactive){
        $ManagerZip=Select-LocalPackage '选择 Character Manager 1.3.2 TU4.1 主文件' 'Character Manager|*.zip' $managerPage
    }
}
if(!$ManagerZip){
    if($Interactive -or $Auto){Write-Warning "已安装面板。可选 JSON 模组请下载后运行 SetupAppearance.cmd。$managerPage";return}
    throw "面板已安装，缺少 -ManagerZip。$managerPage"
}
if(!$Hotkeys){
    foreach($hk in "$rf\autorun\Hotkeys\Hotkeys.lua","$game\reframework\autorun\Hotkeys\Hotkeys.lua"){
        if(Test-FileHash $hk $hashes['autorun\Hotkeys\Hotkeys.lua']){$Hotkeys=$hk;break}
    }
    if(!$Hotkeys){
        $Hotkeys=$packages|Where-Object {$_.Name -match '(?i)scriptcore.*\.(zip|7z|rar)$|^Hotkeys\.lua$'}|Sort-Object LastWriteTime -Descending|Select-Object -First 1 -ExpandProperty FullName
    }
    if(!$Hotkeys -and $Interactive){
        $Hotkeys=Select-LocalPackage '选择 _ScriptCore 压缩包或解压后的 Hotkeys.lua' 'Hotkeys|*.lua;*.7z;*.zip;*.rar' $corePage
    }
}
if(!$Hotkeys){
    if($Interactive -or $Auto){Write-Warning "已安装面板。缺少 Hotkeys，请下载后运行 SetupAppearance.cmd。$corePage";return}
    throw "面板已安装，缺少 -Hotkeys。$corePage"
}
$stage="$backup\staging"
$null=[IO.Directory]::CreateDirectory($stage)
try{Stage-CharacterManager $stage $ManagerZip $Hotkeys}
catch{
    if(!$Auto){throw}
    Write-Warning "仅安装面板。请核对依赖后运行 SetupAppearance.cmd。$($_.Exception.Message)"
    return
}
Assert-AppearanceIdle
Publish-CharacterManager $stage $rf
Write-Host "Character Manager 已安装并校验。预设目录  $rf\data\CharacterManager"
