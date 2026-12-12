@echo off
setlocal
set "K1_COMPACT_LAUNCHER=%~dp0platforms\out\lazy-models\candidate\KotOR-CE.exe"
if not exist "%K1_COMPACT_LAUNCHER%" (
    echo Prepare the standard compact package first.
    set "K1_EXIT=1"
    goto failed
)
set "K1_PROFILE=%~dp0platforms\out\lazy-models\candidate\user-data"
if exist "%K1_PROFILE%\mods\" goto import_mods
if not exist "%K1_PROFILE%\imported-override\" goto launch
:import_mods
python "%~dp0platforms\tools\import-k1-mods.py" "%K1_PROFILE%"
set "K1_EXIT=%errorlevel%"
if not "%K1_EXIT%"=="0" goto failed
:launch
echo Starting the KotOR:CE developer build.
echo Keep this window open while the launcher validates game data. The first run after a storage update can take a few minutes.
start "" /wait "%K1_COMPACT_LAUNCHER%" --developer %*
set "K1_EXIT=%errorlevel%"
if "%K1_EXIT%"=="0" exit /b 0
:failed
echo Developer startup exited with code %K1_EXIT%.
if "%~1"=="" pause
exit /b %K1_EXIT%
