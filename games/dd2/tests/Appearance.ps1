#Requires -Version 7.2
param([string]$ManagerZip,[string]$Hotkeys)
$ErrorActionPreference='Stop'
$src=Join-Path (Split-Path $PSScriptRoot) 'appearance'
$lab=Join-Path $env:TEMP ('PicoHub-外观 test-'+[guid]::NewGuid().ToString('N'))
Write-Host "Test directory $lab"
$target="$lab\PicoHub-DD2"
$rf="$target\VRProfile\reframework"
foreach($dir in "$rf\autorun","$target\Launcher","$lab\Game","$lab\Downloads","$lab\AppData"){
    $null=[IO.Directory]::CreateDirectory($dir)
}
foreach($file in "$target\PlayVR.cmd","$lab\Game\DD2.exe","$target\Launcher\DD2gether.exe","$rf\autorun\riftkeeper.lua"){
    'dummy'|Set-Content -LiteralPath $file
}
@{game="$lab\Game"}|ConvertTo-Json|Set-Content -LiteralPath "$target\install.json"
$oldUser=$env:USERPROFILE
$oldLocal=$env:LOCALAPPDATA
try{
    $env:USERPROFILE=$lab
    $env:LOCALAPPDATA="$lab\AppData"
    $installer="$src\Install.ps1"
    & $installer -Target $target -PanelOnly
    if(!(Test-Path "$target\Appearance.cmd") -or (Get-Content "$target\Appearance\test.log" -Raw) -notmatch '^PASS'){throw 'panel'}
    . "$src\Tools.ps1"
    $bad="$lab\bad.zip"
    'not a mod'|Set-Content $bad
    try{ Stage-CharacterManager "$lab\invalid" $bad $bad;throw 'wrong ZIP accepted' }
    catch{if($_.Exception.Message -notlike '*1.3.2 TU4.1*'){throw}}
    $null=[IO.Directory]::CreateDirectory("$target\Hold")
    try{& $installer -Target $target -PanelOnly; throw 'Hold ignored'}
    catch{if($_.Exception.Message -notlike '*待还原*'){throw}}
    [IO.Directory]::Move("$target\Hold","$lab\was-held")
    if($ManagerZip -and $Hotkeys){
        $null=[IO.Directory]::CreateDirectory("$lab\core\Hotkeys")
        [IO.File]::WriteAllBytes("$lab\core\Hotkeys\Hotkeys.lua",(Get-HotkeysBytes $Hotkeys))
        Compress-Archive -LiteralPath "$lab\core\Hotkeys" -DestinationPath "$lab\Downloads\_ScriptCore.zip"
        Copy-Item -LiteralPath $ManagerZip -Destination "$lab\Downloads\CharacterManager.zip"
        & $installer -Target $target -Auto
        foreach($file in $hashes.Keys){if(!(Test-FileHash "$rf\$file" $hashes[$file])){throw $file}}
        $cfg="$rf\data\CharacterManager.json"
        $preset="$rf\data\CharacterManager\Megumin.json"
        '{"custom":true}'|Set-Content $cfg
        '{"sentinel":true}'|Set-Content $preset
        & $installer -Target $target -ManagerZip $ManagerZip -Hotkeys "$lab\core\Hotkeys\Hotkeys.lua"
        if(!(Get-Content $cfg|ConvertFrom-Json).custom -or !(Get-Content $preset|ConvertFrom-Json).sentinel){throw 'modified user data'}
        $stage="$lab\conflict"
        Stage-CharacterManager $stage $ManagerZip $Hotkeys
        'different'|Set-Content "$rf\autorun\CharacterManager.lua"
        try{Publish-CharacterManager $stage $rf; throw 'conflict ignored'}
        catch{if($_.Exception.Message -notlike '*不同版本*'){throw}}
        if((Get-Content "$rf\autorun\CharacterManager.lua") -ne 'different'){throw 'conflict overwritten'}
        Write-Host 'PASS automatic detection, archive and loose library, plugin checks, repeat install, settings and conflicts'
    }
    Write-Host 'PASS isolated panel build, simulated input, bad ZIP and Hold guards'
}finally{
    $env:USERPROFILE=$oldUser
    $env:LOCALAPPDATA=$oldLocal
}
