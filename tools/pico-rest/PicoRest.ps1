#Requires -Version 5.1
param(
    [ValidateSet('start', 'status', 'stop', 'remove')][string]$Action,
    [string]$AdbPath,
    [string]$Serial
)

$ErrorActionPreference = 'Stop'
$message = @{
    waiting = '联动已启动。保持躺卧时，先关闭再打开系统「躺下使用」。'
    ready = '联动已就绪。躺好后打开系统「躺下使用」。'
    rotation = '正在使用 3DoF。请保持原地，起身前先退出躺下使用并确认定位恢复。'
    switching = '正在切换定位，请保持原地。'
    restoring = '正在恢复定位，请保持原地。'
    restored = '联动已恢复位置追踪。起身前请在系统里确认。'
    manual = '已保留手动定位设置。'
    standby = '头显休眠或状态暂不可读，联动已暂停。'
    stopped = '联动已停用。'
    removed = '独立联动已卸载。'
    absent = '头显上没有独立联动。'
    restart = '联动进程未运行。连接头显后再选「安装或启动」。'
    managed = '已由 PICO Studio 或 PICO 1 管理。请用现有的躺卧联动开关。'
    recover = '尚未确认恢复定位。请保持原地，退出躺下使用，在系统设置中开启定位追踪，再选「停用」或「卸载」。'
    restore_pending = '仍在等待恢复。请保持原地，在系统确认定位，再运行「查看状态」。'
    unsupported = '此型号或固件尚未验证，未启用联动。'
    failed = '系统未完成切换，请在头显确认定位。'
    busy = '联动正在处理另一项操作，请稍后重试。'
    invalid_package = '安装包无效，请重新下载并完整解压。'
    storage_error = '无法写入头显的联动文件。'
    start_error = '守护进程没有启动，请检查设备状态。'
}

function Pack-ShellFile([string]$Name) {
    $path = Join-Path $PSScriptRoot $Name
    $scriptText = [IO.File]::ReadAllText($path).Replace("`r", '')
    [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($scriptText))
}

try {
    if (!$Action) {
        Write-Host "PICO 躺卧联动`n`n1  安装或启动`n2  查看状态`n3  停用`n4  卸载`n0  退出`n"
        $Action = @{'1'='start'; '2'='status'; '3'='stop'; '4'='remove'}[(Read-Host '请选择')]
        if (!$Action) { exit 0 }
        if ($Action -eq 'start') {
            Write-Host '联动会在躺卧时暂时关闭位置追踪，安全边界和碰撞提醒可能不可用。'
            Write-Host '只在原地躺卧时使用。起身前退出躺下使用，并确认定位和边界恢复。'
            if ((Read-Host '确认启用？输入 Y 继续') -ne 'y') { exit 0 }
        }
    }

    if (!$AdbPath) {
        $bundledLocation = Join-Path $PSScriptRoot 'platform-tools\adb.exe'
        if (Test-Path -LiteralPath $bundledLocation -PathType Leaf) {
            $AdbPath = $bundledLocation
        } else {
            $AdbPath = (Get-Command adb.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
        }
    }
    if (!$AdbPath) { throw '找不到 ADB。请按 README 下载官方 Platform-Tools 并解压到本目录。' }

    $deviceList = & $AdbPath devices
    if ($LASTEXITCODE -ne 0) { throw 'ADB 无法列出设备，请检查 Platform-Tools。' }
    $online = @($deviceList | ForEach-Object {
        if ($_ -match '^([^\s]+)\s+device\s*$') { $Matches[1] }
    })
    if (!$online.Count) { throw '没有已授权的设备。请连接数据线，并在头显允许 USB 调试。' }
    if (!$Serial -and $online.Count -gt 1) {
        for ($index = 0; $index -lt $online.Count; $index++) { Write-Host "$($index + 1)  $($online[$index])" }
        $selected = 0
        if (![int]::TryParse((Read-Host '请输入目标头显的序号'), [ref]$selected) -or
            $selected -lt 1 -or $selected -gt $online.Count) { throw '未选中设备。' }
        $Serial = $online[$selected - 1]
    }
    if (!$Serial) { $Serial = $online[0] }
    if ($Serial -cnotin $online -or $Serial.StartsWith('-')) { throw '所选设备当前不可用。' }
    $model = & $AdbPath -s $Serial shell getprop ro.product.model
    if ($LASTEXITCODE -ne 0 -or $model -ne 'B3110') { throw '所选设备不是已验证的 B3110 头显。' }

    $manager = Pack-ShellFile 'device.sh'
    $remoteCommand = "echo $manager | base64 -d | sh -s $Action"
    if ($Action -eq 'start') { $remoteCommand += ' ' + (Pack-ShellFile 'guard.sh') }
    $result = & $AdbPath -s $Serial shell $remoteCommand
    $code = $LASTEXITCODE
    foreach ($line in $result) {
        $value = $line.Trim()
        if ($message.ContainsKey($value)) { Write-Host $message[$value] }
        elseif ($value -eq 'tracking=6DoF') { Write-Host '位置追踪：6DoF（已开启）' }
        elseif ($value -eq 'tracking=3DoF') { Write-Host '位置追踪：3DoF（已关闭）' }
        elseif ($value -eq 'tracking=unknown') { Write-Host '位置追踪：无法确认，请在头显系统设置查看。' }
    }
    if ($code -ne 0) {
        if (!$result) { Write-Host '头显操作未确认，请重连后查看状态。' }
        exit 1
    }
} catch {
    Write-Host $_.Exception.Message
    exit 1
}
