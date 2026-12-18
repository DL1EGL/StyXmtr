@echo off
rem Refresh translations: extract texts from the QML (lupdate), insert translations
rem from tools\translations.py, build .qm (lrelease). The .qm files live
rem in the repository so that the Pi builds without Qt Linguist.
setlocal
cd /d "%~dp0.."
set "QTBIN=C:\Qt\6.8.3\msvc2022_64\bin"
for %%L in (en es fr it pt) do (
    "%QTBIN%\lupdate.exe" -silent -no-obsolete -I src -source-language de -target-language %%L src\app\qml src\app\midi.h src\app\midi.cpp src\app\console.h src\app\console.cpp src\app\scope_schemes.h src\app\scope_schemes.cpp src\app\radio.cpp src\core\licensing.cpp -ts src\app\i18n\styxmtr_%%L.ts || exit /b 1
)
python tools\translations.py src\app\i18n || exit /b 1
for %%L in (en es fr it pt) do (
    "%QTBIN%\lrelease.exe" -silent src\app\i18n\styxmtr_%%L.ts -qm src\app\i18n\styxmtr_%%L.qm || exit /b 1
)
echo Uebersetzungen erneuert.
