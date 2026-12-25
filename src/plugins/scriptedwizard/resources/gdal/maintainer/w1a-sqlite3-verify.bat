@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem W1A: native MinGW SQLite 3.55.0 install under %%LOCALAPPDATA%%\codeblocks
rem Mirrors ConfigureWinDep(sqlite3) paths and checks from versioning_plan_v4_12_1.md

set "REPO_ROOT=%~dp0..\..\..\..\..\.."
for %%I in ("%REPO_ROOT%") do set "REPO_ROOT=%%~fI"

set "MINGW_BIN=D:\Program Files\CodeBlocks\MinGW\bin"
if not exist "%MINGW_BIN%\gcc.exe" (
  echo FAIL: Code::Blocks MinGW not found at %MINGW_BIN%
  exit /b 1
)

set "GCC=%MINGW_BIN%\gcc.exe"
set "GXX=%MINGW_BIN%\g++.exe"
set "MAKE=%MINGW_BIN%\mingw32-make.exe"
set "CMAKE=%MINGW_BIN%\cmake.exe"
if not exist "%CMAKE%" set "CMAKE=cmake"

set "PIN=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\sqlite-3.55.0-amalgamation.pin.txt"
set "ADAPTER=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\sqlite3-cmake"
for /f "usebackq tokens=1,* delims==" %%A in ("%PIN%") do (
  if /I "%%A"=="url" set "ZIP_URL=%%B"
  if /I "%%A"=="sha256" set "PIN_SHA256=%%B"
  if /I "%%A"=="zip_inner_dir" set "ZIP_INNER=%%B"
)

if not defined LOCALAPPDATA (
  echo FAIL: LOCALAPPDATA is empty
  exit /b 1
)

set "CB_ROOT=%LOCALAPPDATA%\codeblocks"
set "SRC=%CB_ROOT%\sqlite-3.55.0-source"
set "BUILD=%SRC%\build-codeblocks"
set "INSTALL=%CB_ROOT%\sqlite-3.55.0"
set "STAGE=%TEMP%\cb-w1a-sqlite3.zip"

echo === W1A SQLite configure ===
echo GCC: %GCC%
"%GCC%" -dumpmachine
"%GCC%" -dumpversion

if not exist "%SRC%\sqlite3.c" (
  echo Fetching %ZIP_URL%
  powershell -NoProfile -Command ^
    "$ErrorActionPreference='Stop'; Invoke-WebRequest -Uri '%ZIP_URL%' -OutFile '%STAGE%' -UseBasicParsing; if ((Get-FileHash -Algorithm SHA256 '%STAGE%').Hash -ne '%PIN_SHA256%') { throw 'SHA256 mismatch' }"
  if errorlevel 1 exit /b 1
  if not exist "%SRC%" mkdir "%SRC%"
  powershell -NoProfile -Command ^
    "$ErrorActionPreference='Stop'; Expand-Archive -Path '%STAGE%' -DestinationPath '%TEMP%\cb-w1a-sqlite3-extract' -Force; Copy-Item -Force '%TEMP%\cb-w1a-sqlite3-extract\%ZIP_INNER%\*' '%SRC%\'"
  if errorlevel 1 exit /b 1
)

if not exist "%ADAPTER%\CMakeLists.txt" (
  echo FAIL: CMake adapter missing at %ADAPTER%
  exit /b 1
)

if not exist "%BUILD%" mkdir "%BUILD%"

set "SRC_FWD=%SRC:\=/%"
set "BUILD_FWD=%BUILD:\=/%"
set "INSTALL_FWD=%INSTALL:\=/%"
set "GCC_FWD=%GCC:\=/%"
set "GXX_FWD=%GXX:\=/%"
set "MAKE_FWD=%MAKE:\=/%"
set "ADAPTER_FWD=%ADAPTER:\=/%"

"%CMAKE%" -S "%ADAPTER_FWD%" -B "%BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%INSTALL_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DSQLITE3_AMALGAMATION_DIR="%SRC_FWD%"
if errorlevel 1 exit /b 1

