@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>nul
if not errorlevel 1 goto compile
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT goto missing
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 goto failed
:compile
if not exist bin mkdir bin
rc.exe /nologo /fo bin\SimRigVideoRouter.res src\version.rc
if errorlevel 1 goto failed
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /MT /Fo:bin\ /Fe:bin\SimRigVideoRouter.exe src\main.cpp bin\SimRigVideoRouter.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64 d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib comdlg32.lib shell32.lib comctl32.lib ole32.lib uuid.lib advapi32.lib
if errorlevel 1 goto failed
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /MT /Fo:bin\ /Fe:bin\GeometryTests.exe tests\geometry_test.cpp
if errorlevel 1 goto failed
bin\GeometryTests.exe
if errorlevel 1 goto failed
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /MT /Fo:bin\ /Fe:bin\SettingsTests.exe tests\settings_test.cpp
if errorlevel 1 goto failed
bin\SettingsTests.exe
if errorlevel 1 goto failed
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /MT /Fo:bin\ /Fe:bin\ProfileTests.exe tests\profile_paths_test.cpp
if errorlevel 1 goto failed
bin\ProfileTests.exe
if errorlevel 1 goto failed
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /MT /Fo:bin\ /Fe:bin\BridgeTests.exe tests\simhub_bridge_test.cpp
if errorlevel 1 goto failed
bin\BridgeTests.exe
if errorlevel 1 goto failed
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /MT /Fo:bin\ /Fe:bin\ShaderTests.exe tests\shader_test.cpp /link d3dcompiler.lib
if errorlevel 1 goto failed
bin\ShaderTests.exe
if errorlevel 1 goto failed
echo.
echo Build OK: SimRig Video Router 1.2.0 - bin\SimRigVideoRouter.exe
exit /b 0
:missing
echo Microsoft Visual C++ x64 compiler not found.
echo Install Visual Studio Build Tools with Desktop development with C++ and Windows 10/11 SDK.
echo Then run Build.cmd again.
exit /b 1
:failed
echo Build failed. Review the messages above.
exit /b 1
