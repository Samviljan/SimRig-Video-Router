@echo off
setlocal
cd /d "%~dp0"
call Build.cmd
if errorlevel 1 goto failed
powershell.exe -NoLogo -NoProfile -File "%~dp0Package-Release.ps1"
if errorlevel 1 goto failed
echo.
echo Release packages are in the dist folder.
pause
exit /b 0
:failed
echo.
echo Release build failed. Review the error above. No automatic upload was performed.
pause
exit /b 1
