@echo off
REM W3 maintainer check: project layout + metadata + off-tree link like wizard-generated tree.
setlocal ENABLEEXTENSIONS

if "%~1"=="" (
    echo Usage: w3-plugin-wizard-contract-verify.bat STAGED_DISTRIBUTION_ROOT
    exit /b 2
)

set "DIST=%~1"
set "SDK=%DIST%\share\CodeBlocks\templates\wizard\plugins\sdk"
set "WORK=%TEMP%\cb_w3_contract_%RANDOM%"

if not exist "%SDK%\metadata\sdk-metadata.json" (
    echo ERROR: staged SDK missing at %SDK%
    exit /b 1
)

mkdir "%WORK%\sdk" "%WORK%\win" "%WORK%\obj" 2>nul
xcopy /E /I /Q /Y "%SDK%" "%WORK%\sdk" >nul
copy /Y "%~dp0..\win\verify-plugin-host-sdk.bat" "%WORK%\win\" >nul

set "SRC_ROOT=%~dp0.."
copy /Y "%SRC_ROOT%\templates\tool_template.cpp" "%WORK%\PluginW3Test.cpp" >nul
copy /Y "%SRC_ROOT%\templates\tool_template.h" "%WORK%\PluginW3Test.h" >nul

powershell -NoProfile -Command ^
  "(Get-Content '%WORK%\PluginW3Test.cpp') -replace '\[HEADER_FILENAME\]','PluginW3Test.h' -replace '\[PLUGIN_NAME\]','PluginW3Test' | Set-Content '%WORK%\PluginW3Test.cpp'"
powershell -NoProfile -Command ^
  "(Get-Content '%WORK%\PluginW3Test.h') -replace '\[PROJECT_NAME\]','PluginW3Test' -replace '\[PLUGIN_NAME\]','PluginW3Test' -replace '\[AUTHOR_NAME\]','W3' -replace '\[AUTHOR_EMAIL\]','' -replace '\[NOW\]','2026' -replace '\[GUARD_WORD\]','PLUGINW3TEST_H' -replace '\[IF HAS_CONFIGURE\]','' -replace '\[ENDIF HAS_CONFIGURE\]','' | Set-Content '%WORK%\PluginW3Test.h'"

call "%WORK%\win\verify-plugin-host-sdk.bat" "%DIST%"
if errorlevel 1 exit /b 1

set "INC=-I%WORK%\sdk\codeblocks -I%WORK%\sdk\codeblocks\tinyxml -I%WORK%\sdk\codeblocks\scripting\include -I%WORK%\sdk\codeblocks\scripting\bindings -I%WORK%\sdk\codeblocks\wxscintilla\include -I%WORK%\sdk\wx\include -I%WORK%\sdk\wx\lib\gcc_dll\mswu"
set "DEF=-DHAVE_W32API_H -D__WXMSW__ -D_WIN64 -DWXUSINGDLL -DcbDEBUG -DNOPCH -DwxUSE_UNICODE -DBUILDING_PLUGIN -DCB_PRECOMP -DWX_PRECOMP"
g++ -shared -o "%WORK%\PluginW3Test.dll" "%WORK%\PluginW3Test.cpp" -m64 -mthreads -pipe -fexceptions %DEF% %INC% -L"%WORK%\sdk\lib" -L"%DIST%" -lcodeblocks -lwxmsw33u -Wl,--dll
if errorlevel 1 (
    echo ERROR: W3 contract compile/link failed
    exit /b 1
)

echo === W3 wizard contract verify PASS ===
echo Workdir=%WORK%
exit /b 0