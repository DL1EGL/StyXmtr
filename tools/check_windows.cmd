@echo off
rem Build and test StyXmtr on Windows, without GitHub.
rem Usage: tools\check_windows.cmd           Release: build, all tests
rem        tools\check_windows.cmd debug     in addition Debug (without tst_app, tst_rig)
rem
rem Builds into build\check-release and build\check-debug, next to the build
rem of build_windows.cmd, which it does not touch. The tests use a settings
rem folder of their own and open no windows. The last line says "CHECK OK"
rem or "CHECK FAILED"; the exit code is 0 or 1.
rem Another Visual Studio: set STYXMTR_VCVARS to its vcvars64.bat.
setlocal
if not defined STYXMTR_VCVARS set "STYXMTR_VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
call "%STYXMTR_VCVARS%" >nul || (echo vcvars64.bat nicht gefunden: %STYXMTR_VCVARS% & exit /b 1)
for %%I in ("%STYXMTR_VCVARS%\..\..\..\..") do set "VSROOT=%%~fI"
set "PATH=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;C:\Qt\6.8.3\msvc2022_64\bin;%PATH%"
cd /d "%~dp0.."

set "STYXMTR_HOME=%TEMP%\styxmtr-check-%RANDOM%"
set STYXMTR_NO_OPEN=1
set "PLUTOTRX_CONFIG=%STYXMTR_HOME%\cfg.json"
set FAILED=0
if not exist build mkdir build

call :run Release ""
if /i "%~1"=="debug" call :run Debug skip-realtime

rmdir /s /q "%STYXMTR_HOME%" 2>nul
if "%FAILED%"=="0" (
    echo CHECK OK ^(Windows^)
    exit /b 0
)
echo CHECK FAILED ^(Windows^)
exit /b 1

:run
set "CONFIG=%~1"
if /i "%CONFIG%"=="Release" (set "DIR=build\check-release") else (set "DIR=build\check-debug")
echo == %CONFIG%: konfigurieren
cmake --preset windows -B %DIR% -DCMAKE_BUILD_TYPE=%CONFIG% > %DIR%.configure.log 2>&1
if errorlevel 1 (
    type %DIR%.configure.log
    echo == %CONFIG%: KONFIGURIEREN FEHLGESCHLAGEN
    set FAILED=1
    exit /b 0
)
echo == %CONFIG%: bauen
cmake --build %DIR% > %DIR%.build.log 2>&1
if errorlevel 1 (
    findstr /i /c:"error" %DIR%.build.log
    echo == %CONFIG%: BAUEN FEHLGESCHLAGEN ^(%DIR%.build.log^)
    set FAILED=1
    exit /b 0
)
echo == %CONFIG%: testen
rem Without optimization the DSP chain does not keep up in real time.
if "%~2"=="skip-realtime" (
    ctest --test-dir %DIR% --output-on-failure --exclude-regex "^tst_(app|rig)$"
) else (
    ctest --test-dir %DIR% --output-on-failure
)
if errorlevel 1 (
    echo == %CONFIG%: TESTS FEHLGESCHLAGEN
    set FAILED=1
    exit /b 0
)
echo == %CONFIG%: gruen
exit /b 0
