@echo off
rem Archived GDAL v4.12.1a Phase 3 harness ($(#gdal.*), $if post-build). Not part of the shipped wizard tree.
setlocal EnableExtensions
for %%I in ("%~dp0..\..\..") do set "REPO=%%~fI"
call "%REPO%\src\plugins\scriptedwizard\resources\gdal\maintainer\cb-agent-paths.bat" || exit /b 1

set "TEST_ROOT=%CB_ROOT%\maintainer\gdal-gcv-portable-test"
set "CB_EXE=%REPO%\src\output33_64\codeblocks.exe"
set "GDAL_BASE=%CB_ROOT%\gdal-3.11.5"
set "PROJ_BASE=%CB_ROOT%\proj-9.6.2"
set "GEOS_BASE=%CB_ROOT%\geos-3.14.2"
set "SQLITE_BASE=%CB_ROOT%\sqlite-3.55.0"
set "CBP=%TEST_ROOT%\GdalGcvPortable.cbp"
set "CBP_TEMPLATE=%~dp0GdalGcvPortable-test.cbp"

if not exist "%CB_EXE%" (
    echo ERROR: Code::Blocks not found: "%CB_EXE%"
    exit /b 1
)

mkdir "%TEST_ROOT%\bin\Debug" 2>nul
mkdir "%TEST_ROOT%\bin\Release" 2>nul
mkdir "%TEST_ROOT%\obj\Debug" 2>nul
mkdir "%TEST_ROOT%\obj\Release" 2>nul

copy /Y "%REPO%\src\plugins\scriptedwizard\resources\gdal\files\main.cpp" "%TEST_ROOT%\main.cpp" >nul
copy /Y "%REPO%\src\plugins\scriptedwizard\resources\gdal\files\regions.geojson" "%TEST_ROOT%\regions.geojson" >nul
copy /Y "%CBP_TEMPLATE%" "%CBP%" >nul

echo Running Debug build with global compiler variables...
"%CB_EXE%" --no-splash-screen --build --target=Debug ^
  -D gdal.base="%GDAL_BASE%" ^
  -D proj.base="%PROJ_BASE%" ^
  -D geos.base="%GEOS_BASE%" ^
  -D sqlite.base="%SQLITE_BASE%" ^
  "%CBP%"
if errorlevel 1 exit /b 1

set "EXE=%TEST_ROOT%\bin\Debug\GdalGcvPortable.exe"
if not exist "%EXE%" (
    echo ERROR: executable missing: "%EXE%"
    exit /b 1
)

pushd "%TEST_ROOT%"
"%EXE%" > "%TEST_ROOT%\run-debug.txt" 2>&1
set "RC=%ERRORLEVEL%"
popd
echo Debug run exit code: %RC%
type "%TEST_ROOT%\run-debug.txt"

echo Running Release build...
"%CB_EXE%" --no-splash-screen --build --target=Release ^
  -D gdal.base="%GDAL_BASE%" ^
  -D proj.base="%PROJ_BASE%" ^
  -D geos.base="%GEOS_BASE%" ^
  -D sqlite.base="%SQLITE_BASE%" ^
  "%CBP%"
if errorlevel 1 exit /b 1

echo PASS: w1e portable gcv macro test completed.
exit /b 0