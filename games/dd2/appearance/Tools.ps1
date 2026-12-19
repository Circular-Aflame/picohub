#Requires -Version 7.2
# Source files are read only. Extract just the named members, never archive paths.
$managerPage='https://www.nexusmods.com/dragonsdogma2/mods/1529?tab=files'
$corePage='https://www.nexusmods.com/dragonsdogma2/mods/30?tab=files'
$managerHash='DEFA2B8AB44045A5ECC7C522C3186EF300EAB5918F352BBA3FFD3B97B7E67725'
$hashes=[ordered]@{
    'autorun\CharacterManager.lua'='B3F9D8BD6477B81B6758B420AED5B595EC7D27AE479DF9F6EE0B4FD4D31C8746'
    'plugins\reframework-io-extend.dll'='120540B1FB6CB4908FB393E34C7B1F23493EE4DA2F33537FCBC06118A4F69A68'
    'autorun\Hotkeys\Hotkeys.lua'='88BC64653209CFE4428519DD78476B766B1CC6A4C80CD2454384A732690E6847'
}

function Test-FileHash([string]$File,[string]$Expected){
    (Test-Path -LiteralPath $File -PathType Leaf) -and (Get-FileHash -LiteralPath $File).Hash -eq $Expected
}

function Assert-OrdinaryPath([string]$Path){
    $node=[IO.Path]::GetFullPath($Path)
    while($node){
        if((Test-Path -LiteralPath $node) -and ((Get-Item -Force -LiteralPath $node).Attributes -band [IO.FileAttributes]::ReparsePoint)){
            throw "目标包含链接，请核对路径 $node"
        }
        $node=Split-Path -Parent $node
    }
}

