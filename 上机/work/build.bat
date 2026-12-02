@echo off
cd /d "%~dp0"
mingw32-make -j4
if %ERRORLEVEL% NEQ 0 (
    echo Build failed!
    exit /b %ERRORLEVEL%
)
echo Build succeeded: build\backrooms.exe
