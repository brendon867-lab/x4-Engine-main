@echo off
setlocal enabledelayedexpansion

:: Call Visual Studio dev command prompt for x64
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=amd64
if errorlevel 1 (
  echo VsDevCmd failed with error %errorlevel%
  exit /b %errorlevel%
)

:: Configure with Ninja (force MSVC)
:: Clean previous CMake cache to avoid generator/platform mismatch
if exist Phase2\build\debug\CMakeCache.txt (
  echo Removing Phase2\build\debug\CMakeCache.txt
  del /q Phase2\build\debug\CMakeCache.txt
)
if exist Phase2\build\debug\CMakeFiles (
  echo Removing Phase2\build\debug\CMakeFiles
  rmdir /s /q Phase2\build\debug\CMakeFiles
)

cmake -S Phase2 -B Phase2\build\debug -G Ninja -DCMAKE_C_COMPILER=cl.exe -DCMAKE_CXX_COMPILER=cl.exe -DCMAKE_MAKE_PROGRAM="%CD%\\.ninja\\ninja.exe" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_PREFIX_PATH="C:/vcpkg/installed/x64-windows" -DCMAKE_BUILD_TYPE=Debug
if errorlevel 1 (
  echo CMake configure failed with error %errorlevel%
  exit /b %errorlevel%
)

:: Build (pass a valid -j to ninja)
cmake --build Phase2\build\debug -- -j 0
if errorlevel 1 (
  echo Build failed with error %errorlevel%
  exit /b %errorlevel%
)

:: Run the PowerShell script to link compile_commands.json
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/make_compile_commands_link.ps1 -BuildDir Phase2/build/debug
if errorlevel 1 (
  echo PowerShell script failed with error %errorlevel%
  exit /b %errorlevel%
)

echo All done.
endlocal