function Find-PicoHub{
    $steam=Get-ItemPropertyValue 'HKCU:\Software\Valve\Steam' SteamPath -ErrorAction SilentlyContinue
    if(!$steam){return}
    $libraries=@($steam;foreach($line in Get-Content -LiteralPath "$steam\steamapps\libraryfolders.vdf" -ErrorAction SilentlyContinue){
        if($line -match '^\s*"path"\s+"([^"]+)"'){$Matches[1].Replace('\\','\')}
    })
    foreach($lib in $libraries|Sort-Object -Unique){
        $path=Join-Path $lib 'steamapps\common\PicoHub-DD2'
        if(Test-Path -LiteralPath "$path\install.json"){(Get-Item -LiteralPath $path).FullName}
    }
}

function Select-LocalPackage([string]$Message,[string]$Filter,[string]$Page){
    Write-Host "$Message  $Page"
    Add-Type -AssemblyName System.Windows.Forms
    $answer=[Windows.Forms.MessageBox]::Show("$Message`n是：打开作者下载页，下载完成后在弹出的窗口选择文件。`n否：直接选择已有文件。取消：保留滑杆工具。", 'PicoHub DD2','YesNoCancel')
    if($answer -eq 'Cancel'){return}
    if($answer -eq 'Yes'){Start-Process $Page}
    $dlg=[Windows.Forms.OpenFileDialog]::new()
    $dlg.Title=$Message
    $dlg.Filter=$Filter
    try{if($dlg.ShowDialog() -eq 'OK'){$dlg.FileName}}finally{$dlg.Dispose()}
}

function Get-HotkeysBytes([string]$Path){
    $file=Get-Item -LiteralPath $Path
    if($file.Extension -eq '.lua'){return ,([IO.File]::ReadAllBytes($file.FullName))}
    if($file.Extension -notin '.7z','.zip','.rar'){throw '请指定 _ScriptCore 压缩包或 Hotkeys.lua'}
    # Windows bsdtar may misread non-ASCII absolute paths. Use a private ASCII basename.
    $tar="$env:SystemRoot\System32\tar.exe"
    $temp=Join-Path ([IO.Path]::GetTempPath()) ('picohub-'+[guid]::NewGuid().ToString('N')+$file.Extension)
    [IO.File]::Copy($file.FullName,$temp)
    try{
        $dir=Split-Path -Parent $temp
        $leaf=Split-Path -Leaf $temp
        Push-Location -LiteralPath $dir
        try{
            $entries=@(& $tar -tf $leaf |Where-Object {$_ -match '(^|[/\\])Hotkeys[/\\]Hotkeys\.lua$'})
            if($LASTEXITCODE -or $entries.Count -ne 1 -or $entries[0] -notmatch '^[\w./ ()-]+$'){
                throw '无法唯一读取 Hotkeys.lua。请自行解压 _ScriptCore 并选择 Hotkeys.lua。'
            }
        }finally{Pop-Location}
        $psi=[Diagnostics.ProcessStartInfo]::new($tar)
        $psi.WorkingDirectory=$dir
        $psi.UseShellExecute=$false
        $psi.CreateNoWindow=$true
        $psi.RedirectStandardOutput=$true
        foreach($arg in '-xOf',$leaf,'--',$entries[0]){$psi.ArgumentList.Add($arg)}
        $proc=[Diagnostics.Process]::Start($psi)
        $stream=[IO.MemoryStream]::new()
        try{
            $proc.StandardOutput.BaseStream.CopyTo($stream)
            $proc.WaitForExit()
            if($proc.ExitCode){throw '请手动解压并选择 Hotkeys.lua'}
            return ,$stream.ToArray()
        }finally{$stream.Dispose();$proc.Dispose()}
    }finally{[IO.File]::Delete($temp)}
}

function Stage-CharacterManager([string]$Stage,[string]$Zip,[string]$Hotkeys){
    $bytes=[IO.File]::ReadAllBytes((Get-Item -LiteralPath $Zip).FullName)
    if([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)) -ne $managerHash){
        throw "Character Manager 文件与 1.3.2 TU4.1 不符，请检查下载版本。$managerPage"
    }
    $archive=[IO.Compression.ZipArchive]::new([IO.MemoryStream]::new($bytes))
    try{
        foreach($part in $hashes.Keys){
            $out=Join-Path $Stage $part
            $null=[IO.Directory]::CreateDirectory((Split-Path $out))
            if($part -eq 'autorun\Hotkeys\Hotkeys.lua'){
                [IO.File]::WriteAllBytes($out,(Get-HotkeysBytes $Hotkeys))
            }else{
                $entry=$archive.GetEntry('reframework/'+$part.Replace('\','/'))
                [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$out)
            }
            if(!(Test-FileHash $out $hashes[$part])){throw "版本校验失败，未安装。$part"}
        }
    }finally{$archive.Dispose()}
}

function Publish-CharacterManager([string]$Stage,[string]$RF){
    $cfg='data\CharacterManager.json'
    $parts=@($hashes.Keys)+@($cfg,'data\CharacterManager')
    foreach($part in $parts){
        $out=Join-Path $RF $part
        Assert-OrdinaryPath $out
        if($hashes.Contains($part) -and (Test-Path -LiteralPath $out) -and !(Test-FileHash $out $hashes[$part])){
            throw "发现不同版本，已保留文件。$part"
        }
    }
    $null=[IO.Directory]::CreateDirectory("$Stage\data")
    $null=[IO.Directory]::CreateDirectory("$RF\data\CharacterManager")
    @{ignoreLoadEquipments=$true;uiScale=1.5;hotkeys=@{showWindowHotkey='NumPad0';loadHotkeyPrefix='NumPad';prevPage='Subtract';nextPage='Add';refresh='Multiply'}}|
        ConvertTo-Json -Depth 4|Set-Content -LiteralPath "$Stage\$cfg" -Encoding utf8NoBOM
    $added=@()
    try{
        foreach($part in 'autorun\Hotkeys\Hotkeys.lua','plugins\reframework-io-extend.dll',$cfg,'autorun\CharacterManager.lua'){
            $out=Join-Path $RF $part
            if(Test-Path -LiteralPath $out){continue}
            $null=[IO.Directory]::CreateDirectory((Split-Path $out))
            [IO.File]::Move("$Stage\$part",$out)
            $added+=$out
        }
        foreach($part in $hashes.Keys){
            if(!(Test-FileHash "$RF\$part" $hashes[$part])){throw "安装后校验失败 $part"}
        }
    }catch{
        foreach($new in $added){[IO.File]::Move($new,(Join-Path $Stage ([IO.Path]::GetRelativePath($RF,$new))))}
        throw
    }
}

function Build-Panel([string]$Stage){
    $compiler="$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    foreach($name in 'Megumin.ini','plan.txt','Megumin-concept.png','README.md','LICENSE-AutoSlider.txt'){
        Copy-Item -LiteralPath "$PSScriptRoot\$name" -Destination $Stage
    }
    & $compiler /nologo /optimize+ /target:winexe "/out:$Stage\DD2Preset.exe" /r:System.Web.Extensions.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll "$PSScriptRoot\Face.cs"
    if($LASTEXITCODE){throw '无法编译 DD2Preset.exe'}
    # The IME can launch long-lived helper processes. Only wait for the actual panel.
    $test=Start-Process -FilePath "$Stage\DD2Preset.exe" -ArgumentList '--self-test' -WindowStyle Hidden -PassThru
    if(!$test.WaitForExit(60000)){throw "面板自检超时，详见 $Stage\test.log"}
    if($test.ExitCode){throw "面板自检未通过，详见 $Stage\test.log"}
}
