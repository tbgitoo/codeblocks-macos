@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem W1B: native MinGW PROJ 9.6.2 after W1A SQLite 3.55.0

set "REPO_ROOT=%~dp0..\..\..\..\..\.."
for %%I in ("%REPO_ROOT%") do set "REPO_ROOT=%%~fI"

set "MINGW_BIN=D:\Program Files\CodeBlocks\MinGW\bin"
set "MINGW_ROOT=D:\Program Files\CodeBlocks\MinGW"
if not exist "%MINGW_BIN%\gcc.exe" (
  echo FAIL: Code::Blocks MinGW not found at %MINGW_BIN%
  exit /b 1
)

set "GCC=%MINGW_BIN%\gcc.exe"
set "GXX=%MINGW_BIN%\g++.exe"
set "MAKE=%MINGW_BIN%\mingw32-make.exe"
set "CMAKE=%MINGW_BIN%\cmake.exe"

set "PIN=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\proj-9.6.2-git.pin.txt"
for /f "usebackq tokens=1,* delims==" %%A in ("%PIN%") do (
  if /I "%%A"=="url" set "GIT_URL=%%B"
  if /I "%%A"=="tag" set "GIT_TAG=%%B"
  if /I "%%A"=="commit" set "PIN_COMMIT=%%B"
)

if not defined LOCALAPPDATA (
  echo FAIL: LOCALAPPDATA is empty
  exit /b 1
)

set "CB_ROOT=%LOCALAPPDATA%\codeblocks"
set "SQLITE_INST=%CB_ROOT%\sqlite-3.55.0"
set "SRC=%CB_ROOT%\proj-9.6.2-source"
set "BUILD=%SRC%\build-codeblocks"
set "INSTALL=%CB_ROOT%\proj-9.6.2"

echo === W1B PROJ configure ===
echo GCC: %GCC%
"%GCC%" -dumpmachine
"%GCC%" -dumpversion

call :DepInstalledSqlite "%SQLITE_INST%"
if errorlevel 1 exit /b 1

if not exist "%SRC%\CMakeLists.txt" (
  echo Cloning PROJ %GIT_TAG% from %GIT_URL%
  if exist "%SRC%" rmdir /s /q "%SRC%"
  git clone --branch "%GIT_TAG%" --depth 1 "%GIT_URL%" "%SRC%"
  if errorlevel 1 exit /b 1
  pushd "%SRC%"
  for /f %%H in ('git rev-parse HEAD') do set "HEAD=%%H"
  popd
  echo Cloned commit: !HEAD!
  if /I not "!HEAD!"=="%PIN_COMMIT%" (
    echo WARN: HEAD !HEAD! differs from pin %PIN_COMMIT%
  )
)

set "SQL_FWD=%SQLITE_INST:\=/%"
set "INST_FWD=%INSTALL:\=/%"
set "BUILD_FWD=%BUILD:\=/%"
set "SRC_FWD=%SRC:\=/%"
set "MINGW_FWD=%MINGW_ROOT:\=/%"
set "GCC_FWD=%GCC:\=/%"
set "GXX_FWD=%GXX:\=/%"
set "MAKE_FWD=%MAKE:\=/%"

if not exist "%BUILD%" mkdir "%BUILD%"

"%CMAKE%" -S "%SRC_FWD%" -B "%BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%INST_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DCMAKE_PREFIX_PATH="%MINGW_FWD%;%SQL_FWD%" ^
  -DSQLite3_INCLUDE_DIR="%SQL_FWD%/include" ^
  -DSQLite3_LIBRARY="%SQL_FWD%/lib/libsqlite3.dll.a" ^
  -DEXE_SQLITE3="%SQL_FWD%/bin/sqlite3.exe" ^
  -DENABLE_TIFF=OFF ^
  -DENABLE_CURL=OFF ^
  -DBUILD_PROJSYNC=OFF ^
  -DBUILD_TESTING=OFF
if errorlevel 1 exit /b 1

