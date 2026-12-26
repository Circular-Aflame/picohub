@echo off
setlocal
set "toolDir=%LOCALAPPDATA%\PicoStudioConnect"
set "compiler=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%toolDir%" mkdir "%toolDir%"
"%compiler%" /nologo /codepage:65001 /target:winexe /out:"%toolDir%\StudioConnect.exe" /reference:System.Net.Http.dll /reference:System.Windows.Forms.dll /reference:System.Drawing.dll "%~dp0ConnectCore.cs" "%~dp0Standalone.cs"
if errorlevel 1 (
  pause
  exit /b 1
)
start "" "%toolDir%\StudioConnect.exe"
