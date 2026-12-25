param([ValidateSet('Play','Restore','Check','SelfTest','VerifyInstall')][string]$Mode='Check',
    [switch]$VR,[switch]$Stereo,[switch]$Eye4K,[switch]$Flat,[switch]$Background,
    [ValidateSet('stereo')][string]$RenderMode='stereo')
$VR=!$Flat
if($Stereo -or $Eye4K){$RenderMode='stereo'}
$env:PSModulePath="$PSHOME\Modules;"+$env:PSModulePath
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=[IO.Path]::GetFullPath($PSScriptRoot)
$install=Get-Content -LiteralPath "$root\install.json" -Raw |ConvertFrom-Json
$vanilla=$install.game
$game=$vanilla
$launcher="$root\Launcher"
if($Mode -eq 'Restore' -and (Test-Path -LiteralPath "$root\Hold\state.json")){
    $pending=Get-Content -LiteralPath "$root\Hold\state.json" -Raw|ConvertFrom-Json
    $VR=$null -ne $pending.PSObject.Properties['inVR'] -and $pending.inVR -eq $true
}
$key=if($VR){'VRProfile'}else{'Profile'}
$profile=Join-Path $root $key
$pico=$install.runtime
$saveDir=$install.save
$homeDir=$root
$test=$Mode -eq 'SelfTest'
$names=@('reframework','dinput8.dll','config.ini','dxgi.dll','re2_fw_config.txt','ref_ui.ini','lua','socket','mime','dd2gether')
$required=@('reframework','dinput8.dll','config.ini','lua','socket','mime')
$reset=@('reframework','dinput8.dll','config.ini','dxgi.dll','re2_fw_config.txt','ref_ui.ini')
if($VR){
    $names+=@('DD2VR')
    $reset+=@('DD2VR')
    $required+=@('dxgi.dll','DD2VR')
}
function Get-ProfileHash([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash}
function Assert-PlainPath([string]$p){
    $node=Get-Item -LiteralPath $p -Force
    if($node.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "含有链接，已停止。 $p"}
}
function Assert-PlainTree([string]$p){
    Assert-PlainPath $p
    if(Test-Path -LiteralPath $p -PathType Container){
        foreach($entry in Get-ChildItem -LiteralPath $p -Force -Recurse){
            if($entry.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "含有链接，已停止。 $($entry.FullName)"}
        }
    }
}
function Assert-NoSession {
    if(!$test -and (Get-Process DD2,DD2gether -ErrorAction SilentlyContinue)){throw '请先从游戏中正常退出，并关掉联机启动器。当前文件未强制切换。'}
}
function Get-ProfileFiles([string]$base){
    foreach($n in $names){
        $p=Join-Path $base $n
        if(Test-Path -LiteralPath $p){
            Assert-PlainTree $p
            foreach($f in (Get-ChildItem -LiteralPath $p -Force -Recurse -File|Sort-Object FullName)){
                $f.FullName.Substring($base.Length+1)+'|'+(Get-ProfileHash $f.FullName)
            }
        }
    }
}
function Move-ProfilePart([string]$from,[string]$to,[string]$part){
    $allowed=@($game,$profile,$hold)
    if($part -notin $names -or $from -notin $allowed -or $to -notin $allowed){throw 'Invalid profile name'}
    $a=[IO.Path]::GetFullPath((Join-Path $from $part))
    $b=[IO.Path]::GetFullPath((Join-Path $to $part))
    if((Split-Path -Parent $a) -ne $from -or (Split-Path -Parent $b) -ne $to -or $from -eq $to){throw '目录验证未通过。'}
    Assert-PlainPath $from; Assert-PlainPath $to; Assert-PlainTree $a
    if(Test-Path -LiteralPath $b){throw "已有文件，未覆盖。 $b"}
    Assert-NoSession
    Move-Item -LiteralPath $a -Destination $b -ErrorAction Stop
}
function Test-CoopFiles([string]$at) {
    $manifest="$launcher\payload\payload_manifest.json"
    if((Get-ProfileHash $manifest) -ne '5FCB14E2D820109B825B3B47641957F5764E8A42BB256243DCEDBB66AC208507'){throw '联机安装清单已变更。'}
    $m=Get-Content -LiteralPath $manifest -Raw|ConvertFrom-Json
    # DD2gether parks exactly these two scripts together during solo character creation.
    # Leave the switch to DD2gether. Do not activate co-op in a solo save.
    $pair=@('reframework/autorun/coop_controller.lua','reframework/autorun/coop_tick_toggles.lua')
    $parked=0
    foreach($e in $m.files){
        $file=Join-Path $at $e.path
        if($e.path -in $pair){
            $off=Join-Path $at ($e.path.Replace('/autorun/','/autorun_dd2gether_off/'))
            if(Test-Path -LiteralPath $off){
                if(Test-Path -LiteralPath $file){throw "联机脚本有重复副本。 $($e.path)"}
                Assert-PlainPath (Split-Path -Parent $off)
                Assert-PlainPath $off
                $file=$off
                $parked++
            }
        }
        if((Get-ProfileHash $file) -ne $e.sha256){throw "联机文件有变动。 $($e.path)"}
    }
    if($parked -eq 1){throw '联机脚本状态不一致，已停止。'}
    if($parked -eq 2){Write-Host '检测到建角模式，两个联机脚本已校验。进入战役时由 DD2gether 切换，请勿手动复制脚本。'}
    if((Get-ProfileHash "$at\dinput8.dll") -ne '14F4D6FD65218F850F39781FB53FB07BA28DA6601C1954529098B91608E6AE88'){throw '联机版 REFramework 校验失败。'}
}
function Test-DD2VR([string]$at){
    $list=@{
      'dxgi.dll'=$install.vrHash
      'reframework\plugins\DD2VR_reframework_ready.dll'='7C586D04720844FF54EF34C5496DDFA8BB0E7E4F6CB0FCBDBCE72DB7CF61A7A0'
      'DD2VR\DD2VR_reframework_ready.dll'='7C586D04720844FF54EF34C5496DDFA8BB0E7E4F6CB0FCBDBCE72DB7CF61A7A0'
      'DD2VR\openxr_loader.dll'='B0D0EED4E2B6AEB3CE529D82DAF3DAA5DB104857D65C872884B4661142366CE2'
    }
    foreach($file in $list.GetEnumerator()){
        if((Get-ProfileHash (Join-Path $at $file.Key)) -ne $file.Value){throw "联机 VR 文件版本有变动。 $($file.Key)"}
    }
    $c=Get-Content -LiteralPath "$at\DD2VR\dd2vr_config.txt" -Raw
    foreach($item in @{'xr_output'='true';'block_reframework_vr'='true';'require_reframework'='true'}.GetEnumerator()){
        if($c -notmatch ('(?m)^'+$item.Key+'\s*=\s*'+$item.Value+'\s*$')){throw "VR 入口冲突。 $($item.Key)"}
    }
    foreach($name in 'openvr_api.dll','openxr_loader.dll'){
       if(Test-Path -LiteralPath "$at\$name"){throw "检测到另一套 VR 运行库。 $name"}
    }
}
function Assert-Launcher {
    foreach($file in @{
        'DD2gether.exe'='CD430E6B8F2114C1A7444F5FD0ED9BE7940D3C78F7629180802FFCBE03235707'
        'DD2gether.dll'='029D2B39224D6554E07E208322036A8FDD5DD6432C89491FE2D14A3F5B0D56AD'
        'DD2CoopLauncher.Core.dll'='BB2D35457B82BEE9524ED9BA2B8962B6B6E62C74C094189698B0B39579025AD7'
        'steam_api64.dll'='1ADD7F151FA644870A735AE86E68D1F019F296130D8E7C0A7ED3ECC7482DCCBC'
    }.GetEnumerator()){
        if((Get-ProfileHash (Join-Path $launcher $file.Key)) -ne $file.Value){throw "启动器版本有变动。 $($file.Key)"}
    }
    $cfg=Get-Content "$launcher\data\coop_config.json" -Raw | ConvertFrom-Json
    if($cfg.dd2_root -ne $vanilla -or $cfg.auto_sync_on_launch -ne $false){throw '请检查游戏路径及自动同步开关。'}
}
function Backup-Characters {
    Assert-PlainTree $saveDir
    if(!(Get-ChildItem -LiteralPath $saveDir -File -Filter "data*.bin")){throw '找不到有效的本地角色存档。'}
    $target=Join-Path "$homeDir\Backup" (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    New-Item -ItemType Directory -Path $target|Out-Null
    Copy-Item -LiteralPath $saveDir -Destination $target -Recurse
    foreach($item in Get-ChildItem -LiteralPath $saveDir -File -Recurse -Force){
        $rel=$item.FullName.Substring($saveDir.Length+1)
        if((Get-ProfileHash "$target\win64_save\$rel") -ne (Get-ProfileHash $item.FullName)){throw '存档备份验证失败，已停止。'}
    }
    Write-Output "已核验单机存档备份  $target\win64_save"
}
function Restore-Original {
    Assert-NoSession
    if(!(Test-Path -LiteralPath $hold)){Write-Output '当前没有待还原的联机环境。';return}
    Assert-PlainPath $hold
    $state=Get-Content -LiteralPath "$hold\state.json" -Raw | ConvertFrom-Json
    if($state.dd2 -ne $game){throw 'Invalid source directory.'}
    foreach($n in $names){
        $hasPrior=Test-Path -LiteralPath "$hold\$n"
        $wasPresent=$n -in $state.present
        if($wasPresent -and !$hasPrior){continue}
        if(Test-Path -LiteralPath "$game\$n"){
            if(Test-Path -LiteralPath "$profile\$n"){throw "文件冲突，原件保存在 $hold。 $n"}
            Move-ProfilePart $game $profile $n
        }
        if($hasPrior){Move-ProfilePart $hold $game $n}
    }
    $after=@(Get-ProfileFiles $game)
    if(Compare-Object @($state.files) $after){throw '原文件核对出现差异，请保留 Hold 目录。'}
    $history=[IO.Path]::GetFullPath("$homeDir\Backup\returned-$(Get-Date -Format yyyyMMdd-HHmmss-fff)")
    if((Split-Path -Parent $history) -ne "$homeDir\Backup" -or $hold -ne "$homeDir\Hold" -or (Test-Path $history)){throw 'Invalid archive location'}
    Assert-PlainPath "$homeDir\Backup"; Assert-PlainTree $hold
    Move-Item -LiteralPath $hold -Destination $history
    Write-Output '已还原原来的单机和 VR 文件，哈希核验通过。'
}
function Set-VRLaunchOptions([string]$at) {
    $dir=Join-Path $at 'DD2VR'
    $request=Join-Path $dir 'eye-4k.txt'
    $qualityFile=Join-Path $at 'reframework\data\PicoHub_Stereo41.json'
    [IO.File]::WriteAllText($qualityFile,(@{keepGamePreset=[bool]$Eye4K}|ConvertTo-Json -Compress))
    if($Eye4K){
        [IO.File]::WriteAllText($request,'4096')
    }elseif(Test-Path -LiteralPath $request){
        if(([IO.File]::ReadAllText($request)).Trim() -ne '4096'){throw '无法识别现有 4K 配置文件。'}
        Remove-Item -LiteralPath $request
    }
    $path=Join-Path $dir 'dd2vr_config.txt'
    $pattern='(?m)^vr_mode[ \t]*=[ \t]*[^\r\n]+'
    $text=[IO.File]::ReadAllText($path)
    if([regex]::Matches($text,$pattern).Count -ne 1){throw 'VR 渲染模式配置缺失或重复。'}
    $updated=[regex]::Replace($text,$pattern,"vr_mode = $RenderMode")
    if($updated -cne $text){
        $temp="$path.$([guid]::NewGuid().ToString('N')).tmp"
        try{[IO.File]::WriteAllText($temp,$updated);[IO.File]::Replace($temp,$path,[NullString]::Value)}
        finally{if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp}}
    }
}

function Start-Profile {
    Assert-NoSession
    if(Test-Path -LiteralPath $hold){throw '有上次尚未还原的单机文件。请先使用还原入口。'}
    foreach($d in $game,$profile,$launcher,"$homeDir\Backup"){Assert-PlainPath $d}
    Assert-PlainTree $profile
    foreach($n in $required){if(!(Test-Path -LiteralPath "$profile\$n")){throw "缺少联机文件 $n"}}
    foreach($n in 'lua','mime','socket','dd2gether'){if(Test-Path -LiteralPath "$game\$n"){throw "发现其他同名目录，已保留。 $n"}}
    foreach($n in 'config.ini'){if(!(Test-Path -LiteralPath "$game\$n")){throw "未发现原来的游戏文件 $n"}}
    Assert-Launcher
    Test-CoopFiles $profile
    if($VR){
        Test-DD2VR $profile
        if((Test-Path "$game\openvr_api.dll") -or (Test-Path "$game\openxr_loader.dll")){throw '发现另一套 VR 运行库，未修改文件。'}
        if($Mode -eq 'Play'){
            if(!(Test-Path -LiteralPath $pico)){throw '未找到 PICO OpenXR。'}
            $manifest=Get-Content -LiteralPath $pico -Raw | ConvertFrom-Json
            $dll=[IO.Path]::Combine((Split-Path -Parent $pico),$manifest.runtime.library_path)
            if(!(Test-Path -LiteralPath $dll)){throw 'PICO OpenXR 运行库不存在。'}
            if(!(Get-Process -Name steam -ErrorAction SilentlyContinue)){throw '请先登录 Steam。'}
            if(Get-Process vrmonitor,vrserver -ErrorAction SilentlyContinue){throw '请先退出 SteamVR，再用 PICO XR 进入。'}
            $env:XR_RUNTIME_JSON=$pico
        }
    }
    $present=@($reset|Where-Object {Test-Path -LiteralPath "$game\$_"})
    $state=[ordered]@{inVR=[bool]$VR;eye4K=[bool]$Eye4K;renderMode=$RenderMode;dd2=$game;present=$present;files=@(Get-ProfileFiles $game)}
    if(!$test -and (Get-ProfileHash "$game\DD2.exe") -ne '60666C7FAB078B3BB3F83C1D5784E599E0B2088A23D0199A7BB9A428C4BFF84A'){throw '游戏已更新，请重新核对版本。'}
    if($Mode -eq 'Check'){Write-Output '296 份联机文件、独立 REFramework 和启动器核验通过。';return}
    if($Mode -eq 'VerifyInstall'){
        $safety=Join-Path "$homeDir\Backup" ("single-files-"+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
        New-Item -ItemType Directory -Path $safety|Out-Null
        foreach($name in $present){Copy-Item -LiteralPath "$game\$name" -Destination $safety -Recurse -Force}
        if(Compare-Object @($state.files) @(Get-ProfileFiles $safety)){throw 'Single player snapshot validation failed'}
        Write-Output "Single-player backup verified. $($state.files.Count) files, $safety"
    }
    if($VR){Set-VRLaunchOptions $profile}
    Backup-Characters
    Assert-NoSession
    New-Item -ItemType Directory -Path $hold|Out-Null
    $state|ConvertTo-Json -Depth 5|Set-Content "$hold\state.json" -Encoding UTF8
    try{
        foreach($n in $present){Move-ProfilePart $game $hold $n}
        foreach($n in $names){if(Test-Path -LiteralPath "$profile\$n"){Move-ProfilePart $profile $game $n}}
        Test-CoopFiles $game
        if($VR){Test-DD2VR $game}
        elseif(Test-Path "$game\dxgi.dll"){throw 'VR loader in co-op game path.'}
        if($Mode -eq 'VerifyInstall'){
            if($VR){Write-Output 'PASS DD2VR, OpenXR loader, REFramework ready plugin and DD2gether files all in position.'}
            Write-Output 'PASS verified installation in actual idle DD2 directory, 296 files and dedicated REFramework. No executable started.'
        }elseif($test){
            if($VR){
                $request=Join-Path $game 'DD2VR\eye-4k.txt'
                if((Test-Path -LiteralPath $request) -ne [bool]$Eye4K){throw '联机分辨率档位测试失败。'}
                if(!(Select-String -LiteralPath "$game\DD2VR\dd2vr_config.txt" -Pattern "^vr_mode = $RenderMode$" -Quiet)){throw '联机渲染模式测试失败。'}
                Write-Output $(if($Eye4K){'PASS 4K request and true stereo.'}else{'PASS standard resolution, 4K request absent.'})
            }
            if($VR){Write-Output 'PASS 296 co-op files, one framework, DD2VR and its ready plugin active together.'}
            else{Write-Output 'PASS 296 active paths, bundled loader only, VR dll absent'}
            New-Item -ItemType Directory -Path "$game\dd2gether" -Force|Out-Null
            'test'|Set-Content "$game\dd2gether\mock.txt"
            'test'|Set-Content "$game\ref_ui.ini"
        }else{
            if($VR){
                Write-Output '已选择同帧双眼。请用 PICO 互联连接电脑，在中文启动器中继续。'
                Write-Output '保留本窗口到游戏和启动器都退出。不要使用启动器内的批量修复或禁用其他模组。'
            }else{Write-Output '当前为独立平面联机版。请通过联机启动器打开游戏，将此窗口保留至结束。'}
            Write-Output '请在中文窗口选择角色。完成主随从后选择我来开房或加入好友。'
            Write-Output '续玩  沿用原房主、原战役和各自的角色。不要重新导入。'
            $startUTC=[DateTime]::UtcNow
            if($VR){. "$root\SessionReport.ps1"}
            $style=if($Background){'Minimized'}else{'Normal'}
            $app=Start-Process -FilePath "$launcher\DD2gether.exe" -WorkingDirectory $launcher -WindowStyle $style -PassThru
            $app.WaitForExit()
            Start-Sleep -Seconds 3
            while(Get-Process DD2,DD2gether -ErrorAction SilentlyContinue){Start-Sleep -Seconds 2}
            if($VR){Save-VREvidence $game $root $startUTC}
        }
    }finally{Restore-Original}
}
Assert-PlainPath $root
if($test){
    $homeDir=(New-Item -ItemType Directory -Path "$root\Test-$(Get-Date -Format yyyyMMdd-HHmmss-fff)").FullName
    $game="$homeDir\Sandbox";$profile="$homeDir\Profile";$saveDir="$homeDir\win64_save"
    New-Item -ItemType Directory -Path $game,$saveDir,"$game\reframework\autorun","$homeDir\Backup" | Out-Null
    foreach($n in 'dxgi.dll','dinput8.dll','re2_fw_config.txt','ref_ui.ini','config.ini','reframework\autorun\existing.lua'){"sample-$n"|Set-Content "$game\$n"}
    'test data'|Set-Content "$saveDir\data000.bin"
    if($VR){
        New-Item -ItemType Directory -Path "$game\DD2VR"|Out-Null
        'single-vr-test'|Set-Content "$game\DD2VR\dd2vr_config.txt"
    }
    Copy-Item -LiteralPath (Join-Path $root $key) -Destination $profile -Recurse
}
$hold="$homeDir\Hold"
$mutex=New-Object System.Threading.Mutex($false,'Local\DD2getherProfileGate')
if(!$mutex.WaitOne(0)){throw '已有联机入口正在运行。'}
try{
    if($Mode -eq 'Restore'){Restore-Original}
    elseif($Mode -eq 'Check'){
        Assert-Launcher;Test-CoopFiles $profile
        if($VR){Test-DD2VR $profile;Write-Output '联机 VR 文件及加载插件核验通过。'}
        Write-Output '296 份联机文件、独立 REFramework 和启动器核验通过。'
    }
    elseif($test){
        Start-Profile
        if(!(Test-Path "$profile\dd2gether\mock.txt") -or (Test-Path "$game\dd2gether") -or (Test-Path $hold)){throw 'restore failed'}
        Start-Profile
        Test-CoopFiles $profile
        Write-Output 'PASS two complete profile cycles, dummy save backup and byte-identical original files. No game, Steam, executable launch or network.'
    }else{Start-Profile}
}finally{$mutex.ReleaseMutex();$mutex.Dispose()}
