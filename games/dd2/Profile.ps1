param([ValidateSet('Play','Restore','Check','SelfTest','VerifyInstall','VerifyClient')][string]$Mode='Check',
    [switch]$VR,[switch]$Stereo,[switch]$Eye4K,[switch]$Flat,[switch]$Background,
    [ValidateSet('stereo')][string]$RenderMode='stereo')
if($Flat -and ($Stereo -or $Eye4K -or $VR)){throw '平面入口和 VR 参数冲突。'}
$VR=!$Flat
$Eye4K=[bool]$VR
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
    if($parked -eq 2){Write-Host '检测到建角模式，两个联机脚本已校验。进入战役时由中文启动器切换，请勿手动复制脚本。'}
    $loaderHash=if($VR){'02FBD5FD044106E3BD95449D753F59682976C5173EE257F5A96314A9F9BF865B'}else{'14F4D6FD65218F850F39781FB53FB07BA28DA6601C1954529098B91608E6AE88'}
    if((Get-ProfileHash "$at\dinput8.dll") -ne $loaderHash){throw '联机版 REFramework 校验失败。'}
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
    foreach($item in @{'xr_output'='true';'block_reframework_vr'='true';'require_reframework'='true';'shared_eye_view'='true';'no_motion_blur'='true';'frame_gen_off'='true'}.GetEnumerator()){
        $rows=[regex]::Matches($c,('(?im)^[ \t]*'+$item.Key+'[ \t]*=[ \t]*([^\r\n]*)'))
        if($rows.Count -ne 1 -or $rows[0].Groups[1].Value.Trim() -ne $item.Value){throw "VR 入口冲突或重复配置。 $($item.Key)"}
    }
    foreach($field in 'vr_mode','vr_resolution','render_scale','foveated'){
        $rows=[regex]::Matches($c,('(?im)^[ \t]*'+$field+'[ \t]*=[ \t]*([^\r\n]*)'))
        if($rows.Count -ne 1){throw "配置缺失或重复。 $field"}
    }
    foreach($name in 'openvr_api.dll','openxr_loader.dll'){
       if(Test-Path -LiteralPath "$at\$name"){throw "检测到另一套 VR 运行库。 $name"}
    }
}
function Select-VRRenderMode([string]$at) {
    $path=Join-Path $at 'DD2VR\dd2vr_config.txt'
    $encoding=[Text.UTF8Encoding]::new($false,$true)
    $text=$encoding.GetString([IO.File]::ReadAllBytes($path))
    $updated=$text
    foreach($field in @{vr_mode=$RenderMode;vr_resolution='0.6328125';render_scale='0.6328125';foveated='low'}.GetEnumerator()){
        $pattern='(?im)^[ \t]*'+$field.Key+'[ \t]*=[ \t]*[^\r\n]*'
        if([regex]::Matches($text,$pattern).Count -ne 1){throw "配置缺失或重复。 $($field.Key)"}
        $updated=[regex]::Replace($updated,$pattern,"$($field.Key) = $($field.Value)")
    }
    if($updated -cne $text){
        $temp="$path.$([guid]::NewGuid().ToString('N')).tmp"
        try{[IO.File]::WriteAllBytes($temp,$encoding.GetBytes($updated));[IO.File]::Replace($temp,$path,[NullString]::Value)}
        finally{if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp}}
    }
    Write-Output "VR rendering: $RenderMode"
}
function Assert-Launcher {
    foreach($name in 'PicoTogether.exe','PicoTogether.dll','PicoTogether.deps.json','PicoTogether.runtimeconfig.json'){
        if((Get-ProfileHash (Join-Path $root $name)) -ne $install.$name){throw "中文入口校验失败。$name"}
    }
    foreach($file in @{
        'Riftkeeper.Core.dll'='E53A327A3797F5D17135C8CEE7D197367771708F292B5D4BB81D8DA467D353DD'
        'Steamworks.NET.dll'='32806BCB74749881A1D08192224DBBA8522954D45A4C960D32BAB1551FB22EC2'
        'PicoTogether.deps.json'=$install.'PicoTogether.deps.json'
        'PicoTogether.dll'=$install.'PicoTogether.dll'
        'PicoTogether.runtimeconfig.json'=$install.'PicoTogether.runtimeconfig.json'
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
    $before=@(Get-ChildItem -LiteralPath $saveDir -File -Recurse -Force)
    if(!($before|Where-Object {$_.DirectoryName -eq $saveDir -and $_.Name -like 'data*.bin' -and $_.Length -gt 0})){throw '没有可备份的有效本地存档，未切换游戏目录。'}
    $target=Join-Path "$homeDir\Backup" (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    New-Item -ItemType Directory -Path $target|Out-Null
    Copy-Item -LiteralPath $saveDir -Destination $target -Recurse -Force
    $after=@(Get-ChildItem -LiteralPath $saveDir -File -Recurse -Force)
    if($before.Count -ne $after.Count -or @(Get-ChildItem -LiteralPath "$target\win64_save" -File -Recurse -Force).Count -ne $after.Count){throw '备份时文件列表有变化。已停止切换，请等待同步完成。'}
    foreach($item in $after){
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
    if(!$state.PSObject.Properties['profileKey'] -or $state.profileKey -cne $key -or !$state.PSObject.Properties['owner'] -or $state.owner -cne 'PicoHubQuickVR'){
        throw '这份备份不属于当前正式入口。请从原入口还原，保留 Hold 目录。'
    }
    if($Mode -eq 'Restore' -and (Get-Process -Id $state.guardProcess -EA 0)){throw '请先关闭中文联机窗口，等待还原。'}
    if($state.schema -ne 2 -or $state.gameRoot -ne $game){throw '还原清单的版本或游戏目录不匹配。'}
    # Check the entire restore plan before moving even the first file.
    foreach($n in $names){
        $hasPrior=Test-Path -LiteralPath "$hold\$n"
        if(!$hasPrior -and $n -in $state.present){continue}
        if($hasPrior -and $n -notin $state.present){throw "备份清单异常。 $n"}
        if((Test-Path -LiteralPath "$game\$n") -and (Test-Path -LiteralPath "$profile\$n")){throw "文件冲突，已保留现状。 $n"}
    }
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
        foreach($name in 'openvr_api.dll','openxr_loader.dll'){if(Test-Path -LiteralPath "$game\$name"){throw "游戏目录存在另一套 VR 运行库。 $name"}}
        if($Mode -in 'Play','VerifyClient'){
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
    # Record the owner and profile so older trial launchers will reject this transaction.
    $state=[ordered]@{schema=2;owner='PicoHubQuickVR';profileKey=$key;guardProcess=$PID;inVR=[bool]$VR;eye4K=[bool]$Eye4K;renderMode=$RenderMode;dd2=$null;gameRoot=$game;present=$present;files=@(Get-ProfileFiles $game)}
    if(!$test -and (Get-ProfileHash "$game\DD2.exe") -ne '60666C7FAB078B3BB3F83C1D5784E599E0B2088A23D0199A7BB9A428C4BFF84A'){throw '游戏已更新，请重新核对版本。'}
    if($VR -and $Mode -ne 'Check'){
        Select-VRRenderMode $profile
        if(!$test){& "$root\QuickGraphics.ps1" -Profile $profile}
        $eyeRequest=Join-Path $profile 'DD2VR\eye-4k.txt'
        $qualityFile=Join-Path $profile 'reframework\data\PicoHub_Stereo41.json'
        [IO.File]::WriteAllText($qualityFile,(@{keepGamePreset=$false}|ConvertTo-Json -Compress))
        if($Eye4K){
            [IO.File]::WriteAllText($eyeRequest,'4096')
        }elseif(Test-Path -LiteralPath $eyeRequest){
            if(([IO.File]::ReadAllText($eyeRequest)).Trim() -ne '4096'){throw '未知的 4K 配置文件'}
            Remove-Item -LiteralPath $eyeRequest
        }
    }
    if($Mode -eq 'Check'){Write-Output '296 份联机文件、独立 REFramework 和启动器核验通过。';return}
    if($Mode -in 'VerifyInstall','VerifyClient'){
        $safety=Join-Path "$homeDir\Backup" ("single-files-"+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
        New-Item -ItemType Directory -Path $safety|Out-Null
        foreach($name in $present){Copy-Item -LiteralPath "$game\$name" -Destination $safety -Recurse -Force}
        if(Compare-Object @($state.files) @(Get-ProfileFiles $safety)){throw 'Single player snapshot validation failed'}
        Write-Output "Single-player backup verified. $($state.files.Count) files, $safety"
    }
    Backup-Characters
    Assert-NoSession
    New-Item -ItemType Directory -Path $hold|Out-Null
    $state|ConvertTo-Json -Depth 5|Set-Content "$hold\state.new" -Encoding UTF8
    [IO.File]::Move("$hold\state.new","$hold\state.json")
    try{
        foreach($n in $present){Move-ProfilePart $game $hold $n}
        foreach($n in $names){if(Test-Path -LiteralPath "$profile\$n"){Move-ProfilePart $profile $game $n}}
        Test-CoopFiles $game
        if($VR){
            Test-DD2VR $game
            $cfg=Get-Content -LiteralPath "$game\DD2VR\dd2vr_config.txt" -Raw
            foreach($row in 'vr_mode = stereo','vr_resolution = 0.6328125','render_scale = 0.6328125','foveated = low'){
                if($cfg -cnotmatch ('(?m)^'+[regex]::Escape($row)+'\r?$')){throw "同帧双眼配置回读失败。 $row"}
            }
            if([IO.File]::ReadAllText("$game\DD2VR\eye-4k.txt").Trim() -ne '4096' -or (Get-Content "$game\reframework\data\PicoHub_Stereo41.json" -Raw|ConvertFrom-Json).keepGamePreset -ne $false){throw '每眼输出与 DLSS 配置回读失败。'}
        }
        elseif(Test-Path "$game\dxgi.dll"){throw 'VR loader in co-op game path.'}
        if($Mode -eq 'VerifyInstall'){
            if($VR){Write-Output 'PASS DD2VR, OpenXR loader, REFramework ready plugin and DD2gether files all in position.'}
            Write-Output 'PASS verified installation in actual idle DD2 directory, 296 files and dedicated REFramework. No executable started.'
        }elseif($test){
            if($VR){Write-Output 'PASS 296 co-op files, one framework, DD2VR and its ready plugin active together.'}
            else{Write-Output 'PASS 296 active paths, bundled loader only, VR dll absent'}
            New-Item -ItemType Directory -Path "$game\dd2gether" -Force|Out-Null
            'test'|Set-Content "$game\dd2gether\mock.txt"
            'test'|Set-Content "$game\ref_ui.ini"
        }else{
            if($VR){
                Write-Output '已选择同帧双眼。请用 PICO 互联连接电脑，在中文启动器中继续。'
                Write-Output '关闭中文窗口后会恢复原文件。'
            }else{Write-Output '使用中文界面选择联机角色。'}
            if($VR){
            Write-Output '请在中文窗口选择角色。完成主随从后选择我来开房或加入好友。'
            Write-Output '续玩  沿用原房主、原战役和各自的角色。不要重新导入。'
            }
            $startUTC=[DateTime]::UtcNow
            if($VR){. "$root\SessionReport.ps1"}
            $probe=$Mode -eq 'VerifyClient'
            $arg=if($probe){'--probe'}else{'--session'}
            $si=[Diagnostics.ProcessStartInfo]::new((Get-Command dotnet.exe -CommandType Application | Select-Object -First 1).Source)
            $si.UseShellExecute=$false
            $si.CreateNoWindow=$true
            $si.WorkingDirectory=$launcher
            $si.ArgumentList.Add("$launcher\PicoTogether.dll")
            $si.ArgumentList.Add($arg)
            $si.ArgumentList.Add([string]$PID)
            $app=[Diagnostics.Process]::Start($si)
            $app.WaitForExit()
            $result=$app.ExitCode
            if(!$probe){Start-Sleep -Milliseconds 900}
            while(Get-Process DD2,DD2gether -ErrorAction SilentlyContinue){Start-Sleep -Seconds 2}
            if($VR -and !$probe){Save-VREvidence $game $root $startUTC;Save-ProfileDetails $game $root $startUTC}
            if($result -ne 0){throw "Quick client stopped ($result)"}
        }
    }finally{Restore-Original}
}
function Save-ProfileDetails([string]$at,[string]$output,[datetime]$since){
    try{
        $summary=Join-Path $output 'VR-Status.txt'
        if(!(Test-Path -LiteralPath $summary) -or (Get-Item -LiteralPath $summary).LastWriteTimeUtc -lt $since){return}
        $record=Join-Path $at 'DD2VR\dd2vr.log'
        if(!(Test-Path -LiteralPath $record) -or (Get-Item -LiteralPath $record).LastWriteTimeUtc -lt $since){return}
        $lastEye='未确认'
        $changes=[Collections.Generic.List[string]]::new()
        foreach($line in [IO.File]::ReadLines($record)){
            if($line -match 'RESOLUTION CHECK: headset .*?eye images (\d+x\d+) \| game target (\d+x\d+)'){
                $lastEye="$($Matches[2]) → $($Matches[1])"
            }
            if($line -match '^\[\s*(\d+\.\d+).*upscaler: the game draws the scene at (\d+ x \d+) and upscales to (\d+ x \d+)'){
                $changes.Add("$($Matches[1]) 秒  $($Matches[2]) → $($Matches[3])")
            }
        }
        $rows=@('Still49 · 同帧双眼 · 每眼请求 4096 × 4096',"最后游戏目标 → 每眼输出  $lastEye（不含头显串流编码）")
        if($changes.Count){
            $rows+="场景尺寸记录（含载入，最多显示最后 5 条）"
            $rows+=@($changes|Select-Object -Last 5)
        }
        Add-Content -LiteralPath $summary -Value $rows -Encoding utf8
    }catch{Write-Warning '场景尺寸记录不完整。'}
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
try{$acquired=$mutex.WaitOne(0)}catch [System.Threading.AbandonedMutexException]{$acquired=$true}
if(!$acquired){$mutex.Dispose();throw '已有联机入口正在运行。'}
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
