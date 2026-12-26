@echo off
setlocal
cd /d "%~dp0.."
set "ARCH=%~1"
if /i "%ARCH%"=="x64" (set "VCARCH=x64") else if /i "%ARCH%"=="x86" (set "VCARCH=x64_x86") else (echo Usage: Build-Engine.cmd x64 or x86 & exit /b 1)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" %VCARCH%
if errorlevel 1 exit /b 1
set "OUT=simhub\bin\Engine\%ARCH%"
if not exist "%OUT%" mkdir "%OUT%"
cl.exe /nologo /std:c++20 /Zc:char8_t- /EHsc /O2 /W4 /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /DSVR_EMBEDDED /I"%WindowsSdkDir%Include\%WindowsSDKVersion%\cppwinrt" /MT /LD /Fo:"%OUT%\engine.obj" src\main.cpp /link /OUT:"%OUT%\SimRigVideoRouter.Engine.dll" d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib comdlg32.lib shell32.lib comctl32.lib ole32.lib uuid.lib advapi32.lib windowsapp.lib runtimeobject.lib
if errorlevel 1 exit /b 1
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /MT /Fo:"%OUT%\smoke.obj" /Fe:"%OUT%\EmbeddedSmoke.exe" tests\embedded_smoke.cpp /link user32.lib
if errorlevel 1 exit /b 1
if "%GITHUB_ACTIONS%"=="true" (
    "%OUT%\EmbeddedSmoke.exe" "%CD%\%OUT%\SimRigVideoRouter.Engine.dll"
    if errorlevel 1 exit /b 1
)
exit /b 0
