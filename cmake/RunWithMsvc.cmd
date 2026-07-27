@echo off
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found.
    echo [ERROR] Please install Visual Studio with Desktop development with C++.
    exit /b 1
)

set "VSINSTALL="

for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" ^
    -latest ^
    -products * ^
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 ^
    -property installationPath`) do (
    set "VSINSTALL=%%I"
)

if not defined VSINSTALL (
    echo [ERROR] Visual Studio with MSVC C++ tools was not found.
    exit /b 1
)

call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" ^
    -arch=x64 ^
    -host_arch=x64

if errorlevel 1 (
    echo [ERROR] Failed to initialize MSVC environment.
    exit /b 1
)

%*

exit /b %errorlevel%