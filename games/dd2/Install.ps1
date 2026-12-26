#Requires -Version 7.2
[CmdletBinding()]
param(
 [Parameter(Mandatory)][string]$Game,
 [Parameter(Mandatory)][string]$Save,
 [Parameter(Mandatory)][string]$Toolchain,
 [string]$Target,
 [string]$Cache="$env:LOCALAPPDATA\PicoHub\Cache",
 [string]$Runtime="$env:ProgramFiles\PICO Streaming Service\openxr_runtime_pc\PicoStreamingXRRuntime\picostreaming-openxr.json"
)
$ErrorActionPreference='Stop'
if(!$IsWindows -or ![Environment]::Is64BitProcess){throw 'Windows x64 required'}
if(Get-Process DD2,DD2gether,PicoTogether -ErrorAction SilentlyContinue){throw 'Exit DD2 and DD2gether first'}
if(!(Get-Command dotnet.exe -ErrorAction SilentlyContinue) -or !(& dotnet --list-sdks |Where-Object {$_ -match '^9\.'})){throw '请先安装微软 .NET 9 x64 SDK，再运行安装。'}
$Game=(Get-Item -LiteralPath $Game).FullName.TrimEnd('\')
$Save=(Get-Item -LiteralPath $Save).FullName.TrimEnd('\')
$Runtime=(Get-Item -LiteralPath $Runtime).FullName
if(!(Test-Path -LiteralPath ([IO.Path]::Combine((Split-Path $Runtime),((Get-Content $Runtime -Raw|ConvertFrom-Json).runtime.library_path))))){throw 'PICO runtime DLL not found'}
if((Get-FileHash -LiteralPath "$Game\DD2.exe").Hash -ne '60666C7FAB078B3BB3F83C1D5784E599E0B2088A23D0199A7BB9A428C4BFF84A'){throw 'Unverified game build. Do not skip this check.'}
if(!(Test-Path "$Game\config.ini") -or !(Get-ChildItem -LiteralPath $Save -Filter 'data*.bin' -File) -or (Split-Path $Save -Leaf) -ne 'win64_save'){throw 'Run the game normally first and check save location'}
if(!$Target){$Target=Join-Path (Split-Path $Game) 'PicoHub-DD2'}
$Target=[IO.Path]::GetFullPath($Target).TrimEnd('\')
if((Test-Path $Target) -or [IO.Path]::GetPathRoot($Game) -ne [IO.Path]::GetPathRoot($Target)){throw 'Choose a new directory on the game volume'}
foreach($dir in $Game,$Save,$PSScriptRoot){
 if($Target.StartsWith($dir+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Install outside the game, saves and source tree'}
}
if(!(Test-Path -LiteralPath (Split-Path $Target) -PathType Container)){throw 'Create the parent folder first'}
$stage=$Target+'.building-'+[guid]::NewGuid().ToString('N')
$work=Join-Path $env:TEMP ('PicoHub-DD2-'+[guid]::NewGuid().ToString('N'))
Write-Host "Build directory $work"
& "$PSScriptRoot\Build.ps1" -Work $work -Cache $Cache -Toolchain $Toolchain
& "$PSScriptRoot\BuildLauncher.ps1" -Work $work
$null=New-Item -ItemType Directory -Path $stage,"$stage\Backup","$stage\VRProfile"
$loader="$stage\Launcher"
$vr="$stage\VRProfile"
Copy-Item -LiteralPath "$work\coop\DD2gether" -Destination $loader -Recurse
$client=[ordered]@{}
foreach($name in 'PicoTogether.deps.json','PicoTogether.dll','PicoTogether.runtimeconfig.json','PicoTogether.exe'){
    Copy-Item -LiteralPath "$work\quick\$name" -Destination $stage
    $client[$name]=(Get-FileHash -LiteralPath "$stage\$name").Hash
    if($name -ne 'PicoTogether.exe'){Copy-Item -LiteralPath "$stage\$name" -Destination $loader}
}
$null=New-Item -ItemType Directory -Path "$loader\data" -Force
@{dd2_root=$Game;auto_sync_on_launch=$false}|ConvertTo-Json|Set-Content "$loader\data\coop_config.json" -Encoding utf8NoBOM
foreach($folder in 'reframework','lua','socket','mime'){Copy-Item -LiteralPath "$loader\payload\$folder" -Destination $vr -Recurse}
Copy-Item "$work\rf\dinput8.dll","$work\dxgi.dll" -Destination $vr
Copy-Item "$work\vr\mod\DD2VR" $vr -Recurse
Copy-Item "$work\vr\mod\reframework\plugins" "$vr\reframework" -Recurse
Copy-Item "$PSScriptRoot\SkipStartup.lua" "$vr\reframework\autorun\PicoHub_SkipStartup.lua"
Copy-Item "$PSScriptRoot\settings.txt" "$vr\DD2VR\dd2vr_config.txt" -Force
$null=New-Item "$vr\reframework\data" -ItemType Directory -Force
'{"keepGamePreset":false}' | Set-Content "$vr\reframework\data\PicoHub_Stereo41.json" -Encoding ascii
'{"enabled":false,"kill_fade":false}' |Set-Content "$vr\reframework\data\see_through_menus.json" -Encoding ascii
'REFrameworkConfig_MenuOpen=false','REFrameworkConfig_RememberMenuState=true',
 'Camera_Enabled=true','Camera_DisableVignette=true','Camera_GlobalFOVEnabled=false' |
 Set-Content "$vr\re2_fw_config.txt" -Encoding ascii
$ini=[IO.File]::ReadAllText("$Game\config.ini")
$graphics=@{
 MotionBlurEnable='OFF';DepthOfFieldEnable='OFF';FilmGrainEnable='OFF';LensFlareEnable='OFF';LensDistortionSetting='OFF'
 RayTracingEnable='OFF';DLSS_FrameGeneration='None';FSR3_FrameGeneraion='OFF';VSync='OFF';SSREnable='OFF'
 BloomEnable='OFF';TextureQuality='High';MeshQuality='HIGHEST';ShadowQuality='High';GrassDensity='High';FoliageQuality='High'
 FrameRate='Variable';AntiAliasing='TAA';DLSS='MaxPerformance';FSR3='None';EnableSwingWindSetting='ON'
 DynamicResolution='OFF';UpscalingAlgorithm='DLSS';UpscalingQuality='MaxPerformance';UpscalingSharpness='4'
}
foreach($k in $graphics.Keys){
 $pattern='(?m)^'+[regex]::Escape($k)+'=[^\r\n]*'
 if($ini -match $pattern){$ini=$ini -replace $pattern,($k+'='+$graphics[$k])}else{Write-Warning "Setting absent: $k"}
}
[IO.File]::WriteAllText("$vr\config.ini",$ini)
# Keep scalar fields for existing appearance tools that read Dictionary<string,string>.
$manifest=[ordered]@{schema='49';game=$Game;save=$Save;runtime=$Runtime;vrHash=(Get-FileHash "$vr\dxgi.dll").Hash}
foreach($file in $client.Keys){$manifest[$file]=$client[$file]}
$manifest|ConvertTo-Json|Set-Content "$stage\install.json"
Copy-Item "$PSScriptRoot\Profile.ps1","$PSScriptRoot\SessionReport.ps1","$PSScriptRoot\README.md","$PSScriptRoot\QuickVR.ps1","$PSScriptRoot\QuickGraphics.ps1","$PSScriptRoot\QuickVR.cmd","$PSScriptRoot\QuickVR-4K.cmd" $stage
Copy-Item "$stage\QuickVR.cmd" "$stage\PlayVR.cmd"
foreach($mode in 'Check','Restore','SelfTest','VerifyInstall'){
 '@echo off',('pwsh.exe -NoProfile -File "%~dp0Profile.ps1" -Mode '+$mode),'if errorlevel 1 pause'|Set-Content "$stage\$mode.cmd" -Encoding ascii
}
& "$PSScriptRoot\appearance\Install.ps1" -Target $stage -Auto
& "$stage\QuickGraphics.ps1" -Profile $vr
& "$stage\Profile.ps1" -Mode Check
& "$stage\QuickVR.ps1" -Preview
& "$stage\Profile.ps1" -Mode SelfTest -Stereo
if(Test-Path -LiteralPath $Target){throw 'Destination already exists'}
[IO.Directory]::Move($stage,$Target)
Write-Host "入口 $Target\PicoTogether.exe   $Target\Appearance.cmd"
Write-Host "The build folder can now be removed manually: $work"
