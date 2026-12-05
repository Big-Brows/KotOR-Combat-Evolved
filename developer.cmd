@echo off
setlocal
set "K1_COMPACT_LAUNCHER=%~dp0platforms\out\lazy-models\candidate\KotOR-CE.exe"
if not exist "%K1_COMPACT_LAUNCHER%" (
    echo Prepare the standard compact package first.
    exit /b 1
)
set "K1_PROFILE=%~dp0platforms\out\lazy-models\candidate\user-data"
if exist "%K1_PROFILE%\mods\" goto import_mods
if not exist "%K1_PROFILE%\imported-override\" goto launch
:import_mods
python "%~dp0platforms\tools\import-k1-mods.py" "%K1_PROFILE%"
if errorlevel 1 exit /b %errorlevel%
:launch
start "" /wait "%K1_COMPACT_LAUNCHER%" --developer %*
exit /b %errorlevel%
