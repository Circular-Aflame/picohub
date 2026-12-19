@echo off
where pwsh.exe >nul 2>nul
if errorlevel 1 (
  echo Install PowerShell 7.2 or newer first. See README.md.
  pause
  exit /b 1
)
pwsh.exe -NoProfile -File "%~dp0Setup.ps1"
pause
