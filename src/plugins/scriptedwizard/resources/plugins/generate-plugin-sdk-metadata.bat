@echo off
REM Write sdk/metadata/sdk-metadata.json (maintainer-only, CMD only).
setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

if "%~1"=="" (
    echo ERROR: generate-plugin-sdk-metadata.bat requires OUTPUT_SDK_DIR argument.
    exit /b 2
)

set "SDK_OUT=%~1"
set "META_DIR=%SDK_OUT%\metadata"
set "META_JSON=%META_DIR%\sdk-metadata.json"

if not defined CODEBLOCKS_VERSION set "CODEBLOCKS_VERSION=25.03"
if not defined GCC_EXE set "GCC_EXE=gcc"
if not defined WX_DLL set "WX_DLL=wxmsw334u_gcc_custom.dll"
if not defined WX_WIDGETS_VERSION set "WX_WIDGETS_VERSION=3.3.4"
if not defined WX_BASENAME set "WX_BASENAME=gcc_custom"
if not defined TARGET_ARCH set "TARGET_ARCH=x86_64"
if not defined SVN_REV set "SVN_REV=0"

if not defined META_DLL_CB (
    echo ERROR: META_DLL_CB not set.
    exit /b 1
)
if not defined META_LIB_CB (
    echo ERROR: META_LIB_CB not set.
    exit /b 1
)
if not defined META_LIB_WX (
    echo ERROR: META_LIB_WX not set.
    exit /b 1
)

for %%F in ("%META_DLL_CB%" "%META_LIB_CB%" "%META_LIB_WX%") do (
    if not exist "%%~fF" (
        echo ERROR: missing file for metadata: %%~fF
        exit /b 1
    )
)

set "GCC_VERSION="
for /f "usebackq delims=" %%v in (`"%GCC_EXE%" -dumpversion 2^>nul`) do set "GCC_VERSION=%%v"
if not defined GCC_VERSION (
    echo ERROR: could not read compiler version from %GCC_EXE%.
    exit /b 1
)

set "GCC_MACHINE="
for /f "usebackq delims=" %%v in (`"%GCC_EXE%" -dumpmachine 2^>nul`) do set "GCC_MACHINE=%%v"
if not defined GCC_MACHINE (
    echo ERROR: could not read compiler target from %GCC_EXE%.
    exit /b 1
)

set "MINGW_EXC=null"
"%GCC_EXE%" -v 2>"%TEMP%\cb_sdk_gcc_v.txt" 1>nul
findstr /I /C:"seh" "%TEMP%\cb_sdk_gcc_v.txt" >nul 2>&1 && set "MINGW_EXC=seh"
if "!MINGW_EXC!"=="null" (
    findstr /I /C:"dwarf" "%TEMP%\cb_sdk_gcc_v.txt" >nul 2>&1 && set "MINGW_EXC=dwarf"
)
del "%TEMP%\cb_sdk_gcc_v.txt" 2>nul

call :Sha256Upper "%META_DLL_CB%" SHA_DLL
if errorlevel 1 exit /b 1
call :Sha256Upper "%META_LIB_CB%" SHA_LIB_CB
if errorlevel 1 exit /b 1
call :Sha256Upper "%META_LIB_WX%" SHA_LIB_WX
if errorlevel 1 exit /b 1

for %%A in ("%META_DLL_CB%") do set "SIZE_DLL=%%~zA"
for %%A in ("%META_LIB_CB%") do set "SIZE_LIB_CB=%%~zA"
for %%A in ("%META_LIB_WX%") do set "SIZE_LIB_WX=%%~zA"

set "DIST_ID=%CODEBLOCKS_VERSION%"
if not "%SVN_REV%"=="0" if defined SVN_REV set "DIST_ID=%CODEBLOCKS_VERSION%@%SVN_REV%"

if not exist "%META_DIR%" mkdir "%META_DIR%" >nul 2>&1

