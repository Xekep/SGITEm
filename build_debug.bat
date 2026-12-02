@echo off
setlocal

set "ROOT=%~dp0"
set "SRC=%ROOT%src"
if not defined BUILD set "BUILD=%SRC%\.state\cmake-debug-qt612"
if not defined CMAKE_EXE set "CMAKE_EXE=C:\Qt\Tools\CMake_64\bin\cmake.exe"
if not defined MINGW_BIN set "MINGW_BIN=C:\Qt\Tools\mingw1510_64\bin"
if not defined QT_PREFIX set "QT_PREFIX=C:\Qt\6.12.1\mingw_64"
if not defined APP_OUTPUT_DIR set "APP_OUTPUT_DIR=%SRC%\build"

if not exist "%CMAKE_EXE%" (
    echo [ERROR] CMake not found: "%CMAKE_EXE%"
    exit /b 1
)
if not exist "%MINGW_BIN%\mingw32-make.exe" (
    echo [ERROR] MinGW make not found: "%MINGW_BIN%\mingw32-make.exe"
    exit /b 1
)
if not exist "%QT_PREFIX%\lib\cmake\Qt6\Qt6Config.cmake" (
    echo [ERROR] Qt6Config.cmake not found under "%QT_PREFIX%"
    exit /b 1
)

set "PATH=%MINGW_BIN%;%PATH%"

echo [INFO] Configure Debug: "%BUILD%"
"%CMAKE_EXE%" -S "%SRC%" -B "%BUILD%" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="%QT_PREFIX%" -DAPP_OUTPUT_DIR="%APP_OUTPUT_DIR%" -DBUILD_KEYGEN_TEST=ON
if errorlevel 1 exit /b 1

echo [INFO] Build Debug
"%CMAKE_EXE%" --build "%BUILD%" --config Debug --parallel 6
if errorlevel 1 exit /b 1

echo [OK] Debug build completed.
exit /b 0
