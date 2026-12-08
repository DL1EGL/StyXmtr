@echo off
rem Build StyleGallery on Windows: load the MSVC environment, then CMake with Ninja.
rem Usage: styleguide\preview\build_windows.cmd [Qt path]
rem Result: styleguide\preview\build\stylegallery.exe
setlocal
set "QTDIR=%~1"
if "%QTDIR%"=="" set "QTDIR=C:\Qt\6.8.3\msvc2022_64"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%QTDIR%\bin;%PATH%"
cd /d "%~dp0"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QTDIR%" || exit /b 1
cmake --build build || exit /b 1
