function Read-VREvidence([string[]]$xr,[string[]]$re) {
    $x=$xr -join [Environment]::NewLine
    $r=$re -join [Environment]::NewLine
    $pairs=[regex]::Matches($x,'(?m)^\[\s*(\d+\.\d+)\s[^\r\n]*?CameraLab stereo: complete pairs (\d+), refresh reuse (\d+), rejected (\d+)')
    $prev=-1.0
    $rates=@()
    $seen=$false
    $reject=0
    foreach($match in $pairs){
        $t=[double]::Parse($match.Groups[1].Value,[Globalization.CultureInfo]::InvariantCulture)
        $n=[int]$match.Groups[2].Value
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
    [pscustomobject][ordered]@{
        PICO=($x -match "xrbridge: runtime 'PICO XR Runtime'")
        VRPlugin=($r -match 'Loaded .*DD2VR_reframework_ready\.dll')
        Reconstructed=($x -match 'recon: eye images shown [1-9]\d*, built from a new picture [1-9]\d*')
        AER=($x -match 'camera: mode aer,.*eyes drawn: [LR]{4}')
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
        RejectedPairs=$reject
        CleanVRShutdown=($x -match 'SESSION END \(clean exit\)')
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
            $xr=@(Select-String -LiteralPath $dd -Pattern 'xrbridge: runtime|camera: mode aer|Holoport: |CameraLab stereo: complete pairs|Orbit audit: IPD|SESSION END' -Encoding UTF8|ForEach-Object {$_.Line})
        }
        if((Test-Path -LiteralPath $rf) -and (Get-Item -LiteralPath $rf).LastWriteTimeUtc -ge $since){
            $re=@(Select-String -LiteralPath $rf -Pattern '\[quest_sync\]|coop_controller\.lua|DD2VR_reframework_ready\.dll|link up \(welcome received\)|coop_ready UP|deferred init complete|save_profile\] .*error|Choose a save profile in the launcher|\[error\] \[save_profile\]|deferred_init ERROR|coop.*\.lua:\d+:' -Encoding UTF8|ForEach-Object {
                $line=$_.Line
                if($line -match '^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)'){
                    $d=[datetime]::ParseExact($Matches[1],'yyyy-MM-dd HH:mm:ss',[Globalization.CultureInfo]::InvariantCulture)
                    if($d.ToUniversalTime() -ge $since.AddSeconds(-1)){$line}
                }
            })
        }
        $stats=Read-VREvidence $xr $re
        function Format-Evidence([bool]$flag){if($flag){'有记录'}else{'未确认'}}
        $lines=@(
           "联机 VR 最近一次启动  $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
           "PICO XR 运行时    $(Format-Evidence $stats.PICO)"
           "VR 加载插件       $(Format-Evidence $stats.VRPlugin)"
           "深度重建双眼      $(Format-Evidence $stats.Reconstructed)"
           "交替眼渲染          $(Format-Evidence $stats.AER)"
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
           "VR 正常结束       $(Format-Evidence $stats.CleanVRShutdown)"
        )
        if($stats.NeedsProfile){$lines+='联机未就绪。请使用 PlayVR.cmd 并在 DD2gether 选择角色档案后启动。'}
        if($null -ne $stats.MedianNewPairsPerSec){$lines+="每秒新画面对的中位数为 $($stats.MedianNewPairsPerSec)。包含片头和过渡场景，无法单独反映实玩帧率。"}
        $lines+='本次启动日志中没有找到的项目显示为未确认。中继应答和联机就绪都不能证明朋友已加入或画面舒适。'
        $lines|Set-Content -LiteralPath "$outDir\VR-Status.txt" -Encoding UTF8
        $lines
    }catch{Write-Warning '本轮诊断信息不完整。继续还原单机文件。'}
}
