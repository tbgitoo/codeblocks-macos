@echo off
rem Isolate Code::Blocks MinGW from MSYS2/vcpkg CMake discovery (W1D+).
rem Call after cb-agent-paths.bat; requires MINGW_BIN and CB_ROOT.

if "%MINGW_BIN%"=="" (
  echo FAIL: cb-gdal-isolate: MINGW_BIN not set
  exit /b 1
)

set "PKGCONFIG_DIR=%CB_ROOT%\_pkgconfig"
if not exist "%PKGCONFIG_DIR%" mkdir "%PKGCONFIG_DIR%"
copy /Y "%~dp0pkg-config-stub.cmd" "%PKGCONFIG_DIR%\pkg-config.cmd" >nul

set "INCLUDE="
set "LIB="
set "CPATH="
set "LIBRARY_PATH="
set "CMAKE_PREFIX_PATH="
set "PKG_CONFIG_PATH="
set "PKG_CONFIG_LIBDIR=%PKGCONFIG_DIR%"
set "PKG_CONFIG_EXECUTABLE=%PKGCONFIG_DIR%\pkg-config.cmd"

set "SYS32=%SystemRoot%\System32"
if not exist "%SYS32%" set "SYS32=%SystemRoot%\system32"
set "PATH=%MINGW_BIN%;%SYS32%"

exit /b 0