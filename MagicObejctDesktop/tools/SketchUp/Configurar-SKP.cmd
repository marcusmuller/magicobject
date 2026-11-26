@echo off
setlocal
powershell.exe -NoLogo -NoProfile -Sta -ExecutionPolicy Bypass -File "%~dp0Configurar-SKP.ps1" -InstallTools %*
set "result=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %result%
