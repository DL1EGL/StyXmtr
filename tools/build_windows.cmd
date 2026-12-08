@echo off
rem Build and test on Windows: load the MSVC environment, then CMake presets.
rem Usage: tools\build_windows.cmd          (build and test)
rem        tools\build_windows.cmd nur      (build only)
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
cd /d "%~dp0.."
cmake --preset windows || exit /b 1
cmake --build --preset windows || exit /b 1
if /i "%1"=="nur" exit /b 0
ctest --preset windows || exit /b 1
