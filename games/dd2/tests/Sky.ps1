#Requires -Version 7.2
$ErrorActionPreference='Stop'
$root=Join-Path $env:TEMP ("Sky test "+[guid]::NewGuid().ToString('N'))
$update="$PSScriptRoot\..\UpdateSky.ps1"
$path="$root\VRProfile\re2_fw_config.txt"
[void][IO.Directory]::CreateDirectory("$root\VRProfile\DD2VR")
try {
    foreach($f in 'Profile.ps1','VRProfile\DD2VR\dd2vr_config.txt'){[IO.File]::WriteAllText("$root\$f",'fixture')}
    $old=[char]0xfeff+"Camera_Enabled=false`r`nCamera_GlobalFOVEnabled=true`r`nNote=中文`r`n"
    [IO.File]::WriteAllText($path,$old)
    $hash=(Get-FileHash $path).Hash
    & $update -Target $root
    & $update -Target $root
    $copies=@(Get-ChildItem "$root\Backup")
    if($copies.Count -ne 1 -or (Get-FileHash $copies[0].FullName).Hash -ne $hash){throw 'Backup mismatch'}
    $want=$old.Replace('Enabled=false','Enabled=true')+"Camera_DisableVignette=true`r`n"
    if([Text.Encoding]::UTF8.GetString([IO.File]::ReadAllBytes($path)) -cne $want){throw 'Unexpected edit'}
    [IO.File]::WriteAllText($path,"Camera_Enabled=true`nCamera_Enabled=false")
    try {& $update -Target $root;throw 'Accepted duplicate'}catch{if($_.Exception.Message -notlike 'Duplicate*'){throw}}
    [void][IO.Directory]::CreateDirectory("$root\Hold")
    [IO.File]::WriteAllText("$root\Hold\state.json",'{}')
    try {& $update -Target $root;throw 'Accepted active profile'}catch{if($_.Exception.Message -notlike 'Exit DD2*'){throw}}
    'PASS Sky profile'
}finally{
    if((Split-Path $root -Parent) -eq [IO.Path]::TrimEndingDirectorySeparator($env:TEMP) -and
       (Split-Path $root -Leaf) -match '^Sky test [a-f0-9]{32}$'){Remove-Item -LiteralPath $root -Recurse -Force}
}
