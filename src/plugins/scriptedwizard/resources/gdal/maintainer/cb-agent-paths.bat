@echo off
rem Included by gdal maintainer verify scripts.
rem CB_ROOT: %LOCALAPPDATA%\codeblocks is symlinked to D: on the maintainer host (see AGENTS.md).
rem TEMP/TMP: must use D: explicitly (profile Temp on C: is not symlinked).
set "CB_AGENT_TEMP=D:\Users\thoma\AppData\Local\Temp"
if not exist "%CB_AGENT_TEMP%" mkdir "%CB_AGENT_TEMP%"
set "TEMP=%CB_AGENT_TEMP%"
set "TMP=%CB_AGENT_TEMP%"
if not defined CB_ROOT set "CB_ROOT=%LOCALAPPDATA%\codeblocks"
pushd "%CB_ROOT%" 2>nul
if not errorlevel 1 (
  set "CB_ROOT=%CD%"
  popd
)