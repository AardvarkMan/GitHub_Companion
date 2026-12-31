@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Uninstall-GitHubCompanion.ps1" -Confirm
set "result=%ERRORLEVEL%"
if not "%result%"=="0" echo Uninstallation failed. See the message above.
pause
exit /b %result%
