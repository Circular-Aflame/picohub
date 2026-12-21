#Requires -Version 7.2
param([Parameter(Mandatory)][string]$Toolchain,[Parameter(Mandatory)][string]$Build,[string]$Python='python')
$ErrorActionPreference='Stop'
$cc=(Resolve-Path -LiteralPath "$Toolchain\bin").Path
$src=(Resolve-Path -LiteralPath "$Build\source\DD2VR-1.0.0-beta70-source\src").Path
$work=New-Item -ItemType Directory -Path (Join-Path $env:TEMP ('DD2-Halo-'+[guid]::NewGuid().ToString('N')))
$old=$env:Path
Push-Location $work.FullName
try{
    $env:Path="$cc;$old"
    & "$cc\g++.exe" -std=c++17 -include "$src\mingw_compat.h" -DCUT_FIX -O2 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 -static "-I$src" -w "$PSScriptRoot\gpu.cpp" "$src\recon.cpp" -o fixed.exe -ld3d12 -ldxgi -ldxguid -ld3dcompiler_47 -luuid
    if($LASTEXITCODE){throw 'GPU fixture failed to build'}
    & $Python "$PSScriptRoot\halo.py"
    if($LASTEXITCODE){throw 'GPU edge test failed'}
}finally{
    Pop-Location
    $env:Path=$old
    Write-Output "Test files in $work"
}
