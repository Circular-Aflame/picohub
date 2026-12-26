function Read-VREvidence([string[]]$xr,[string[]]$re) {
    $x=$xr -join [Environment]::NewLine
    $r=$re -join [Environment]::NewLine
    # A camera line, pair count and host report form one sample. Exclude the
    # first mixed loading window and flat/menu transitions from gameplay rates.
    $newPairs=0; $seconds=0.0; $prevHost=$null; $eligible=$false; $previous=$false; $complete=$null
    foreach($line in $xr){
        if($line -match 'camera: mode '){
            $eligible=$line -match 'camera: mode stereo,.*game camera .* from the Arisen .*eyes drawn: [LR]{16}'
            $complete=$null
        }elseif($line -match 'Twin14: complete pairs (\d+)'){
            $complete=[int]$Matches[1]
        }elseif($line -match '^\[\s*(\d+\.\d+).*xrhost: stats:'){
            $now=[double]::Parse($Matches[1],[Globalization.CultureInfo]::InvariantCulture)
            $full=$eligible -and $null -ne $complete -and $line -match 'eye images L [1-9]\d* R [1-9]\d* centre 0, flat 0\b'
            if($full -and $previous -and $null -ne $prevHost -and ($now-$prevHost) -ge 8 -and ($now-$prevHost) -le 12){
                $newPairs+=$complete;$seconds+=($now-$prevHost)
            }
            $prevHost=$now;$previous=$full;$eligible=$false;$complete=$null
        }
    }
    $newRate=if($seconds -gt 0){"$([math]::Round($newPairs/$seconds,1)) 组/秒，统计 $([math]::Round($seconds)) 秒"}else{'暂无完整场景样本'}
    $pairs=[regex]::Matches($x,'(?m)^\[\s*(\d+\.\d+)\s[^\r\n]*?(?:CameraLab stereo|Twin14): complete pairs (\d+), refresh reuse (\d+), rejected (\d+)')
    $new=$reuse=0
    $counts=[long[]]::new(7)
    $vp=[regex]::Matches($x,'Twin14: previous VP left (\d+) right (\d+) seeded (\d+) eye mismatch (\d+) unavailable (\d+) late (\d+) post (\d+)')
    foreach($row in $vp){
        for($i=0;$i -lt 7;$i++){$counts[$i]+=[long]$row.Groups[$i+1].Value}
    }
    $prev=-1.0
    $rates=@()
    $seen=$false
    $reject=0
    foreach($match in $pairs){
        $t=[double]::Parse($match.Groups[1].Value,[Globalization.CultureInfo]::InvariantCulture)
        $n=[int]$match.Groups[2].Value
        $new+=$n
        $reuse+=[int]$match.Groups[3].Value
        $reject+=[int]$match.Groups[4].Value
        if($n -gt 0){$seen=$true}
        if($n -gt 0 -and $prev -ge 0 -and ($t-$prev) -ge 8 -and ($t-$prev) -lt 12){
            $rates+=[math]::Round($n/($t-$prev),1)
        }
        $prev=$t
    }
    $median=$null
    if($rates.Count){
        $v=@($rates|Sort-Object)
        $median=[math]::Round(($v[[int][math]::Floor(($v.Count-1)/2)]+$v[[int][math]::Floor($v.Count/2)])/2,1)
    }
    # Last transition wins. A session can lose tracking after it has started.
    $track='unknown'
    foreach($line in $xr){
        if($line -match 'PICO startup: (initial views valid|live poses acquired)|Space46: (PICO already tracked|late PICO lock verified)'){$track='tracked'}
        if($line -match 'PICO startup: waiting for headset tracking|Space46: (tracking lost|placeholder eyes|PICO runtime not yet available)'){$track='waiting'}
    }
    $access=$x -match '(?:CRASH code |EXIT: [^\r\n]*?status )c0000005\b' -or $r -match 'Exception occurred: c0000005\b'
    # Method names near a call site are not a diagnosis. Match this build's exception address.
    $camp=$access -and (($x -match 'CRASH code c0000005 at DD2\.exe\+5253523\b') -or ($r -match 'DD2\.exe \+ 0x5253523\b'))
    $ended=if($camp){'异常退出，匹配营地访问冲突地址。请保留本次日志。'}
        elseif($access){'异常退出，访问冲突。'}
        elseif($x -match 'EXIT: [^\r\n]*?not a normal game exit'){'异常退出。'}
        elseif($x -match 'SESSION END \(clean exit\)'){'正常退出。'}
        else{'未记录退出状态。'}
    [pscustomobject][ordered]@{
        PairRate=$newRate
        Simulator=($x -match 'xrbridge: runtime .OpenXR Simulator')
        Tracking=($track -eq 'tracked')
        Waiting=($track -eq 'waiting')
        ExitReason=$ended
        MatchingCampCase=$camp
        DialogueReturns=([regex]::Matches($x,'Steady48: resumed pre-dialogue camera|Still49: camera resumed on pass').Count)
        DialogueHolds=([regex]::Matches($x,'Still49: camera held on pass').Count)
        StereoRecoveries=([regex]::Matches($x,'Still49: full pair recovered').Count)
        StereoFault=($x -match 'Stereo21 declined:|second pass unavailable')
        Scene=if($x -match '(?s).*upscaler: the game draws the scene at (\d+ x \d+) and upscales to (\d+ x \d+)'){"$($Matches[1]) → $($Matches[2])"}else{'未确认'}
        DirectorSeen=($x -match 'Cinema17: director ready=1 cut=1')
        MovieSeen=($x -match 'Cinema17: video .*movie=1')
        PauseSeen=($x -match 'Cinema17: menu ')
        PICO=($x -match "xrbridge: runtime 'PICO XR Runtime'")
        VRPlugin=($r -match 'Loaded .*DD2VR_reframework_ready\.dll')
        Holo=($x -match 'Holoport: (third-person|Joint v8)')
        ControllerStarted=($r -match 'Running script .*\\coop_controller\.lua')
        ControllerReady=($r -match 'deferred init complete')
        LocalRelayWelcome=($r -match 'link up \(welcome received\)')
        CoopWorldReady=($r -match 'coop_ready UP')
        QuestHost=($r -match '\[quest_sync\] (Recorded host (completion|dialogue)|status role=host ready=true stage=host_sending\b)')
        QuestReceived=($r -match '\[quest_sync\] status role=guest ready=true .*?rx_packets=[1-9]\d*\b')
        QuestApplied=($r -match '\[quest_sync\] Applied host (completion|dialogue|result):')
        NeedsProfile=($r -match 'Choose a save profile in the launcher')
        PossibleScriptError=($r -match 'deferred_init ERROR|save_profile\] .*error|Choose a save profile in the launcher|\[error\] \[save_profile\]|coop.*\.lua:\d+:')
        NewPairs=$new
        ReusedPairs=$reuse
        LeftHistory=$counts[0]
        RightHistory=$counts[1]
        HistorySeeds=$counts[2]
        WrongEye=$counts[3]
        Unavailable=$counts[4]
        LatePass=$counts[5]
        PostFixes=$counts[6]
        DelayConfirmed=($x -match 'Twin14: delay off confirmed')
        TwinCountersClean=($x -match 'Twin14: delay off confirmed' -and $x -notmatch 'Twin14: (delay still active|delay control unavailable|second pass unavailable)' -and $seen -and $reject -eq 0 -and $counts[0] -gt 0 -and $counts[1] -gt 0 -and $x -notmatch 'Stereo21 declined:' -and ($counts[3]+$counts[4]+$counts[5]) -eq 0)
        RejectedPairs=$reject
        CleanVRShutdown=($ended -eq '正常退出。')
        MedianNewPairsPerSec=$median
    }
}
function Save-VREvidence([string]$location,[string]$outDir,[datetime]$since){
    try{
        $dd=Join-Path $location 'DD2VR\dd2vr.log'
        $rf=Join-Path $location 're2_framework_log.txt'
        $xr=@()
        $re=@()
        if((Test-Path -LiteralPath $dd) -and (Get-Item -LiteralPath $dd).LastWriteTimeUtc -ge $since){
            $xr=@(Select-String -LiteralPath $dd -Pattern 'xrbridge: runtime|Twin14: |Cinema17: |PICO startup:|xrhost: stats:|camera: mode |upscaler: the game draws|Stereo21 declined:|Stereo41: DLSS eye|Holoport: |CameraLab stereo: complete pairs|Orbit audit: IPD|SESSION END|Still49:|Steady48:|Space46:|EXIT: |CRASH code |second pass unavailable' -Encoding UTF8|ForEach-Object {$_.Line})
        }
        if((Test-Path -LiteralPath $rf) -and (Get-Item -LiteralPath $rf).LastWriteTimeUtc -ge $since){
            $inTrace=$false
            $re=@(Select-String -LiteralPath $rf -Pattern 'Exception occurred: |app\.decision\.tcondition\.CheckOrder\.evaluateImpl|app\.AIMetaController\.get_ActiveOrder|DD2\.exe \+ 0x5253523\b|\[quest_sync\]|coop_controller\.lua|DD2VR_reframework_ready\.dll|link up \(welcome received\)|coop_ready UP|deferred init complete|save_profile\] .*error|Choose a save profile in the launcher|\[error\] \[save_profile\]|deferred_init ERROR|coop.*\.lua:\d+:' -Encoding UTF8|ForEach-Object {
                $line=$_.Line
                if($line -match 'Exception occurred: '){$inTrace=$false}
                if($inTrace -and $line -match '^\s*(app\.(?:decision\.tcondition\.CheckOrder\.evaluateImpl|AIMetaController\.get_ActiveOrder)|.*DD2\.exe \+ 0x5253523\b)'){$line}
                if($line -match '^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)'){
                    $d=[datetime]::ParseExact($Matches[1],'yyyy-MM-dd HH:mm:ss',[Globalization.CultureInfo]::InvariantCulture)
                    if($d.ToUniversalTime() -ge $since.AddSeconds(-1)){if($line -match 'Exception occurred: c0000005'){$inTrace=$true};$line}
                }
            })
        }
        $stats=Read-VREvidence $xr $re
        function Format-Evidence([bool]$flag){if($flag){'有记录'}else{'未确认'}}
        $lines=@(
           "联机 VR 最近一次启动  $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
           "PICO XR 运行时    $(Format-Evidence $stats.PICO)"
           "VR 加载插件       $(Format-Evidence $stats.VRPlugin)"
           "同帧双眼计数检查  $(Format-Evidence $stats.TwinCountersClean)（仅计数，不代表画面验收）"
           "关闭延迟渲染回读  $(Format-Evidence $stats.DelayConfirmed)"
           "新画面对 $($stats.NewPairs)  复用 $($stats.ReusedPairs)  拒绝 $($stats.RejectedPairs)"
           "左右历史 $($stats.LeftHistory) / $($stats.RightHistory)  初始化 $($stats.HistorySeeds)  后处理 $($stats.PostFixes)"
           "眼别不符 $($stats.WrongEye)  不可用 $($stats.Unavailable)  跨渲染阶段 $($stats.LatePass)"
           "模拟器测试        $(Format-Evidence $stats.Simulator)"
           "PICO 启动追踪通过  $(Format-Evidence $stats.Tracking)"
           "启动时等待追踪且未恢复  $($stats.Waiting)"
           "角色场景新双眼图    $($stats.PairRate)"
           "最近记录的场景 → 输出  $($stats.Scene)"
           "双眼渲染故障记录   $($stats.StereoFault)"
           "实时过场相机  $(Format-Evidence $stats.DirectorSeen)  视频画面  $(Format-Evidence $stats.MovieSeen)  暂停或菜单  $(Format-Evidence $stats.PauseSeen)"
           "定点镜头模块      $(Format-Evidence $stats.Holo)"
           "联机主脚本开始    $(Format-Evidence $stats.ControllerStarted)"
           "联机脚本初始化    $(Format-Evidence $stats.ControllerReady)"
           "本机中继应答      $(Format-Evidence $stats.LocalRelayWelcome)"
           "联机世界就绪      $(Format-Evidence $stats.CoopWorldReady)"
           "房主记录或发送任务    $(Format-Evidence $stats.QuestHost)"
           "客机收到任务包        $(Format-Evidence $stats.QuestReceived)"
           "客机应用任务或对话结果  $(Format-Evidence $stats.QuestApplied)"
           "请按各自身份查看。没有新任务、未开启详细日志时可能没有记录。以上不能证明整个战役同步。"
           "疑似脚本错误      $($stats.PossibleScriptError)"
           "游戏退出状态      $($stats.ExitReason)"
           "对话镜头保持 / 恢复    $($stats.DialogueHolds) / $($stats.DialogueReturns) 次"
           "丢弃不完整眼对后恢复    $($stats.StereoRecoveries) 次"
        )
        if($stats.NeedsProfile){$lines+='联机未就绪。请使用 QuickVR.cmd 并在中文启动器 选择角色档案后启动。'}
        if($null -ne $stats.MedianNewPairsPerSec){$lines+="每秒新画面对的中位数为 $($stats.MedianNewPairsPerSec)。包含片头和过渡场景，无法单独反映实玩帧率。"}
        $lines+='本次启动日志中没有找到的项目显示为未确认。中继应答和联机就绪都不能证明朋友已加入或画面舒适。'
        $lines|Set-Content -LiteralPath "$outDir\VR-Status.txt" -Encoding UTF8
        $lines
    }catch{Write-Warning '本轮诊断信息不完整。继续还原单机文件。'}
}
