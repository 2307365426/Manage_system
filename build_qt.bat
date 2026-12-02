@echo off
rem ============================================================
rem  build_qt.bat -- one-click build for the Qt project
rem  Toolchain: Qt 6.12.0 (MinGW 64-bit) + mingw32-make
rem  Output: build\release\Manage_system.exe
rem  ASCII-only on purpose: cmd.exe parses .bat in the ANSI codepage.
rem ============================================================
setlocal
cd /d "%~dp0"

set "QTDIR=D:\QT\6.12.1\mingw_64"
set "MINGWDIR=D:\QT\Tools\mingw1510_64"
set "PATH=%QTDIR%\bin;%MINGWDIR%\bin;%PATH%"

if not exist "%QTDIR%\bin\qmake.exe" (
    echo [ERROR] qmake not found: %QTDIR%\bin\qmake.exe
    echo         Edit QTDIR at the top of this file.
    pause
    exit /b 1
)

if not exist build mkdir build
pushd build

qmake ..\Manage_system.pro -spec win32-g++
if errorlevel 1 goto :failed

mingw32-make -j8
if errorlevel 1 goto :failed

popd
echo.
echo   [OK] build\release\Manage_system.exe
echo.
pause
exit /b 0

:failed
popd
echo.
echo [ERROR] build failed.
pause
exit /b 1
