@echo off
setlocal
cd /d "%~dp0"

set CXX=D:\msys64\mingw64\bin\g++.exe
if not exist "%CXX%" set CXX=g++

"%CXX%" -g -O0 -std=c++17 -Wall -Wextra ^
    -o gdb_suspended_start_inferior.exe gdb_suspended_start_inferior.cpp || exit /b 1

"%CXX%" -g -O0 -std=c++17 -Wall -Wextra ^
    -o gdb_suspended_start_parent.exe gdb_suspended_start_parent.cpp || exit /b 1

echo Build OK: gdb_suspended_start_parent.exe gdb_suspended_start_inferior.exe
exit /b 0