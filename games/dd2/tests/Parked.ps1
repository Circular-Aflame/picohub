#Requires -Version 7.2
# Exercise the exact profile verifier against disposable copies of the pinned payload.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference='Stop'
$VR=$false
$launcher=Join-Path $Build 'coop\DD2gether'
$file=Join-Path (Split-Path $PSScriptRoot) 'Profile.ps1'
$ast=[Management.Automation.Language.Parser]::ParseFile($file,[ref]$null,[ref]$null)
foreach($f in $ast.FindAll({param($x) $x -is [Management.Automation.Language.FunctionDefinitionAst] -and $x.Name -in 'Test-CoopFiles','Get-ProfileHash','Assert-PlainPath'},$false)){
    . ([scriptblock]::Create($f.Extent.Text))
}
$temp=Join-Path $env:TEMP ('DD2-parked-'+[guid]::NewGuid().ToString('N'))
function Expect-Rejection {
    try { Test-CoopFiles $temp } catch {return}
    throw 'Accepted invalid script layout'
}
try{
    Copy-Item -LiteralPath "$launcher\payload" -Destination $temp -Recurse
    Copy-Item -LiteralPath "$launcher\dinput8.dll" -Destination $temp
    $on="$temp\reframework\autorun"
    $off="$temp\reframework\autorun_dd2gether_off"
    [void][IO.Directory]::CreateDirectory($off)
    Test-CoopFiles $temp
    $VR=$true
    Expect-Rejection
    Copy-Item -LiteralPath "$Build\rf\dinput8.dll" -Destination $temp -Force
    Test-CoopFiles $temp
    Move-Item -LiteralPath "$on\coop_controller.lua" -Destination $off
    Expect-Rejection
    Move-Item -LiteralPath "$on\coop_tick_toggles.lua" -Destination $off
    Test-CoopFiles $temp
    Copy-Item -LiteralPath "$off\coop_controller.lua" -Destination $on
    Expect-Rejection
    Remove-Item -LiteralPath "$on\coop_controller.lua"
    Add-Content -LiteralPath "$off\coop_controller.lua" -Value '-- test'
    Expect-Rejection
    Remove-Item -LiteralPath "$off\coop_controller.lua"
    Expect-Rejection
    'PASS co-op enabled, parked, mixed, duplicate, modified and missing'
}finally{
    if((Split-Path -Parent $temp) -eq $env:TEMP -and (Split-Path -Leaf $temp) -match '^DD2-parked-[0-9a-f]{32}$' -and (Test-Path -LiteralPath $temp)){
        Remove-Item -LiteralPath $temp -Recurse -Force
    }
}
