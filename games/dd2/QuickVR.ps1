param([switch]$Preview,[switch]$Flat,[switch]$Eye4K,[switch]$Inspect)
$ErrorActionPreference='Stop'
if($Inspect){& "$PSScriptRoot\Profile.ps1" -Mode Check -VR;return}
$exe=Join-Path $PSScriptRoot 'PicoTogether.exe'
if($Preview){
 $p=Start-Process -FilePath $exe -ArgumentList '--preview' -WindowStyle Hidden -PassThru -Wait
 if($p.ExitCode -ne 0){throw '界面检查失败'}
 'Preview OK';return
}
if($Flat){Start-Process -FilePath $exe -ArgumentList '--flat' -WorkingDirectory (Split-Path $exe) -WindowStyle Normal}
else{Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -WindowStyle Normal}
