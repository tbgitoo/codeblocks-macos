@echo off
REM Build W2ToolTest.zip: clone shipped openfileslist.zip, replace manifest (wx-safe on Windows).
setlocal
set "DIST=%~1"
set "HERE=%~dp0"
if "%DIST%"=="" (
    echo Usage: regenerate-w2-tooltest-zip.bat STAGED_DISTRIBUTION_ROOT
    exit /b 2
)
set "SHELL_ZIP=%DIST%\share\codeblocks\openfileslist.zip"
if not exist "%SHELL_ZIP%" set "SHELL_ZIP=%DIST%\share\CodeBlocks\openfileslist.zip"
if not exist "%SHELL_ZIP%" (
    echo ERROR: openfileslist.zip not found under %DIST%\share
    exit /b 1
)
python "%HERE%build_w2_tooltest_zip.py" "%DIST%"
exit /b %ERRORLEVEL%