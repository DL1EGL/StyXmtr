@echo off
rem Start StyXmtr from the build folder. The exe needs the Qt DLLs; until
rem there is an installer, they come from the Qt installation.
rem Usage: tools\start_windows.cmd [--no-tx] [further options]
setlocal
set "PATH=C:\Qt\6.8.3\msvc2022_64\bin;%PATH%"
cd /d "%~dp0.."
start "" "build\windows\styxmtr.exe" %*
