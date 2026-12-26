#Requires -Version 7.2
[CmdletBinding()]
param([string]$Toolchain,[switch]$DetectOnly)
$ErrorActionPreference='Stop'
$steam=(Get-Item -LiteralPath (Get-ItemPropertyValue 'HKCU:\Software\Valve\Steam' SteamPath)).FullName
$paths=@($steam;foreach($line in (Get-Content -LiteralPath "$steam\steamapps\libraryfolders.vdf")){
    if($line -match '^\s*"path"\s+"([^"]+)"'){$Matches[1].Replace('\\','\')}
})
$games=@(foreach($drive in ($paths|Sort-Object -Unique)){
    if($drive -notmatch '^[A-Za-z]:[\\/]' -or !(Test-Path -LiteralPath $drive -PathType Container)){continue}
    $game=Join-Path $drive 'steamapps\common\Dragons Dogma 2'
    if(Test-Path -LiteralPath "$game\DD2.exe"){$game}
})
$saves=@(foreach($account in (Get-ChildItem -LiteralPath "$steam\userdata" -Directory)){
    if($account.Name -notmatch '^\d+$'){continue}
    $save=Join-Path $account.FullName '2054970\remote\win64_save'
    if((Test-Path -LiteralPath $save) -and (Get-ChildItem -LiteralPath $save -File -Filter 'data*.bin')){$save}
})
if($games.Count -ne 1 -or $saves.Count -ne 1){throw "找到 $($games.Count) 份游戏、$($saves.Count) 份存档目录。首次使用先完成原版存档初始化。多账户请按 README 用 Install.ps1 指明路径。"}
if(!$Toolchain){$Toolchain='C:\Tools\w64devkit'}
if(!$DetectOnly -and !(Test-Path -LiteralPath "$Toolchain\bin\g++.exe")){
    $Toolchain=(Read-Host '请粘贴已解压的 w64devkit 2.12.0 目录（内含 bin 文件夹）').Trim(' ','"')
}
if(!(Test-Path -LiteralPath "$Toolchain\bin\g++.exe")){throw '缺少编译工具。下载和校验方法见 README。'}
$dest=Join-Path (Split-Path -Parent $games[0]) 'PicoHub-DD2'
if($DetectOnly){return [pscustomobject]@{Game=$games[0];Save=$saves[0];Target=$dest}}
if(Test-Path -LiteralPath $dest){throw '已存在 PicoHub-DD2。请勿覆盖。已安装时直接打开 PicoTogether.exe，升级见 README。'}
& "$PSScriptRoot\Install.ps1" -Game $games[0] -Save $saves[0] -Toolchain $Toolchain -Target $dest
Write-Host "入口 $dest\PicoTogether.exe"
