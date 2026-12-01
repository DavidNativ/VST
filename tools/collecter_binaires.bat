@echo off
rem Copie les .vst3 et .exe compilés par Visual Studio dans un dossier.
rem   Double-clic         : copie dans compiled_latest (à la racine du dépôt)
rem   collecter_binaires.bat D:\Plugins            : copie dans D:\Plugins
rem   collecter_binaires.bat D:\Plugins Debug      : configuration Debug
rem Options supplémentaires : voir tools\collecter_binaires.ps1 (ex. -InstallVst3)
setlocal
set "DEST=%~1"
set "CFG=%~2"
if "%CFG%"=="" set "CFG=Release"
if "%DEST%"=="" (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0collecter_binaires.ps1" -Config %CFG%
) else (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0collecter_binaires.ps1" -Destination "%DEST%" -Config %CFG%
)
if errorlevel 1 (
    echo.
    echo La copie a echoue : voir le message ci-dessus.
)
pause
