@echo off
REM Compare project sdk/metadata with the selected host install (v4.11.1 W3).
setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

set "HOST_DIR=%~1"
if "%HOST_DIR%"=="" (
    echo verify-plugin-host-sdk: missing host install directory >&2
    exit /b 1
)
if not exist "%HOST_DIR%\codeblocks.exe" (
    echo verify-plugin-host-sdk: codeblocks.exe not found under %HOST_DIR% >&2
    exit /b 1
)

set "SCRIPT_DIR=%~dp0"
set "PROJECT_DIR=%SCRIPT_DIR%.."
set "PROJECT_META=%PROJECT_DIR%\sdk\metadata\sdk-metadata.json"
if not exist "%PROJECT_META%" (
    echo verify-plugin-host-sdk: project SDK metadata missing at %PROJECT_META% >&2
    exit /b 1
)

set "HOST_META="
for %%P in (
    "%HOST_DIR%\share\codeblocks\templates\wizard\plugins\sdk\metadata\sdk-metadata.json"
    "%HOST_DIR%\share\CodeBlocks\templates\wizard\plugins\sdk\metadata\sdk-metadata.json"
) do if exist %%P set "HOST_META=%%~fP"
if "%HOST_META%"=="" (
    echo verify-plugin-host-sdk: host SDK metadata not found under share\codeblocks or share\CodeBlocks\templates\wizard\plugins\sdk\ >&2
    exit /b 1
)

powershell -NoProfile -Command ^
  "$proj = Get-Content -Raw -LiteralPath '%PROJECT_META%' | ConvertFrom-Json;" ^
  "$hostMeta = Get-Content -Raw -LiteralPath '%HOST_META%' | ConvertFrom-Json;" ^
  "$e = $proj.distribution_build_identity; $a = $hostMeta.distribution_build_identity;" ^
  "if (-not $e) { Write-Error 'project metadata has no distribution_build_identity'; exit 1 };" ^
  "if ($e -ne $a) { Write-Error (\"SDK distribution identity mismatch.`n  Project: $e`n  Host:    $a\"); exit 1 };" ^
  "Write-Host (\"verify-plugin-host-sdk: OK ($e)\")"

if errorlevel 1 exit /b 1

if not exist "%HOST_DIR%\codeblocks.dll" (
    echo verify-plugin-host-sdk: missing codeblocks.dll in host directory >&2
    exit /b 1
)

exit /b 0