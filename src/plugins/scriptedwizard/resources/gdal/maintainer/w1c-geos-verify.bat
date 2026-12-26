@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem W1C: native MinGW GEOS 3.14.2 (independent of PROJ/SQLite)

call "%~dp0cb-agent-paths.bat"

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

set "PIN=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\geos-3.14.2-git.pin.txt"
for /f "usebackq tokens=1,* delims==" %%A in ("%PIN%") do (
  if /I "%%A"=="url" set "GIT_URL=%%B"
  if /I "%%A"=="tag" set "GIT_TAG=%%B"
  if /I "%%A"=="commit" set "PIN_COMMIT=%%B"
)

set "SRC=%CB_ROOT%\geos-3.14.2-source"
set "BUILD=%SRC%\build-codeblocks"
set "INSTALL=%CB_ROOT%\geos-3.14.2"
set "RUNDIR=%CB_AGENT_TEMP%\cb-w1c-geos-run"

echo === W1C GEOS configure ===
echo CB_ROOT: %CB_ROOT%
echo CB_AGENT_TEMP: %CB_AGENT_TEMP%
echo GCC: %GCC%
"%GCC%" -dumpmachine
"%GCC%" -dumpversion

if not exist "%SRC%\CMakeLists.txt" (
  echo Cloning GEOS %GIT_TAG% from %GIT_URL%
  if exist "%SRC%" rmdir /s /q "%SRC%"
  git clone --branch "%GIT_TAG%" --depth 1 "%GIT_URL%" "%SRC%"
  if errorlevel 1 exit /b 1
  pushd "%SRC%"
  for /f %%H in ('git rev-parse HEAD') do set "HEAD=%%H"
  popd
  echo Cloned commit: !HEAD!
  if /I not "!HEAD!"=="%PIN_COMMIT%" (
    echo FAIL: HEAD !HEAD! differs from pin %PIN_COMMIT%
    exit /b 1
  )
)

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
  -DCMAKE_PREFIX_PATH="%MINGW_FWD%" ^
  -DBUILD_SHARED_LIBS=ON ^
  -DBUILD_TESTING=OFF ^
  -DBUILD_BENCHMARKS=OFF ^
  -DBUILD_DOCUMENTATION=OFF ^
  -DGEOS_BUILD_DEVELOPER=OFF
if errorlevel 1 exit /b 1

echo === W1C reuse configure ===
"%CMAKE%" -S "%SRC_FWD%" -B "%BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%INST_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DCMAKE_PREFIX_PATH="%MINGW_FWD%" ^
  -DBUILD_SHARED_LIBS=ON ^
  -DBUILD_TESTING=OFF ^
  -DBUILD_BENCHMARKS=OFF ^
  -DBUILD_DOCUMENTATION=OFF ^
  -DGEOS_BUILD_DEVELOPER=OFF

"%CMAKE%" --build "%BUILD%" --parallel
if errorlevel 1 exit /b 1

"%CMAKE%" --install "%BUILD%"
if errorlevel 1 exit /b 1

echo === Artifact checks ===
call :DepInstalledGeos "%INSTALL%"
if errorlevel 1 exit /b 1

if not exist "%RUNDIR%" mkdir "%RUNDIR%"
set "PATH=%INSTALL%\bin;%MINGW_BIN%;%PATH%"

set "CPP_SRC=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\maintainer\w1c-geos-cpp-test.cpp"
set "C_SRC=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\maintainer\w1c-geos-c-test.c"
set "CPP_EXE=%RUNDIR%\w1c-geos-cpp-test.exe"
set "C_EXE=%RUNDIR%\w1c-geos-c-test.exe"

echo === C++ API link test ===
echo g++ -I"%INSTALL%\include" -L"%INSTALL%\lib" -lgeos ...
"%GXX%" "%CPP_SRC%" -I"%INSTALL%\include" -L"%INSTALL%\lib" -lgeos -o "%CPP_EXE%"
if errorlevel 1 exit /b 1
"%CPP_EXE%"
if errorlevel 1 exit /b 1

echo === C API link test ===
echo gcc -I"%INSTALL%\include" -L"%INSTALL%\lib" -lgeos_c ...
"%GCC%" "%C_SRC%" -I"%INSTALL%\include" -L"%INSTALL%\lib" -lgeos_c -o "%C_EXE%"
if errorlevel 1 exit /b 1
"%C_EXE%"
if errorlevel 1 exit /b 1

echo === Incomplete install probes ===
call :ExpectIncomplete "%INSTALL%\include\geos_c.h"
call :ExpectIncomplete "%INSTALL%\lib\libgeos_c.dll.a"
if exist "%INSTALL%\bin\geos_c.dll" (
  call :ExpectIncomplete "%INSTALL%\bin\geos_c.dll"
) else (
  call :ExpectIncomplete "%INSTALL%\bin\libgeos_c.dll"
)
call :ExpectIncomplete "%INSTALL%\include\geos\geom\Geometry.h"
call :ExpectIncomplete "%INSTALL%\lib\libgeos.dll.a"
if exist "%INSTALL%\bin\geos.dll" (
  call :ExpectIncomplete "%INSTALL%\bin\geos.dll"
) else (
  call :ExpectIncomplete "%INSTALL%\bin\libgeos.dll"
)

echo W1C GEOS verification PASS
exit /b 0

:DepInstalledGeos
set "P=%~1"
if not exist "%P%\include\geos_c.h" (echo INCOMPLETE: geos_c.h & exit /b 1)
if not exist "%P%\include\geos\geom\Geometry.h" (echo INCOMPLETE: Geometry.h & exit /b 1)
if not exist "%P%\include\geos\geom\Polygon.h" (echo INCOMPLETE: Polygon.h & exit /b 1)
if not exist "%P%\include\geos\geom\Point.h" (echo INCOMPLETE: Point.h & exit /b 1)
if not exist "%P%\lib\libgeos_c.dll.a" (echo INCOMPLETE: libgeos_c.dll.a & exit /b 1)
if not exist "%P%\lib\libgeos.dll.a" (echo INCOMPLETE: libgeos.dll.a & exit /b 1)
if not exist "%P%\bin\geos_c.dll" (
  if not exist "%P%\bin\libgeos_c.dll" (
    echo INCOMPLETE: geos C API DLL & exit /b 1
  )
)
if not exist "%P%\bin\geos.dll" (
  if not exist "%P%\bin\libgeos.dll" (
    echo INCOMPLETE: geos C++ DLL & exit /b 1
  )
)
if not exist "%P%\lib\cmake\GEOS\geos-config.cmake" (echo INCOMPLETE: geos-config.cmake & exit /b 1)
exit /b 0

:ExpectIncomplete
set "TARGET=%~1"
if not exist "%TARGET%" exit /b 0
set "BAK=%TARGET%.w1c-bak"
if exist "%BAK%" del "%BAK%"
move /Y "%TARGET%" "%BAK%" >nul
call :DepInstalledGeos "%INSTALL%"
if not errorlevel 1 (
  echo FAIL: incomplete install not detected for %TARGET%
  move /Y "%BAK%" "%TARGET%" >nul
  exit /b 1
)
move /Y "%BAK%" "%TARGET%" >nul
exit /b 0