@echo off

setlocal
cd /d "%~dp0"

set GPP=g++
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"

set FLAGS=-std=c++17 -O3 -march=native -Wall -Wextra -static
set SOURCES=local_table.cpp safety_controller.cpp

echo Building challenge.exe ...
"%GPP%" %FLAGS% -I. %SOURCES% main.cpp -o challenge.exe || goto :error

echo Done.
exit /b 0

:error
echo Build FAILED.
exit /b 1
