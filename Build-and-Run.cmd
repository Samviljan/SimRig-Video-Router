@echo off
cd /d "%~dp0"
call Build.cmd
if errorlevel 1 (
  pause
  exit /b 1
)
start "SimRig Video Router" "%~dp0bin\SimRigVideoRouter.exe"
