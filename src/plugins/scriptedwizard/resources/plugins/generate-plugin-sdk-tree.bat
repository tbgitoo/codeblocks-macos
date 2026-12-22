@echo off
REM Generate templates/wizard/plugins/sdk for Windows distributions (maintainer-only).
setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

if "%~1"=="" (
    echo Usage: generate-plugin-sdk-tree.bat OUTPUT_SDK_DIR
    echo   Requires: WXWIDGETS, CB_DEVEL_DIR, TOP_SRCDIR, CB_OUTPUT_DIR
    echo   Optional: CODEBLOCKS_VERSION, GCC_EXE
    exit /b 2
)

set "SDK_OUT=%~1"
if not defined WXWIDGETS (
    echo ERROR: WXWIDGETS environment variable is not set.
    exit /b 1
)
if not defined CB_DEVEL_DIR (
    echo ERROR: CB_DEVEL_DIR is not set. Run from update.bat.
    exit /b 1
)
if not defined TOP_SRCDIR (
    set "TOP_SRCDIR=%~dp0..\..\..\..\.."
)
if not defined CB_OUTPUT_DIR (
    echo ERROR: CB_OUTPUT_DIR is not set. Run from update.bat.
    exit /b 1
)
if not defined CODEBLOCKS_VERSION set "CODEBLOCKS_VERSION=25.03"
if not defined GCC_EXE set "GCC_EXE=gcc"

set "CB_INC=%TOP_SRCDIR%\src\include"
set "WX_INC=%WXWIDGETS%\include"
set "WX_SETUP=%WXWIDGETS%\lib\gcc_dll\mswu"
set "LIB_CB=%CB_DEVEL_DIR%\libcodeblocks.a"
set "LIB_WX=%WXWIDGETS%\lib\gcc_dll\libwxmsw33u.a"
set "DLL_CB=%CB_OUTPUT_DIR%\codeblocks.dll"
set "WX_DLL=wxmsw334u_gcc_custom.dll"

for %%F in ("%LIB_CB%" "%LIB_WX%" "%DLL_CB%" "%WX_INC%" "%WX_SETUP%\wx\setup.h") do (
    if not exist "%%~fF" (
        echo ERROR: required input missing: %%~fF
        exit /b 1
    )
)

echo Generating plugin SDK at %SDK_OUT%
if exist "%SDK_OUT%" rmdir /s /q "%SDK_OUT%"
mkdir "%SDK_OUT%\codeblocks" "%SDK_OUT%\wx\include" "%SDK_OUT%\wx\lib\gcc_dll\mswu" "%SDK_OUT%\lib" "%SDK_OUT%\metadata" >nul 2>&1

xcopy /E /I /Q /Y "%CB_INC%\*.h" "%SDK_OUT%\codeblocks\" >nul
xcopy /E /I /Q /Y "%CB_INC%\tinyxml" "%SDK_OUT%\codeblocks\tinyxml\" >nul
xcopy /E /I /Q /Y "%CB_INC%\scripting" "%SDK_OUT%\codeblocks\scripting\" >nul
mkdir "%SDK_OUT%\codeblocks\wxscintilla\include\wx" >nul 2>&1
copy /Y "%TOP_SRCDIR%\src\sdk\wxscintilla\include\wx\wxscintilla.h" "%SDK_OUT%\codeblocks\wxscintilla\include\wx\" >nul

xcopy /E /I /Q /Y "%WX_INC%" "%SDK_OUT%\wx\include\" >nul
xcopy /E /I /Q /Y "%WX_SETUP%" "%SDK_OUT%\wx\lib\gcc_dll\mswu\" >nul

for %%T in (arrimpl.cpp listimpl.cpp thrimpl.cpp) do (
    del /s /q "%SDK_OUT%\wx\include\wx\%%T" 2>nul
    del /s /q "%SDK_OUT%\wx\lib\gcc_dll\mswu\wx\%%T" 2>nul
)

if not exist "%SDK_OUT%\wx\lib\gcc_dll\mswu\wx\setup.h" (
    echo ERROR: wx/setup.h missing after copy.
    exit /b 1
)

copy /Y "%LIB_CB%" "%SDK_OUT%\lib\libcodeblocks.a" >nul
copy /Y "%LIB_WX%" "%SDK_OUT%\lib\libwxmsw33u.a" >nul

echo Plugin SDK generation succeeded.
exit /b 0