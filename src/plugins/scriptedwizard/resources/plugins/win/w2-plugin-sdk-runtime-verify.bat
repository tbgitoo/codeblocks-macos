@echo off
REM W2 maintainer verification: load, attach, and Execute a compiled SDK plugin.
setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

if "%~1"=="" (
    echo Usage: w2-plugin-sdk-runtime-verify.bat STAGED_DISTRIBUTION_ROOT
    echo Example: w2-plugin-sdk-runtime-verify.bat D:\path\src\output33_64
    exit /b 2
)

set "DIST=%~1"
set "HOST=%DIST%\codeblocks.exe"
set "SDK=%DIST%\share\CodeBlocks\templates\wizard\plugins\sdk"
set "SRC=%~dp0w2"
set "WORK=%TEMP%\cb_w2_runtime_%RANDOM%"
set "USERDATA=%WORK%\userdata"
set "LOGFILE=%DIST%\codeblocks.log"
set "ZIPCMD=zip"
where zip >nul 2>&1 || set "ZIPCMD=%ZIPDIR%\zip.exe"
set "GCC_EXE=gcc"

if not exist "%HOST%" (
    echo ERROR: host not found: %HOST%
    exit /b 1
)
if not exist "%SDK%\metadata\sdk-metadata.json" (
    echo ERROR: SDK not found at %SDK%
    exit /b 1
)

mkdir "%WORK%" "%USERDATA%\share\codeblocks\plugins" "%USERDATA%\share\codeblocks\scripts" "%WORK%\zip" 2>nul

set "INC=-I%SDK%\codeblocks -I%SDK%\codeblocks\tinyxml -I%SDK%\codeblocks\scripting\include -I%SDK%\codeblocks\scripting\bindings -I%SDK%\codeblocks\wxscintilla\include -I%SDK%\wx\include -I%SDK%\wx\lib\gcc_dll\mswu"
set "DEF=-DHAVE_W32API_H -D__WXMSW__ -D_WIN64 -DWXUSINGDLL -DcbDEBUG -DNOPCH -DwxUSE_UNICODE -DBUILDING_PLUGIN"
set "DLL_OUT=%WORK%\W2ToolTest.dll"

echo === W2 compile ===
g++ -shared -o "!DLL_OUT!" "%SRC%\W2ToolTest.cpp" -m64 -mthreads -pipe -fexceptions %DEF% %INC% -L"%SDK%\lib" -L"%DIST%" -lcodeblocks -lwxmsw33u -Wl,--dll
if errorlevel 1 (
    echo ERROR: W2 compile/link failed
    exit /b 1
)

set "ZIP_RES=%SRC%\W2ToolTest.zip"
echo === W2 plugin resource zip ===
python "%SRC%\build_w2_tooltest_zip.py" "%DIST%"
if errorlevel 1 (
    echo ERROR: could not build W2ToolTest.zip from openfileslist.zip shell
    exit /b 1
)

copy /Y "!DLL_OUT!" "%USERDATA%\share\codeblocks\plugins\W2ToolTest.dll" >nul
copy /Y "%ZIP_RES%" "%USERDATA%\share\codeblocks\W2ToolTest.zip" >nul
copy /Y "%SRC%\w2-e2-startup.script" "%USERDATA%\share\codeblocks\scripts\startup.script" >nul
if exist "%APPDATA%\CodeBlocks\default.conf" (
    copy /Y "%APPDATA%\CodeBlocks\default.conf" "%USERDATA%\default.conf" >nul
) else if exist "%DIST%\share\codeblocks\default.conf" (
    copy /Y "%DIST%\share\codeblocks\default.conf" "%USERDATA%\default.conf" >nul
)

set "HOST_ESC=%HOST:\=\\%"
echo === W2 launch host (isolated user-data-dir) ===
if exist "%LOGFILE%" del /f /q "%LOGFILE%" 2>nul
start "CB_W2_RUNTIME" /D "%DIST%" /B "%HOST%" --user-data-dir="%USERDATA%" --multiple-instance --no-splash-screen --no-dde --log-to-file

set "PASS=0"
set "SAW_START=0"
for /L %%i in (1,1,360) do (
    if exist "%LOGFILE%" (
        findstr /C:"W2_E2_START" "%LOGFILE%" >nul 2>&1
        if not errorlevel 1 set "SAW_START=1"
        findstr /C:"W2_E2_PLUGIN_ATTACHED" "%LOGFILE%" >nul 2>&1
        if not errorlevel 1 (
            findstr /C:"W2_E2_EXECUTE_OK" "%LOGFILE%" >nul 2>&1
            if not errorlevel 1 (
                findstr /C:"W2_E2_EXECUTE_RC=0" "%LOGFILE%" >nul 2>&1
                if not errorlevel 1 set "PASS=1"
            )
        )
    )
    if "!PASS!"=="1" goto w2_done_wait
    ping -n 3 127.0.0.1 >nul
)

:w2_done_wait
if "!SAW_START!"=="0" echo NOTE: startup.script markers not seen yet (slow init or plugin not loaded).
for /f "skip=1 tokens=1" %%p in ('wmic process where "name='codeblocks.exe' and ExecutablePath='!HOST_ESC!'" get ProcessId 2^>nul') do (
    if not "%%p"=="" taskkill /PID %%p /F >nul 2>&1
)

if "%PASS%"=="0" (
    echo ERROR: W2 runtime verification failed
    echo Log: %LOGFILE%
    if exist "%LOGFILE%" type "%LOGFILE%"
    exit /b 1
)

echo === W2 runtime verify PASS ===
echo UserDataDir=%USERDATA%
echo Log=%LOGFILE%
exit /b 0