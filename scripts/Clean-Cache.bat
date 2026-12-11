@echo off
powershell.exe -NoLogo -NoProfile -File "%~dp0Clean-Cache.ps1" %*
exit /b %errorlevel%
