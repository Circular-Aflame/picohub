#Requires -Version 7.2
param([Parameter(Mandatory)][string]$Toolchain,[Parameter(Mandatory)][string]$Build)
$ErrorActionPreference='Stop'
$src=Join-Path $Build 'source\DD2VR-1.0.0-beta70-source\src'
$pkg=Split-Path -Parent $PSScriptRoot
$work=New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("DD2-JointTest-"+[guid]::NewGuid().ToString("N")))
$old=$env:LOCALAPPDATA
try{
    $env:LOCALAPPDATA=$work.FullName
    @('0.15 0 0 4.5','0.1 0.1 3 1','0 0 3 1','0 0 3 1','0 0 3 1') | Set-Content "$work\DD2VR-Layout-v1.txt" -Encoding ascii
    & "$Toolchain\bin\g++.exe" -std=c++17 -DNOMINMAX -O2 -static "-I$pkg\overlay" "-I$src" "$PSScriptRoot\test.cpp" -o "$work\test.exe"
    if($LASTEXITCODE){throw 'Compile failed'}
    & "$work\test.exe"
    if($LASTEXITCODE){throw 'Camera or layout tests failed'}
    & "$Toolchain\bin\g++.exe" -std=c++17 -DNOMINMAX -O2 -static "-I$pkg\overlay" "-I$src" "$PSScriptRoot\Still49.cpp" -o "$work\dialogue.exe"
    if($LASTEXITCODE){throw 'Dialogue tests did not compile'}
    & "$work\dialogue.exe"
    if($LASTEXITCODE){throw 'Dialogue, HUD or pair guard failure'}
    $objects=@('MenuHighlight','scan','safetyhook','Zydis'|ForEach-Object{Join-Path $Build "$_.o"})
    & "$Toolchain\bin\g++.exe" -std=c++23 -O2 -static "-I$src" "$PSScriptRoot\Fixture.cpp" "$PSScriptRoot\Fixture.S" @objects -o "$work\menu.exe"
    if($LASTEXITCODE){throw 'Menu test compile failed'}
    & "$work\menu.exe"
    if($LASTEXITCODE){throw 'Menu coordinate test failed'}
    & "$PSScriptRoot\Parked.ps1" -Build $Build
    . "$pkg\SessionReport.ps1"
    $hostLog=Read-VREvidence @('Holoport: Joint v8') @('[quest_sync] status role=host ready=true stage=host_sending world=1 rx_packets=0')
    $clientLog=Read-VREvidence @() @('[quest_sync] status role=guest ready=true stage=guest_processing world=1 rx_packets=7','[quest_sync] Applied host dialogue: talk=1 result=3')
    $empty=Read-VREvidence @() @('link up (welcome received)','[quest_sync] status role=guest ready=true stage=guest_processing world=1 rx_packets=0')
    if(!$hostLog.Holo -or !$hostLog.QuestHost -or $hostLog.QuestReceived -or !$clientLog.QuestReceived -or !$clientLog.QuestApplied -or $empty.QuestReceived -or $empty.QuestApplied){throw 'Quest evidence mismatch'}
    $scene=@()
    foreach($time in '10.000','20.000','30.000'){
        $scene+="[$time I] camera: mode stereo, game camera 3.7 m from the Arisen | eyes drawn: LRLRLRLRLRLRLRLR"
        $scene+="[$time I] Twin14: complete pairs 450, refresh reuse 450, rejected 0"
        $scene+="[$time I] xrhost: stats: 90.0 host fps | eye images L 900 R 900 centre 0, flat 0"
    }
    $scene+='upscaler: the game draws the scene at 1728 x 1728 and upscales to 2592 x 2592'
    $report=Read-VREvidence $scene @()
    if($report.PairRate -notmatch '^45 ' -or $report.Scene -ne '1728 x 1728 → 2592 x 2592' -or $report.StereoFault){throw 'Stereo report mismatch'}
    $talk=Read-VREvidence @('Still49: camera held on pass 15','Still49: camera resumed on pass 71','Still49: full pair recovered epoch 10 tick 2521 after 1 drops') @()
    if($talk.DialogueHolds -ne 1 -or $talk.DialogueReturns -ne 1 -or $talk.StereoRecoveries -ne 1){throw 'Dialogue evidence mismatch'}
    if(!(Read-VREvidence @() @('Exception occurred: c0000005','DD2.exe + 0x5253523')).MatchingCampCase){throw 'Crash code missing'}
    if((Read-VREvidence @() @('Exception occurred: c0000005','app.decision.tcondition.CheckOrder.evaluateImpl')).MatchingCampCase){throw 'Do not infer the exception address from a method label'}
    # Check cursor gate markers and the exact tools in the compiled package.
    $dll=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$Build\dxgi.dll"))
    foreach($mark in 'Still49: dialogue rig enabled','Still49: full pair recovered','Still49: spatial element','Space46: PICO already tracked'){
        if(!$dll.Contains($mark)){throw "Build missing $mark"}
    }
    if($dll -match 'PRIVATE BENCH|Anchor49 |Fade49 |Align49 |R49 %|U49 %'){throw 'Simulator instrumentation leaked'}
    & "$Toolchain\bin\g++.exe" -std=c++17 -O2 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -static "-I$pkg\overlay" "$PSScriptRoot\Velocity51.cpp" -o "$work\velocity51.exe" -ld3d12 -ldxgi -ldxguid
    if($LASTEXITCODE){throw 'Velocity test build failed'}
    & "$work\velocity51.exe"
    if($LASTEXITCODE){throw 'Stereo motion or depth guard test failed'}
    if(!$dll.Contains('Velocity51: right DLSS local motion active') -or $dll -match 'Stage51 enter|V51 tick|Temporal50|Flow50:|PH51seq|Lab50|Probe50|Motion50|PH51read|Anchor50 |R49 %'){throw 'Unexpected lab or missing velocity fix'}
    'PASS release markers and simulator exclusion'
    'PASS gameplay rates count new eye pairs only'
    'PASS synthetic quest logs distinguish host, guest and relay only'
}finally{$env:LOCALAPPDATA=$old}
