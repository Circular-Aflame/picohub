#Requires -Version 7.2
param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference='Stop'
$work=(Resolve-Path -LiteralPath $Work).Path
$core=Join-Path $work 'coop\DD2gether'
if(!(Test-Path -LiteralPath "$core\DD2CoopLauncher.Core.dll")){throw '请先完成 Build.ps1。'}
$prior=$env:DOTNET_CLI_TELEMETRY_OPTOUT
try{
    $env:DOTNET_CLI_TELEMETRY_OPTOUT='1'
    & dotnet build "$PSScriptRoot\launcher\PicoTogether.csproj" -c Release --artifacts-path "$work\quick-obj" -o "$work\quick" "-p:DD2Lib=$core" --nologo
    if($LASTEXITCODE -or !(Test-Path -LiteralPath "$work\quick\PicoTogether.exe")){throw '简化中文入口构建失败。'}
}finally{$env:DOTNET_CLI_TELEMETRY_OPTOUT=$prior}
