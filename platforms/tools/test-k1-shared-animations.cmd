@echo off
setlocal
set "K1_PLAYTEST_PWSH=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\powershell\pwsh.exe"
where pwsh.exe >nul 2>&1
if not errorlevel 1 set "K1_PLAYTEST_PWSH=pwsh.exe"
if "%K1_PLAYTEST_PWSH%"=="pwsh.exe" goto run
if not exist "%K1_PLAYTEST_PWSH%" (
    echo PowerShell 7 was not found. Run this playtest from a PowerShell 7 window.
    exit /b 1
)
:run
"%K1_PLAYTEST_PWSH%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0test-k1-shared-animations.ps1" %*
exit /b %errorlevel%
