@echo off
setlocal
cd /d "%~dp0"

set CXX=D:\msys64\mingw64\bin\g++.exe
if not exist "%CXX%" set CXX=g++

"%CXX%" -O2 -std=c++17 -Wall -Wextra -municode -o cb_job_object_grandchild.exe cb_job_object_grandchild.cpp || exit /b 1
"%CXX%" -O2 -std=c++17 -Wall -Wextra -municode -o job_object_helper.exe job_object_helper.cpp || exit /b 1
"%CXX%" -O2 -std=c++17 -Wall -Wextra -municode -o job_object_parent.exe job_object_parent.cpp -lkernel32 || exit /b 1

echo Build OK: job_object_parent.exe job_object_helper.exe cb_job_object_grandchild.exe
exit /b 0