@echo off
setlocal enabledelayedexpansion

:: VS build script for Phase2
set SRC_DIR=%CD%\Phase2
set BUILD_DIR=%SRC_DIR%\build\vs2022

echo Calling Visual Studio Developer Command Prompt...
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=amd64
if errorlevel 1 (
  echo VsDevCmd failed with error %errorlevel%
  exit /b %errorlevel%
)

if exist "%BUILD_DIR%\CMakeCache.txt" (
  echo Removing %BUILD_DIR%\CMakeCache.txt
  del /q "%BUILD_DIR%\CMakeCache.txt"
)
if exist "%BUILD_DIR%\CMakeFiles" (
  echo Removing %BUILD_DIR%\CMakeFiles
  rmdir /s /q "%BUILD_DIR%\CMakeFiles"
)

echo Configuring Phase2 with Visual Studio 17 2022 (x64)...
cmake -S "%SRC_DIR%" -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/vcpkg/installed/x64-windows"
if errorlevel 1 (
  echo CMake configure failed with error %errorlevel%
  exit /b %errorlevel%
)

echo Building RelWithDebInfo (Phase2)...
cmake --build "%BUILD_DIR%" --config RelWithDebInfo --parallel
if errorlevel 1 (
  echo RelWithDebInfo build failed with error %errorlevel%
  exit /b %errorlevel%
)

echo Building Debug (Phase2)...
cmake --build "%BUILD_DIR%" --config Debug --parallel
if errorlevel 1 (
  echo Debug build failed with error %errorlevel%
  exit /b %errorlevel%
)

echo Phase2 builds completed successfully.
endlocal
