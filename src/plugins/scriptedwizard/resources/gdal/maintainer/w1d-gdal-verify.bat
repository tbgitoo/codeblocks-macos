@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem W1D: native MinGW GDAL 3.11.5 (requires W1A SQLite, W1B PROJ, W1C GEOS)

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

set "PIN=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\gdal-3.11.5-release.pin.txt"
for /f "usebackq tokens=1,* delims==" %%A in ("%PIN%") do (
  if /I "%%A"=="url" set "TARBALL_URL=%%B"
  if /I "%%A"=="archive" set "ARCHIVE_NAME=%%B"
  if /I "%%A"=="commit" set "PIN_COMMIT=%%B"
  if /I "%%A"=="source_leaf" set "SOURCE_LEAF=%%B"
  if /I "%%A"=="install_leaf" set "INSTALL_LEAF=%%B"
)

set "SQLITE=%CB_ROOT%\sqlite-3.55.0"
set "PROJ=%CB_ROOT%\proj-9.6.2"
set "GEOS=%CB_ROOT%\geos-3.14.2"
set "SRC=%CB_ROOT%\%SOURCE_LEAF%"
set "BUILD=%SRC%\build-codeblocks"
set "INSTALL=%CB_ROOT%\%INSTALL_LEAF%"
set "OPTIONS=%REPO_ROOT%\src\plugins\scriptedwizard\resources\patches\gdal-3.11.5-win.options"
set "TARBALL=%CB_AGENT_TEMP%\%ARCHIVE_NAME%"
call "%~dp0cb-gdal-isolate.bat"
if errorlevel 1 exit /b 1
set "PKGCONFIG_DIR=%CB_ROOT%\_pkgconfig"
set "PKGSTUB_FWD=%PKG_CONFIG_EXECUTABLE:\=/%"

echo === W1D prerequisites ===
echo CB_ROOT: %CB_ROOT%
echo CB_AGENT_TEMP: %CB_AGENT_TEMP%
call :DepInstalledSqlite "%SQLITE%" || exit /b 1
call :DepInstalledProj "%PROJ%" || exit /b 1
call :DepInstalledGeos "%GEOS%" || exit /b 1

echo === Rebuild SQLite (GDAL needs RTree / column metadata) ===
call :RebuildSqliteForGdal
if errorlevel 1 exit /b 1

if not exist "%SRC%\CMakeLists.txt" (
  echo === Acquire GDAL %ARCHIVE_NAME% ===
  call :AcquireGdalSource
  if errorlevel 1 exit /b 1
)

set "INST_FWD=%INSTALL:\=/%"
set "BUILD_FWD=%BUILD:\=/%"
set "SRC_FWD=%SRC:\=/%"
set "MINGW_FWD=%MINGW_ROOT:\=/%"
set "SQLITE_FWD=%SQLITE:\=/%"
set "PROJ_FWD=%PROJ:\=/%"
set "GEOS_FWD=%GEOS:\=/%"
set "GCC_FWD=%GCC:\=/%"
set "GXX_FWD=%GXX:\=/%"
set "MAKE_FWD=%MAKE:\=/%"
set "PREFIX_PATH=%MINGW_FWD%;%SQLITE_FWD%;%GEOS_FWD%;%PROJ_FWD%"

if exist "%BUILD%\CMakeCache.txt" (
  findstr /I /M "msys64" "%BUILD%\CMakeCache.txt" >nul 2>&1
  if not errorlevel 1 (
    echo === Removing GDAL build cache contaminated by MSYS2 ===
    rmdir /s /q "%BUILD%"
  )
)
if not exist "%BUILD%" mkdir "%BUILD%"

call "%~dp0cb-gdal-isolate.bat"
if errorlevel 1 exit /b 1
set "PKGSTUB_FWD=%PKG_CONFIG_EXECUTABLE:\=/%"

echo === W1D GDAL configure ===
"%GCC%" -dumpmachine
"%GCC%" -dumpversion

call :RunGdalConfigure
if errorlevel 1 exit /b 1
call :AuditCacheNoMsys
if errorlevel 1 exit /b 1

echo === Cache identity (subset) ===
findstr /I /C:"SQLite3_LIBRARY" /C:"GEOS_LIBRARY" /C:"PROJ_DIR" /C:"CMAKE_C_COMPILER" "%BUILD%\CMakeCache.txt"
echo.

echo === W1D reuse configure (cache) ===
call :RunGdalConfigure
if errorlevel 1 exit /b 1
echo Reconfigure pass finished (expect cache hit / fast pass)

call "%~dp0cb-gdal-isolate.bat"
if errorlevel 1 exit /b 1

echo === W1D build ===
"%CMAKE%" --build "%BUILD_FWD%" --parallel
if errorlevel 1 exit /b 1

echo === W1D install ===
"%CMAKE%" --install "%BUILD_FWD%"
if errorlevel 1 exit /b 1

echo === Artifact checks ===
call :DepInstalledGdal "%INSTALL%"
if errorlevel 1 exit /b 1

