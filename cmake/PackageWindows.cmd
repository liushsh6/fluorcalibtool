@echo off
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"

powershell.exe ^
    -NoLogo ^
    -NoProfile ^
    -NonInteractive ^
    -ExecutionPolicy Bypass ^
    -File "%SCRIPT_DIR%CleanCpackStaging.ps1"

if errorlevel 1 (
    echo [ERROR] Failed to clean the previous CPack staging directory.
    exit /b 1
)

powershell.exe ^
    -NoLogo ^
    -NoProfile ^
    -NonInteractive ^
    -ExecutionPolicy Bypass ^
    -File "%SCRIPT_DIR%PrepareWindowsRedist.ps1" ^
    -OutputPath "%SCRIPT_DIR%..\build\windows-release\_prereqs\VC_redist.x64.exe"

if errorlevel 1 (
    echo [ERROR] Failed to prepare Microsoft VC++ Redistributable.
    exit /b 1
)

call "%SCRIPT_DIR%RunWithMsvc.cmd" cpack --preset windows-release
set "RESULT=%ERRORLEVEL%"

if not "%RESULT%"=="0" (
    echo [ERROR] Windows packaging failed with exit code %RESULT%.
)

exit /b %RESULT%