>"%META_JSON%" (
    echo {
    echo   "format_version": 1,
    echo   "sdk_version_major": 2,
    echo   "sdk_version_minor": 26,
    echo   "sdk_version_release": 0,
    echo   "platform": "windows",
    echo   "codeblocks_version": "%CODEBLOCKS_VERSION%",
    echo   "svn_revision": %SVN_REV%,
    echo   "distribution_build_identity": "%DIST_ID%",
    echo   "wx_widgets_version": "%WX_WIDGETS_VERSION%",
    echo   "wx_basename": "%WX_BASENAME%",
    echo   "wx_dll_name": "%WX_DLL%",
    echo   "target_architecture": "%TARGET_ARCH%",
    echo   "compiler": {
    echo     "executable_basename": "gcc",
    echo     "version": "%GCC_VERSION%",
    echo     "target_triplet": "%GCC_MACHINE%",
    if /I "!MINGW_EXC!"=="null" (
        echo     "mingw_exception_model": null
    ) else (
        echo     "mingw_exception_model": "!MINGW_EXC!"
    )
    echo   },
    echo   "include_directories_relative_to_sdk": [
    echo     "codeblocks",
    echo     "codeblocks/tinyxml",
    echo     "codeblocks/scripting/include",
    echo     "codeblocks/scripting/bindings",
    echo     "codeblocks/wxscintilla/include",
    echo     "wx/include",
    echo     "wx/lib/gcc_dll/mswu"
    echo   ],
    echo   "compiler_defines": [
    echo     "BUILDING_PLUGIN",
    echo     "CB_PRECOMP",
    echo     "WX_PRECOMP",
    echo     "HAVE_W32API_H",
    echo     "__WXMSW__",
    echo     "WXUSINGDLL",
    echo     "cbDEBUG",
    echo     "NOPCH",
    echo     "wxUSE_UNICODE",
    echo     "_WIN64"
    echo   ],
    echo   "artifacts_sha256": {
    echo     "codeblocks_dll": "!SHA_DLL!",
    echo     "libcodeblocks_a": "!SHA_LIB_CB!",
    echo     "libwx_import_a": "!SHA_LIB_WX!"
    echo   },
    echo   "artifacts_size_bytes": {
    echo     "codeblocks_dll": !SIZE_DLL!,
    echo     "libcodeblocks_a": !SIZE_LIB_CB!,
    echo     "libwx_import_a": !SIZE_LIB_WX!
    echo   },
    echo   "linker": {
    echo     "windows": {
    echo       "import_libs_relative_to_sdk": [
    echo         "lib/libcodeblocks.a",
    echo         "lib/libwxmsw33u.a"
    echo       ],
    echo       "link_libraries": [
    echo         "codeblocks",
    echo         "wxmsw33u"
    echo       ],
    echo       "runtime_dlls_relative_to_host": [
    echo         "codeblocks.dll",
    echo         "%WX_DLL%"
    echo       ],
    echo       "host_search_path_notes": "Link with -L sdk/lib; load host DLLs from directory containing codeblocks.exe at runtime.",
    echo       "plugin_dll_suffix": ".dll"
    echo     }
    echo   }
    echo }
)

if not exist "%META_JSON%" (
    echo ERROR: failed to write %META_JSON%
    exit /b 1
)

exit /b 0

:Sha256Upper
set "HASH_SRC=%~1"
set "HASH_LINE="
for /f "usebackq delims=" %%h in (`certutil -hashfile "!HASH_SRC!" SHA256 ^| findstr /r /v "CertUtil" ^| findstr /r /v "SHA256"`) do set "HASH_LINE=%%h"
set "HASH_LINE=!HASH_LINE: =!"
if not defined HASH_LINE (
    echo ERROR: certutil SHA256 failed for !HASH_SRC!
    exit /b 1
)
set "HASH_LINE=!HASH_LINE:a=A!"
set "HASH_LINE=!HASH_LINE:b=B!"
set "HASH_LINE=!HASH_LINE:c=C!"
set "HASH_LINE=!HASH_LINE:d=D!"
set "HASH_LINE=!HASH_LINE:e=E!"
set "HASH_LINE=!HASH_LINE:f=F!"
set "%~2=!HASH_LINE!"
exit /b 0