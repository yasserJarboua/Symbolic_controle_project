@echo off
rem Builds plot_viewer.exe with MSVC and the Qt 6 that ships with miniforge.
rem Edit the two paths below if Qt or Visual Studio live elsewhere.
setlocal
set QTDIR=C:\Users\PC\miniforge3\Library
set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

call %VCVARS% >nul || (echo Could not set up MSVC & exit /b 1)
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /permissive- /Zc:__cplusplus /MD ^
   /I"%QTDIR%\include\qt6" /I"%QTDIR%\include\qt6\QtCore" ^
   /I"%QTDIR%\include\qt6\QtGui" /I"%QTDIR%\include\qt6\QtWidgets" ^
   plot_viewer.cpp /Fe:plot_viewer.exe ^
   /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /LIBPATH:"%QTDIR%\lib" Qt6Core.lib Qt6Gui.lib Qt6Widgets.lib
if errorlevel 1 exit /b 1
del plot_viewer.obj 2>nul
echo Built plot_viewer.exe