echo === W1A reuse configure (expect cache hit) ===
set "SRC_FWD=%SRC:\=/%"
set "BUILD_FWD=%BUILD:\=/%"
set "INSTALL_FWD=%INSTALL:\=/%"
set "GCC_FWD=%GCC:\=/%"
set "GXX_FWD=%GXX:\=/%"
set "MAKE_FWD=%MAKE:\=/%"
set "ADAPTER_FWD=%ADAPTER:\=/%"

"%CMAKE%" -S "%ADAPTER_FWD%" -B "%BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%INSTALL_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DSQLITE3_AMALGAMATION_DIR="%SRC_FWD%"

"%CMAKE%" --build "%BUILD%" --parallel
if errorlevel 1 exit /b 1

"%CMAKE%" --install "%BUILD%"
if errorlevel 1 exit /b 1

echo === Artifact checks ===
set "FAIL=0"
for %%F in ("%INSTALL%\include\sqlite3.h" "%INSTALL%\lib\libsqlite3.dll.a" "%INSTALL%\bin\sqlite3.dll" "%INSTALL%\bin\sqlite3.exe") do (
  if not exist %%F (
    echo MISSING %%F
    set "FAIL=1"
  )
)
if "%FAIL%"=="1" exit /b 1

echo === sqlite3.exe -version ===
"%INSTALL%\bin\sqlite3.exe" -version

echo === DB smoke test ===
set "DB=%TEMP%\cb-w1a-sqlite3-test.db"
del /q "%DB%" 2>nul
"%INSTALL%\bin\sqlite3.exe" "%DB%" "CREATE TABLE t(v INTEGER); INSERT INTO t VALUES(42); SELECT v FROM t;"
if errorlevel 1 exit /b 1

echo === Link test ===
set "LINK_SRC=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\maintainer\w1a-sqlite-link.c"
set "LINK_EXE=%TEMP%\cb-w1a-sqlite-link.exe"

"%GCC%" "%LINK_SRC%" -I"%INSTALL%\include" -L"%INSTALL%\lib" -lsqlite3 -o "%LINK_EXE%"
if errorlevel 1 exit /b 1
set "PATH=%INSTALL%\bin;%PATH%"
"%LINK_EXE%"
if errorlevel 1 exit /b 1

echo === DepInstalled-style probe (complete install) ===
call :DepInstalledProbe "%INSTALL%"
if errorlevel 1 exit /b 1

echo === Incomplete install probe (expect missing exe) ===
if exist "%INSTALL%\bin\sqlite3.exe.bak" del "%INSTALL%\bin\sqlite3.exe.bak"
ren "%INSTALL%\bin\sqlite3.exe" sqlite3.exe.bak
call :DepInstalledProbe "%INSTALL%"
if not errorlevel 1 (
  echo FAIL: incomplete install was not detected
  ren "%INSTALL%\bin\sqlite3.exe.bak" sqlite3.exe
  exit /b 1
)
ren "%INSTALL%\bin\sqlite3.exe.bak" sqlite3.exe

echo === Source pin SHA256 (if zip present) ===
if exist "%STAGE%" (
  powershell -NoProfile -Command ^
    "if ((Get-FileHash -Algorithm SHA256 '%STAGE%').Hash -ne '%PIN_SHA256%') { exit 1 }"
  if errorlevel 1 (
    echo FAIL: staged zip SHA256 mismatch
    exit /b 1
  )
)

echo W1A SQLite verification PASS
exit /b 0

rem Mirrors DepInstalled(sqlite3) checks in wincmake.cpp
:DepInstalledProbe
set "P=%~1"
if not exist "%P%\include\sqlite3.h" (
  echo INCOMPLETE: include\sqlite3.h missing under %P%
  exit /b 1
)
if not exist "%P%\lib\libsqlite3.dll.a" (
  echo INCOMPLETE: lib\libsqlite3.dll.a missing under %P%
  exit /b 1
)
if not exist "%P%\bin\sqlite3.dll" (
  echo INCOMPLETE: bin\sqlite3.dll missing under %P%
  exit /b 1
)
if not exist "%P%\bin\sqlite3.exe" (
  echo INCOMPLETE: bin\sqlite3.exe missing under %P%
  exit /b 1
)
exit /b 0