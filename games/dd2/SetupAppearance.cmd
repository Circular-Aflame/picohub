@echo off
where pwsh.exe >nul 2>nul
if errorlevel 1 (
  echo PowerShell 7.2 or newer required.
  pause
  exit /b 1
)
pwsh.exe -NoProfile -File "%~dp0appearance\Install.ps1" -Interactive
set result=%errorlevel%
pause
exit /b %result%