set "PATH=%INSTALL%\bin;%PROJ%\bin;%GEOS%\bin;%SQLITE%\bin;%MINGW_BIN%;%PATH%"

echo === ogrinfo version ===
ogrinfo --version
if errorlevel 1 exit /b 1

echo === Required vector drivers ===
ogrinfo --formats > "%CB_AGENT_TEMP%\w1d-ogrinfo-formats.txt"
findstr /I "GeoJSON" "%CB_AGENT_TEMP%\w1d-ogrinfo-formats.txt" >nul || (echo FAIL: GeoJSON missing & exit /b 1)
findstr /I "ESRI Shapefile" "%CB_AGENT_TEMP%\w1d-ogrinfo-formats.txt" >nul || (echo FAIL: ESRI Shapefile missing & exit /b 1)
findstr /I "OpenFileGDB" "%CB_AGENT_TEMP%\w1d-ogrinfo-formats.txt" >nul || (echo FAIL: OpenFileGDB missing & exit /b 1)
findstr /I "GPKG" "%CB_AGENT_TEMP%\w1d-ogrinfo-formats.txt" >nul || (echo FAIL: GPKG missing & exit /b 1)
type "%CB_AGENT_TEMP%\w1d-ogrinfo-formats.txt" | findstr /I "GeoJSON ESRI Shapefile OpenFileGDB GPKG"

echo === Incomplete install probes ===
call :ExpectIncomplete "%INSTALL%\bin\ogrinfo.exe"
call :ExpectIncomplete "%INSTALL%\include\gdal.h"
call :ExpectIncomplete "%INSTALL%\lib\cmake\gdal\GDALConfig.cmake"

echo W1D GDAL verification PASS
exit /b 0

:RebuildSqliteForGdal
set "SQL_SRC=%CB_ROOT%\sqlite-3.55.0-source"
set "SQL_BUILD=%SQL_SRC%\build-codeblocks"
set "SQL_ADAPT=%REPO_ROOT%\src\plugins\scriptedwizard\resources\gdal\sqlite3-cmake"
if not exist "%SQL_SRC%\sqlite3.c" (
  echo FAIL: SQLite amalgamation missing; run w1a-sqlite3-verify.bat first
  exit /b 1
)
if not exist "%SQL_BUILD%" mkdir "%SQL_BUILD%"
set "SQL_ADAPT_FWD=%SQL_ADAPT:\=/%"
set "SQL_AMAL_FWD=%SQL_SRC:\=/%"
set "SQL_INST_FWD=%SQLITE:\=/%"
set "GCC_FWD=%GCC:\=/%"
set "GXX_FWD=%GXX:\=/%"
set "MAKE_FWD=%MAKE:\=/%"
set "SQL_BUILD_FWD=%SQL_BUILD:\=/%"
"%CMAKE%" -S "%SQL_ADAPT_FWD%" -B "%SQL_BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%SQL_INST_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DSQLITE3_AMALGAMATION_DIR="%SQL_AMAL_FWD%"
if errorlevel 1 exit /b 1
"%CMAKE%" --build "%SQL_BUILD_FWD%" --target install --parallel
exit /b %ERRORLEVEL%

:AcquireGdalSource
if not exist "%TARBALL%" (
  curl -fL -o "%TARBALL%" "%TARBALL_URL%"
  if errorlevel 1 exit /b 1
)
set "EXTRACT_DIR=%CB_AGENT_TEMP%\gdal-3.11.5-extract"
if exist "%EXTRACT_DIR%" rmdir /s /q "%EXTRACT_DIR%"
mkdir "%EXTRACT_DIR%"
tar -xf "%TARBALL%" -C "%EXTRACT_DIR%"
if not exist "%EXTRACT_DIR%\gdal-3.11.5\CMakeLists.txt" (
  echo FAIL: expected top-level gdal-3.11.5 after extract
  exit /b 1
)
if exist "%SRC%" rmdir /s /q "%SRC%"
move /Y "%EXTRACT_DIR%\gdal-3.11.5" "%SRC%"
rmdir "%EXTRACT_DIR%" 2>nul
exit /b 0

