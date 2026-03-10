@echo off
setlocal

set "ROOT=%~dp0"
set "SRC=%ROOT%src"
set "BUILD=%SRC%\.state\cmake-release"
set "CMAKE_EXE=C:\Qt\Tools\CMake_64\bin\cmake.exe"
set "MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin"
set "QT_PREFIX=C:\Qt\6.10.2\mingw_64"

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

echo [INFO] Configure Release: "%BUILD%"
"%CMAKE_EXE%" -S "%SRC%" -B "%BUILD%" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_PREFIX%"
if errorlevel 1 exit /b 1

echo [INFO] Build Release
"%CMAKE_EXE%" --build "%BUILD%" --config Release --parallel 6
if errorlevel 1 exit /b 1

echo [OK] Release build completed.
exit /b 0
