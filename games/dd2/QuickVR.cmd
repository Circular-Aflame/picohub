@echo off
pwsh.exe -STA -NoProfile -File "%~dp0QuickVR.ps1"
if errorlevel 1 pause
