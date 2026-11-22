@echo off
REM build.bat - builds challenge.exe with g++ (MSYS2 UCRT64).
REM Usage: double-click, or run "build.bat" from this folder.

setlocal
cd /d "%~dp0"

REM The compiler's own DLLs live next to g++.exe: put that folder on PATH,
REM otherwise g++ fails silently when started outside the MSYS2 shell.
set GPP=g++
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"

set FLAGS=-std=c++17 -O3 -march=native -fopenmp -Wall -Wextra -static
set SOURCES=local_table.cpp factored_controller.cpp explicit_controller.cpp matrix_free.cpp

echo Building challenge.exe ...
"%GPP%" %FLAGS% -I. %SOURCES% main.cpp -o challenge.exe || goto :error

echo Done.
exit /b 0

:error
echo Build FAILED.
exit /b 1