echo === W1B reuse configure ===
"%CMAKE%" -S "%SRC_FWD%" -B "%BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%INST_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DCMAKE_PREFIX_PATH="%MINGW_FWD%;%SQL_FWD%" ^
  -DSQLite3_INCLUDE_DIR="%SQL_FWD%/include" ^
  -DSQLite3_LIBRARY="%SQL_FWD%/lib/libsqlite3.dll.a" ^
  -DEXE_SQLITE3="%SQL_FWD%/bin/sqlite3.exe" ^
  -DENABLE_TIFF=OFF ^
  -DENABLE_CURL=OFF ^
  -DBUILD_PROJSYNC=OFF ^
  -DBUILD_TESTING=OFF

"%CMAKE%" --build "%BUILD%" --parallel
if errorlevel 1 exit /b 1

"%CMAKE%" --install "%BUILD%"
if errorlevel 1 exit /b 1

echo === Artifact checks ===
call :DepInstalledProj "%INSTALL%"
if errorlevel 1 exit /b 1

echo === PROJ runtime (PATH includes SQLite + PROJ bin) ===
set "PATH=%SQLITE_INST%\bin;%INSTALL%\bin;%PATH%"
set "PROJ_DATA=%INSTALL%\share\proj"

echo === projinfo EPSG:4326 ===
"%INSTALL%\bin\projinfo.exe" EPSG:4326 | findstr /i "WGS"
if errorlevel 1 exit /b 1

echo === cs2cs WGS84 -> WebMercator sample ===
echo 0 0 | "%INSTALL%\bin\cs2cs.exe" EPSG:4326 EPSG:3857
if errorlevel 1 exit /b 1

echo === Incomplete install probe ===
if exist "%INSTALL%\share\proj\proj.db.bak" del "%INSTALL%\share\proj\proj.db.bak"
ren "%INSTALL%\share\proj\proj.db" proj.db.bak
call :DepInstalledProj "%INSTALL%"
if not errorlevel 1 (
  echo FAIL: incomplete install not detected
  ren "%INSTALL%\share\proj\proj.db.bak" proj.db
  exit /b 1
)
ren "%INSTALL%\share\proj\proj.db.bak" proj.db

echo W1B PROJ verification PASS
exit /b 0

:DepInstalledSqlite
set "P=%~1"
if not exist "%P%\include\sqlite3.h" (echo INCOMPLETE SQLite: sqlite3.h & exit /b 1)
if not exist "%P%\lib\libsqlite3.dll.a" (echo INCOMPLETE SQLite: import lib & exit /b 1)
if not exist "%P%\bin\sqlite3.dll" (echo INCOMPLETE SQLite: sqlite3.dll & exit /b 1)
if not exist "%P%\bin\sqlite3.exe" (echo INCOMPLETE SQLite: sqlite3.exe & exit /b 1)
exit /b 0

:DepInstalledProj
set "P=%~1"
if not exist "%P%\include\proj.h" (
  echo INCOMPLETE PROJ: include\proj.h missing under %P%
  exit /b 1
)
if not exist "%P%\share\proj\proj.db" (
  echo INCOMPLETE PROJ: share\proj\proj.db missing
  exit /b 1
)
set "FOUND_IMPORT=0"
for %%F in ("%P%\lib\libproj*.dll.a") do set "FOUND_IMPORT=1"
if "%FOUND_IMPORT%"=="0" (
  echo INCOMPLETE PROJ: lib\libproj*.dll.a missing
  exit /b 1
)
set "FOUND_DLL=0"
for %%F in ("%P%\bin\libproj*.dll") do set "FOUND_DLL=1"
if "%FOUND_DLL%"=="0" (
  echo INCOMPLETE PROJ: bin\libproj*.dll missing
  exit /b 1
)
if not exist "%P%\bin\proj.exe" (
  echo INCOMPLETE PROJ: bin\proj.exe missing
  exit /b 1
)
exit /b 0