@echo off
setlocal
if "%~1"=="" (
  start "" powershell.exe -NoLogo -NoProfile -Sta -WindowStyle Hidden -ExecutionPolicy Bypass -File "%~dp0Configurar-SKP.ps1" -Graphical -InstallTools
  exit /b
)
powershell.exe -NoLogo -NoProfile -Sta -ExecutionPolicy Bypass -File "%~dp0Configurar-SKP.ps1" -InstallTools %*
exit /b %ERRORLEVEL%
