@echo off
pwsh.exe -STA -NoProfile -File "%~dp0QuickVR.ps1" -Eye4K
if errorlevel 1 pause
