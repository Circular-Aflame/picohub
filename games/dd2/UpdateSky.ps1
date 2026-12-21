#Requires -Version 7.2
param([Parameter(Mandatory)][string]$Target)
$ErrorActionPreference='Stop'
$root=(Get-Item -LiteralPath $Target).FullName
if((Get-Process DD2,DD2gether -ErrorAction SilentlyContinue) -or
   (Test-Path -LiteralPath "$root\Hold\state.json")){
    throw 'Exit DD2 and DD2gether and wait for the launcher to restore the profile.'
}
foreach($file in 'Profile.ps1','VRProfile\DD2VR\dd2vr_config.txt','VRProfile\re2_fw_config.txt'){
    if(!(Test-Path -LiteralPath "$root\$file" -PathType Leaf)){throw "Missing $file in $root"}
}
$path="$root\VRProfile\re2_fw_config.txt"
$utf8=[Text.UTF8Encoding]::new($false,$true)
# Keep the original BOM, newlines and unrelated settings byte for byte.
$old=$utf8.GetString([IO.File]::ReadAllBytes($path))
$new=$old
$nl=if($old.Contains("`r`n")){"`r`n"}else{"`n"}
foreach($key in 'Camera_Enabled','Camera_DisableVignette'){
    $pattern="(?m)^(?:\uFEFF)?[ \t]*$key[ \t]*=[^`r`n]*"
    $hits=[regex]::Matches($new,$pattern)
    if($hits.Count -gt 1){throw "Duplicate $key"}
    if($hits.Count){
        $line=$hits[0].Value
        if($line -notmatch '=[ \t]*(true|false)[ \t]*$'){throw "Unexpected value for $key"}
        $new=$new.Remove($hits[0].Index,$line.Length).Insert($hits[0].Index,($line -replace '(?i)false','true'))
    }else{
        if($new.Length -and !$new.EndsWith("`n")){$new+=$nl}
        $new+="$key=true$nl"
    }
}
if($new -ceq $old){Write-Output 'Sky fix already applied.';return}
$backup=Join-Path $root 'Backup'
[void][IO.Directory]::CreateDirectory($backup)
$id=[guid]::NewGuid().ToString('N')
$copy="$backup\sky-$id.txt"
$temp="$path.$id.tmp"
[IO.File]::WriteAllBytes($temp,$utf8.GetBytes($new))
try {
    if((Test-Path -LiteralPath "$root\Hold\state.json") -or
       $utf8.GetString([IO.File]::ReadAllBytes($path)) -cne $old){throw 'Profile changed, retry after closing the launcher.'}
    [IO.File]::Replace($temp,$path,$copy)
}finally{
    if([IO.File]::Exists($temp)){[IO.File]::Delete($temp)}
}
Write-Output "Sky fix applied. Backup: $copy"
