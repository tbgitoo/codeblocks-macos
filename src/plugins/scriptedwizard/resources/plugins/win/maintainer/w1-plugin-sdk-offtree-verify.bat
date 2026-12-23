@echo off
REM W1 maintainer verification: compile/link minimal tool plugin using staged SDK only.
setlocal ENABLEEXTENSIONS

if "%~1"=="" (
    echo Usage: w1-plugin-sdk-offtree-verify.bat STAGED_DISTRIBUTION_ROOT
    echo Example: w1-plugin-sdk-offtree-verify.bat D:\path\src\output33_64
    exit /b 2
)

set "DIST=%~1"
set "SDK=%DIST%\share\CodeBlocks\templates\wizard\plugins\sdk"
set "WORKDIR=%TEMP%\cb_w1_offtree_%RANDOM%"
set "GCC_EXE=gcc"

if not exist "%SDK%\metadata\sdk-metadata.json" (
    echo ERROR: SDK not found at %SDK%
    exit /b 1
)

mkdir "%WORKDIR%" "%WORKDIR%\obj" 2>nul

set "SRC_ROOT=%~dp0..\.."
copy /Y "%SRC_ROOT%\templates\tool_template.cpp" "%WORKDIR%\W1ToolTest.cpp" >nul
copy /Y "%SRC_ROOT%\templates\tool_template.h" "%WORKDIR%\W1ToolTest.h" >nul

powershell -NoProfile -Command ^
  "(Get-Content '%WORKDIR%\W1ToolTest.cpp') -replace '\[HEADER_FILENAME\]','W1ToolTest.h' -replace '\[PLUGIN_NAME\]','W1ToolTest' | Set-Content '%WORKDIR%\W1ToolTest.cpp'"
powershell -NoProfile -Command ^
  "(Get-Content '%WORKDIR%\W1ToolTest.h') -replace '\[PROJECT_NAME\]','W1ToolTest' -replace '\[PLUGIN_NAME\]','W1ToolTest' -replace '\[AUTHOR_NAME\]','W1' -replace '\[AUTHOR_EMAIL\]','' -replace '\[NOW\]','2026' -replace '\[GUARD_WORD\]','W1TOOLTEST_H' -replace '\[IF HAS_CONFIGURE\]','' -replace '\[ENDIF HAS_CONFIGURE\]','' | Set-Content '%WORKDIR%\W1ToolTest.h'"

set "INC=-I%SDK%\codeblocks -I%SDK%\codeblocks\tinyxml -I%SDK%\codeblocks\scripting\include -I%SDK%\codeblocks\scripting\bindings -I%SDK%\codeblocks\wxscintilla\include -I%SDK%\wx\include -I%SDK%\wx\lib\gcc_dll\mswu"
set "DEF=-DHAVE_W32API_H -D__WXMSW__ -D_WIN64 -DWXUSINGDLL -DcbDEBUG -DNOPCH -DwxUSE_UNICODE -DBUILDING_PLUGIN"
set "OUT=%WORKDIR%\W1ToolTest.dll"

g++ -shared -o "%OUT%" "%WORKDIR%\W1ToolTest.cpp" -m64 -mthreads -pipe -fexceptions %DEF% %INC% -L"%SDK%\lib" -L"%DIST%" -lcodeblocks -lwxmsw33u -Wl,--dll
if errorlevel 1 (
    echo ERROR: compile/link failed
    exit /b 1
)

set "OBJDUMP=objdump"
where objdump >nul 2>&1 || set "OBJDUMP=D:\Program Files\CodeBlocks\MinGW\bin\objdump.exe"

echo === PE dependencies ===
"%OBJDUMP%" -p "%OUT%" | findstr /I "DLL Name file"

echo === W1 off-tree verify PASS ===
echo DLL=%OUT%
echo Workdir=%WORKDIR%
exit /b 0