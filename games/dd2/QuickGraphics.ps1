param([Parameter(Mandatory)][string]$Profile,[switch]$Check)
# The launch path and the PC replay consume exactly the same VR-only policy.
$ErrorActionPreference='Stop'
$path=(Resolve-Path -LiteralPath (Join-Path $Profile 'config.ini')).Path
if((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint){throw '画质文件不能使用重定向。'}
$utf8=[Text.UTF8Encoding]::new($false,$true)
$original=$utf8.GetString([IO.File]::ReadAllBytes($path))
$find=[regex]::Matches($original,'(?ims)^\[AppOption\][ \t]*\r?\n.*?(?=^\[|\z)')
if($find.Count -ne 1){throw '游戏设置区缺失或重复，已停止切换。'}
$block=$find[0].Value
$rules=[ordered]@{
 MotionBlurEnable='OFF';DepthOfFieldEnable='OFF';FilmGrainEnable='OFF';LensFlareEnable='OFF'
 LensDistortionSetting='OFF';BloomEnable='OFF';SSREnable='OFF';RayTracingEnable='OFF'
 GrassDensity='High';FoliageQuality='High';MeshQuality='HIGHEST';TextureSamplerQuality='Anisotropic16'
 TextureQuality='High';EnableSwingWindSetting='ON';DLSS_FrameGeneration='None';FSR3_FrameGeneraion='OFF'
 FSR3='None';DynamicResolution='OFF';VSync='OFF';UpscalingAlgorithm='DLSS'
 FrameRate='Variable';AntiAliasing='TAA'
}
# Deliberately do not set the boot enum to a display string. The DD2 title and
# load transition are authoritative. Verify actual per-eye raster in the log.
$changed=@()
foreach($k in $rules.Keys){
 $regex='(?im)^'+[regex]::Escape($k)+'[ \t]*=[^\r\n]*'
 $entries=[regex]::Matches($block,$regex)
 if($entries.Count -ne 1){throw "画质键缺失或重复，未写入。$k"}
 $row="$k=$($rules[$k])"
 if($entries[0].Value -cne $row){$changed+=$k;$block=[regex]::Replace($block,$regex,$row)}
}
if($changed.Count){
 if($Check){throw "画质与已测配置不同。$($changed -join ', ')"}
 $updated=$original.Remove($find[0].Index,$find[0].Length).Insert($find[0].Index,$block)
 $temp="$path.$([guid]::NewGuid().ToString('N')).tmp"
 try{
  [IO.File]::WriteAllBytes($temp,$utf8.GetBytes($updated))
  if($original -cne $utf8.GetString([IO.File]::ReadAllBytes($path))){throw '设置正在变化，已取消写入。'}
  [IO.File]::Replace($temp,$path,[NullString]::Value)
  if($updated -cne $utf8.GetString([IO.File]::ReadAllBytes($path))){throw '画质读回失败。'}
 }finally{if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp}}
}
"Space45 VR settings checked $($rules.Count), corrected $($changed.Count)  $($changed -join ', ')"