:RunGdalConfigure
"%CMAKE%" -S "%SRC_FWD%" -B "%BUILD_FWD%" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_INSTALL_PREFIX="%INST_FWD%" ^
  -DCMAKE_C_COMPILER="%GCC_FWD%" ^
  -DCMAKE_CXX_COMPILER="%GXX_FWD%" ^
  -DCMAKE_MAKE_PROGRAM="%MAKE_FWD%" ^
  -DCMAKE_PREFIX_PATH="%PREFIX_PATH%" ^
  -DPROJ_DIR="%PROJ_FWD%/lib/cmake/proj" ^
  -DGEOS_DIR="%GEOS_FWD%/lib/cmake/GEOS" ^
  -DSQLite3_INCLUDE_DIR="%SQLITE_FWD%/include" ^
  -DSQLite3_LIBRARY="%SQLITE_FWD%/lib/libsqlite3.dll.a" ^
  -DBUILD_SHARED_LIBS=ON ^
  -DBUILD_APPS=ON ^
  -DGDAL_BUILD_OPTIONAL_DRIVERS=OFF ^
  -DOGR_BUILD_OPTIONAL_DRIVERS=OFF ^
  -DGDAL_USE_GEOS=ON ^
  -DGDAL_USE_SQLITE3=ON ^
  -DOGR_ENABLE_DRIVER_OPENFILEGDB=ON ^
  -DOGR_ENABLE_DRIVER_GPKG=ON ^
  -DGDAL_USE_CURL=OFF ^
  -DGDAL_USE_TIFF=OFF ^
  -DGDAL_USE_PNG=OFF ^
  -DGDAL_USE_JPEG=OFF ^
  -DGDAL_USE_GIF=OFF ^
  -DGDAL_USE_LIBXML2=OFF ^
  -DGDAL_USE_EXPAT=OFF ^
  -DGDAL_USE_OPENSSL=OFF ^
  -DGDAL_USE_HDF5=OFF ^
  -DGDAL_USE_NETCDF=OFF ^
  -DGDAL_USE_ZLIB=OFF ^
  -DGDAL_USE_ZLIB_INTERNAL=ON ^
  -DENABLE_GNM=OFF ^
  -DBUILD_TESTING=OFF ^
  -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF ^
  -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF ^
  -DCMAKE_FIND_PACKAGE_NO_PACKAGE_REGISTRY=ON ^
  -DGDAL_USE_ZSTD=OFF ^
  -DPKG_CONFIG_EXECUTABLE="%PKGSTUB_FWD%"
exit /b %ERRORLEVEL%

:AuditCacheNoMsys
findstr /I /M "msys64 vcpkg" "%BUILD%\CMakeCache.txt" >nul 2>&1
if not errorlevel 1 (
  echo FAIL: CMakeCache references MSYS2 or vcpkg — isolation incomplete
  findstr /I "msys64 vcpkg" "%BUILD%\CMakeCache.txt"
  exit /b 1
)
exit /b 0

:DepInstalledSqlite
set "P=%~1"
if not exist "%P%\include\sqlite3.h" (echo INCOMPLETE: sqlite3.h & exit /b 1)
if not exist "%P%\lib\libsqlite3.dll.a" (echo INCOMPLETE: libsqlite3.dll.a & exit /b 1)
if not exist "%P%\bin\sqlite3.dll" (echo INCOMPLETE: sqlite3.dll & exit /b 1)
exit /b 0

:DepInstalledProj
set "P=%~1"
if not exist "%P%\include\proj.h" (echo INCOMPLETE: proj.h & exit /b 1)
if not exist "%P%\share\proj\proj.db" (echo INCOMPLETE: proj.db & exit /b 1)
exit /b 0

:DepInstalledGeos
set "P=%~1"
if not exist "%P%\include\geos_c.h" (echo INCOMPLETE: geos_c.h & exit /b 1)
if not exist "%P%\lib\cmake\GEOS\geos-config.cmake" (echo INCOMPLETE: geos-config & exit /b 1)
exit /b 0

:DepInstalledGdal
set "P=%~1"
if not exist "%P%\include\gdal.h" (echo INCOMPLETE: gdal.h & exit /b 1)
if not exist "%P%\include\ogrsf_frmts.h" (echo INCOMPLETE: ogrsf_frmts.h & exit /b 1)
if not exist "%P%\bin\ogrinfo.exe" (echo INCOMPLETE: ogrinfo.exe & exit /b 1)
if not exist "%P%\bin\ogr2ogr.exe" (echo INCOMPLETE: ogr2ogr.exe & exit /b 1)
if not exist "%P%\lib\cmake\gdal\GDALConfig.cmake" (echo INCOMPLETE: GDALConfig.cmake & exit /b 1)
set "GDAL_DLL="
for %%F in ("%P%\bin\libgdal*.dll") do set "GDAL_DLL=%%F"
if not defined GDAL_DLL (
  echo INCOMPLETE: libgdal DLL in bin & exit /b 1
)
set "GDAL_IMP="
for %%F in ("%P%\lib\libgdal*.dll.a") do set "GDAL_IMP=%%F"
if not defined GDAL_IMP (
  echo INCOMPLETE: libgdal import library & exit /b 1
)
echo GDAL runtime: !GDAL_DLL!
echo GDAL import: !GDAL_IMP!
exit /b 0

:ExpectIncomplete
set "TARGET=%~1"
if not exist "%TARGET%" exit /b 0
set "BAK=%TARGET%.w1d-bak"
if exist "%BAK%" del "%BAK%"
move /Y "%TARGET%" "%BAK%" >nul
call :DepInstalledGdal "%INSTALL%"
if not errorlevel 1 (
  echo FAIL: incomplete install not detected for %TARGET%
  move /Y "%BAK%" "%TARGET%" >nul
  exit /b 1
)
move /Y "%BAK%" "%TARGET%" >nul
exit /b 0