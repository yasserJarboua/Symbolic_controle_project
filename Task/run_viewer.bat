@echo off
setlocal
set QTDIR=C:\Users\PC\miniforge3\Library
set PATH=%QTDIR%\bin;%PATH%
set QT_PLUGIN_PATH=%QTDIR%\lib\qt6\plugins
cd /d "%~dp0"

echo %* | findstr /c:"--save" >nul
if %errorlevel%==0 (
    "%~dp0plot_viewer.exe" %*
) else (
    start "" "%~dp0plot_viewer.exe" %*
    echo Viewer window opened: "Closed-loop trajectories". Close it when done.
)
