#Requires -Version 7.2
param([Parameter(Mandatory)][string]$Work,[Parameter(Mandatory)][string]$Cache,[Parameter(Mandatory)][string]$Toolchain)
$ErrorActionPreference='Stop'
function Expand-Verified($Name,$Url,$Hash,$Subdir){
    $path=Join-Path $Cache $Name
    if(!(Test-Path -LiteralPath $path)){
        Write-Host "Downloading $Name"
        $temp=Join-Path $Work "$Name.part"
        Invoke-WebRequest $Url -OutFile $temp
        if((Get-FileHash $temp).Hash -ne $Hash){throw "Upstream changed: $Name"}
        Move-Item -LiteralPath $temp -Destination $path
    }
    if((Get-FileHash -LiteralPath $path).Hash -ne $Hash){throw "Invalid archive: $Name"}
    [IO.Compression.ZipFile]::ExtractToDirectory($path,(Join-Path $Work $Subdir))
}
$cc=Join-Path (Resolve-Path -LiteralPath $Toolchain).Path bin
if(!(Test-Path "$cc\g++.exe")){throw 'Specify the w64devkit directory containing bin\g++.exe'}
$Work=(New-Item -ItemType Directory -Path $Work).FullName
$Cache=(New-Item -ItemType Directory -Path $Cache -Force).FullName
Expand-Verified 'DD2VR-1.0.0-beta70-source.zip' 'https://raw.githubusercontent.com/BerZerker96/Dragons-Dogma-2-VR/main/DD2VR-1.0.0-beta70-source.zip' '971FFEC914B3C32AB72449158977DD51AE92940D091306980DBBB8BA5DD04BDB' source
Expand-Verified 'DD2VR-1.0.0-beta70-mod.zip' 'https://github.com/BerZerker96/Dragons-Dogma-2-VR/releases/download/v1.2/DD2VR-1.0.0-beta70-mod.zip' '8D2D7190AF1D8F93FB5236F21F40B9524FA49DD54AA354B77962453068CC0578' vr
Expand-Verified 'DD2gether-alpha-0.33.8.zip' 'https://github.com/But-Frog/dd2-together-release/releases/download/alpha/DD2gether-alpha-0.33.8.zip' '13BE4A7074B543B9F6A85700425646F9A552FA3CD44F64433A6FB36A538A96DA' coop
Expand-Verified 'minhook.zip' 'https://api.github.com/repos/TsudaKageyu/minhook/zipball/c3fcafdc10146beb5919319d0683e44e3c30d537' 'D25C8BB09A62B0D6CBE9B29CDE0CB9790EA608C97BC44AC02A13584293D5FC9E' mh
Expand-Verified 'openxr.zip' 'https://api.github.com/repos/KhronosGroup/OpenXR-SDK/zipball/release-1.1.65' 'DDB86838A064F10E44DEBF01C925BFA080FA67D2E228AA6952519847B0693255' xr
Expand-Verified 'safetyhook-v0.8.0.zip' 'https://github.com/cursey/safetyhook/releases/download/v0.8.0/safetyhook-amalgamated-zydis.zip' 'B2389535B819C75CD06C185FABC924C19D95075C46AD4DEF887B0AA0E0010827' safety
$vendor="$Work\safety\amalgamated-dist"
$src="$Work\source\DD2VR-1.0.0-beta70-source\src"
$mh=(Get-ChildItem "$Work\mh" -Directory).FullName
$xr=(Get-ChildItem "$Work\xr" -Directory).FullName
$im="$src\..\third_party\imgui_full"
$changes=Get-Content -LiteralPath "$PSScriptRoot\overlay\changes.json" -Raw|ConvertFrom-Json -AsHashtable
foreach($unit in 'compositor','input','layers','panel','re','vr','xr'){
    $file="$unit.cpp"
    $rows=[Collections.Generic.List[string]]::new([string[]][IO.File]::ReadAllLines("$src\$file"))
    $edits=$changes[$file]
    for($i=$edits.Count-1;$i -ge 0;$i--){
        $op=$edits[$i];$rows.RemoveRange($op.at,$op.remove);$rows.InsertRange($op.at,[string[]]$op.insert)
    }
    [IO.File]::WriteAllLines("$src\$file",$rows)
}
foreach($file in 'Edit.h','Hold.h','Layout.h','eyegrab.cpp','Cadence.h','Glyphs.h','Guide.h','PicoStart.h'){Copy-Item "$PSScriptRoot\overlay\$file" $src}
$vr=[IO.File]::ReadAllText("$src\vr.cpp")
$insertions=@{
    '#include "Hold.h"'='void InstallMenuHighlight(); void MenuReport(); void MenuTarget(unsigned,unsigned,bool);'
    're::HudInstall();'='    if (ok) InstallMenuHighlight();'
    'LONG64 oldWH = InterlockedExchange64(&g_frameWH, newWH);'='        MenuTarget(lw, lh, g_mainView && g_set.xrOutput && xr::Connected());'
    'void VrStats(char* buf, size_t n) {'='    MenuReport();'
}
foreach($key in $insertions.Keys){
    if($vr.IndexOf($key) -lt 0 -or $vr.IndexOf($key) -ne $vr.LastIndexOf($key)){throw "Unexpected VR source: $key"}
    $vr=$vr.Replace($key,($key+[Environment]::NewLine+$insertions[$key]))
}
[IO.File]::WriteAllText("$src\vr.cpp",$vr)
$oldPath=$env:PATH;$env:PATH="$cc;$oldPath"
Push-Location $Work
try{
    $inc=@("-I$mh\include","-I$xr\include","-I$src","-I$im","-I$im\backends")
    $flags=@('-std=c++17','-include',"$src\mingw_compat.h",'-O2','-DNOMINMAX','-DWIN32_LEAN_AND_MEAN','-D_WIN32_WINNT=0x0A00','-D_CRT_SECURE_NO_WARNINGS','-DIMGUI_DISABLE_OBSOLETE_FUNCTIONS')
    $objects=@()
    foreach($unit in 'buffer','hook','trampoline','hde\hde64'){
        $obj=[IO.Path]::GetFileName($unit)+'.o'
        & "$cc\gcc.exe" -O2 @inc -w -c "$mh\src\$unit.c" -o $obj
        if($LASTEXITCODE){throw "Compile $unit"}
        $objects+=$obj
    }
    $files=@('imgui','imgui_draw','imgui_tables','imgui_widgets','backends\imgui_impl_dx12'|ForEach-Object {"$im\$_.cpp"})
    $files+=(Get-ChildItem "$src\*.cpp"|Sort-Object Name).FullName
    foreach($file in $files){
        $obj=[IO.Path]::GetFileNameWithoutExtension($file)+'.o'
        & "$cc\g++.exe" @flags @inc -w -c $file -o $obj
        if($LASTEXITCODE){throw "Compile $file"}
        $objects+=$obj
    }
    & "$cc\gcc.exe" -O2 "-I$vendor" -c "$vendor\Zydis.c" -o Zydis.o
    if($LASTEXITCODE){throw 'Compile Zydis'}
    foreach($file in "$vendor\safetyhook.cpp","$PSScriptRoot\overlay\MenuHighlight.cpp"){
        $obj=[IO.Path]::GetFileNameWithoutExtension($file)+'.o'
        & "$cc\g++.exe" -std=c++23 -O2 -DNOMINMAX -DWIN32_LEAN_AND_MEAN "-I$vendor" "-I$src" -c $file -o $obj
        if($LASTEXITCODE){throw "Compile $file"}
    }
    $objects+=@('MenuHighlight.o','safetyhook.o','Zydis.o')
    & "$cc\g++.exe" -shared -static -static-libgcc -static-libstdc++ '-Wl,--no-insert-timestamp' -o dxgi.dll "$src\dxgi.def" @objects -luser32 -ladvapi32 -lshell32 -lole32 -lwindowscodecs -ldxguid -luuid -ld3dcompiler_47 -lkernel32
    if($LASTEXITCODE){throw 'Link failed'}
    & "$cc\strip.exe" dxgi.dll
    if($LASTEXITCODE){throw 'Strip failed'}
    $text=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$Work\dxgi.dll"))
    if(!$text.Contains('MenuAlign: installed')){throw 'Missing menu selection fix'}
    foreach($marker in 'PICO 1.1.46 size fix active','CameraLab verified','HUD2: paired capture','Holoport: Joint v8','Calm: detail mode','PICO startup:','Clear: confirmed DD2'){
        if(!$text.Contains($marker)){throw "Missing patch: $marker"}
    }
    if($text.Contains('Calm probe') -or $text.Contains('Private title test')){throw 'Diagnostics build rejected'}
}finally{Pop-Location;$env:PATH=$oldPath}
