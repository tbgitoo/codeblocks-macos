@echo off
setlocal
cd /d "%~dp0"

set CXX=D:\msys64\mingw64\bin\g++.exe
if not exist "%CXX%" set CXX=g++

"%CXX%" -O2 -std=c++17 -Wall -Wextra -o mode_setup_child.exe mode_setup_child.cpp || exit /b 1
"%CXX%" -O2 -std=c++17 -Wall -Wextra -o mode_inspect_child.exe mode_inspect_child.cpp || exit /b 1
"%CXX%" -O2 -std=c++17 -Wall -Wextra -o sequential_mode_parent.exe parent_host.cpp -lkernel32 || exit /b 1

echo Build OK: sequential_mode_parent.exe mode_setup_child.exe mode_inspect_child.exe
exit /b 0