"""Build StyXmtr for Windows and package it as an installer.

    "../LogRunner/.venv/Scripts/python.exe" tools/build_release.py [--skip-tests]

1. Configure (so that the build date of the beta is today), build, all tests, in
   build\\release-windows. That folder is configured without the development
   search paths (STYXMTR_RADE_DEV_DIR, STYXMTR_ORT_DIR), which would end up inside
   the program; the development build in build\\windows stays as it is.
2. dist\\StyXmtr: the three programs, rade_speech.dll, libmp3lame.dll, onnxruntime.dll, libiio with libxml2,
   libusb and libserialport, the Visual C++ runtime, notices and
   licenses; windeployqt adds Qt.
3. Inno Setup: dist\\StyXmtr-<version>-win64-setup.exe.

Nothing is uploaded - that remains a separate decision.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "release-windows"
DIST = ROOT / "dist"
BUNDLE = DIST / "StyXmtr"
QT_BIN = Path("C:/Qt/6.8.3/msvc2022_64/bin")
# RADE: as built by native/rade/build.sh, otherwise from the AdalmPluto project.
RADE = next((p for p in (ROOT / "build" / "rade" / "rade_speech.dll",
                         ROOT.parent / "AdalmPluto" / "plutotrx" / "native" / "rade_speech.dll") if p.is_file()),
            ROOT / "build" / "rade" / "rade_speech.dll")
PROGRAMS = ("styxmtr.exe", "styxmtr-service.exe", "styxmtr-calibrate.exe")
# Ship libiio: libiio.dll and what it loads, from the installation of
# libiio 0.26 (the libiio-0.26 setup.exe puts them into System32). Windows looks
# for a DLL in the program folder first; StyXmtr loads libiio.dll via
# LoadLibrary, so it is enough to put it next to the .exe.
LIBIIO_DIR = Path(os.environ.get("STYXMTR_LIBIIO_SRC") or (Path(os.environ.get("SystemRoot", "C:/Windows")) / "System32"))
LIBIIO_DLLS = ("libiio.dll", "libxml2.dll", "libusb-1.0.dll", "libserialport-0.dll")
LAME_DLL = Path(os.environ.get("STYXMTR_LAME_DLL") or "C:/vcpkg/installed/x64-windows/bin/libmp3lame.dll")
# ONNX Runtime for the translation, from the NuGet package Microsoft.ML.OnnxRuntime.
ORT_DLL = Path(os.environ.get("STYXMTR_ORT_DLL") or (ROOT.parent / "deps" / "onnxruntime-1.32.0" / "win-x64" / "onnxruntime.dll"))
# whisper.cpp for the transcription (portable build, AVX2, no GGML_NATIVE); the
# models are not shipped but downloaded on request (app/model_download.h).
WHISPER_BIN = Path(os.environ.get("STYXMTR_WHISPER_BIN") or (ROOT.parent / "deps" / "whisper.cpp-1.9.6" / "win-x64" / "bin"))
WHISPER_DLLS = ("whisper.dll", "ggml.dll", "ggml-base.dll", "ggml-cpu.dll")
# Another Visual Studio: set STYXMTR_VCVARS to its vcvars64.bat, as for check_windows.cmd.
VCVARS = Path(os.environ.get("STYXMTR_VCVARS")
              or "C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat")
VS_ROOT = VCVARS.parents[3]
VC_REDIST = VS_ROOT / "VC" / "Redist" / "MSVC"


def find_iscc() -> Path:
    for base in (os.environ.get("LOCALAPPDATA", ""), os.environ.get("ProgramFiles(x86)", ""),
                 os.environ.get("ProgramFiles", "")):
        candidate = Path(base) / ("Programs" if base == os.environ.get("LOCALAPPDATA") else "") / "Inno Setup 6" / "ISCC.exe"
        if base and candidate.is_file():
            return candidate
    found = shutil.which("ISCC")
    if found:
        return Path(found)
    raise SystemExit("Inno Setup 6 (ISCC.exe) nicht gefunden")


def vc_runtime() -> list[Path]:
    folders = sorted(VC_REDIST.glob("*/x64/Microsoft.VC*.CRT"))
    if not folders:
        print("Hinweis: Laufzeit von Visual C++ nicht gefunden - sie muss dann auf dem Ziel-PC installiert sein.")
        return []
    return sorted(folders[-1].glob("*.dll"))


def version() -> str:
    out = subprocess.run([str(BUILD / "styxmtr-service.exe"), "--version"], capture_output=True, text=True,
                         env={**os.environ, "PATH": str(QT_BIN) + os.pathsep + os.environ["PATH"]}, check=True)
    text = (out.stdout or out.stderr).strip().split()
    return text[-1]


def run_iscc(command: list[str], attempts: int = 3, pause: float = 5.0) -> None:
    """Run Inno Setup; again only if the fresh setup.exe was locked while it was written.

    That happened with 0.8.1b34 and b38 ("Resource update error: EndUpdateResource"),
    presumably the virus scanner; the next attempt went through. Any other error ends
    the build at once.
    """
    for attempt in range(1, attempts + 1):
        done = subprocess.run(command, capture_output=True, text=True, errors="replace")
        output = done.stdout + done.stderr
        if output.strip():
            print(output.strip(), flush=True)
        if done.returncode == 0:
            return
        if "EndUpdateResource" not in output or attempt == attempts:
            raise SystemExit(f"Inno Setup ist gescheitert (Code {done.returncode}, Versuch {attempt} von {attempts})")
        print(f"   Setup-Datei gesperrt, Versuch {attempt + 1} von {attempts} in {pause:.0f} s", flush=True)
        time.sleep(pause)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--skip-tests", action="store_true", help="nur bauen, ohne die Tests")
    args = parser.parse_args()

    print("== Bauen" + ("" if args.skip_tests else " und testen"))
    build = BUILD.relative_to(ROOT)
    ninja = VS_ROOT / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "Ninja"
    # Ninja goes into the PATH here, not with "set" in the command line: cmd expands
    # %PATH% when it reads the whole line, before vcvars64.bat has added the compiler.
    steps = [f'call "{VCVARS}" >nul',
             f"cmake --preset windows -B {build} -DSTYXMTR_RADE_DEV_DIR= -DSTYXMTR_ORT_DIR= -DSTYXMTR_WHISPER_DIR= -DSTYXMTR_OPUSMT_DIR= -USTYXMTR_PRERELEASE"
             f" -DSTYXMTR_WEBSDR={os.environ.get('STYXMTR_WEBSDR', 'OFF')}",  # ON only for the author's own computers
             f"cmake --build {build}"]
    if not args.skip_tests:
        steps.append(f"ctest --test-dir {build} --output-on-failure")
    # The release build knows no search path for RADE and ONNX Runtime; the tests
    # find them through these variables, and Qt through the PATH.
    env = {**os.environ, "PATH": os.pathsep.join((str(QT_BIN), str(ninja), os.environ["PATH"])),
           "PLUTOTRX_RADE_LIB": str(RADE), "STYXMTR_ORT_LIB": str(ORT_DLL)}
    subprocess.run(f'cmd /s /c "{" && ".join(steps)}"', cwd=ROOT, env=env, check=True)
    ver = version()
    print(f"== Version {ver}")

    # Empty the folder, do not delete it: an open Explorer window would otherwise
    # hold on to it (WinError 32), even when nothing is left in it.
    BUNDLE.mkdir(parents=True, exist_ok=True)
    for entry in BUNDLE.iterdir():
        if entry.is_dir() and not entry.is_symlink():
            shutil.rmtree(entry)
        else:
            entry.unlink()
    for name in PROGRAMS:
        shutil.copy2(BUILD / name, BUNDLE / name)
    # RADE comes with StyXmtr, so it works without LogRunner.
    if not RADE.is_file():
        sys.exit(f"{RADE} fehlt: erst native/rade/build.sh in der MSYS2-Shell MINGW64 bauen.")
    shutil.copy2(RADE, BUNDLE / RADE.name)
    for dll in vc_runtime():
        shutil.copy2(dll, BUNDLE / dll.name)
    missing = [name for name in LIBIIO_DLLS if not (LIBIIO_DIR / name).is_file()]
    if missing:
        raise SystemExit(f"libiio fehlt in {LIBIIO_DIR}: {', '.join(missing)} - libiio-0.26 setup.exe installieren "
                         "oder den Ordner mit STYXMTR_LIBIIO_SRC nennen")
    for name in LIBIIO_DLLS:
        shutil.copy2(LIBIIO_DIR / name, BUNDLE / name)
    # LAME for MP3 (recording), from vcpkg (mp3lame 3.100).
    if not LAME_DLL.is_file():
        raise SystemExit(f"{LAME_DLL} fehlt - vcpkg install mp3lame:x64-windows, oder den Pfad mit STYXMTR_LAME_DLL nennen")
    shutil.copy2(LAME_DLL, BUNDLE / "libmp3lame.dll")
    if not ORT_DLL.is_file():
        raise SystemExit(f"{ORT_DLL} fehlt - ONNX Runtime 1.32 (third_party/onnxruntime/VERSION.txt), "
                         "oder den Pfad mit STYXMTR_ORT_DLL nennen")
    shutil.copy2(ORT_DLL, BUNDLE / "onnxruntime.dll")
    missing = [name for name in WHISPER_DLLS if not (WHISPER_BIN / name).is_file()]
    if missing:
        raise SystemExit(f"whisper.cpp fehlt in {WHISPER_BIN}: {', '.join(missing)} - "
                         "third_party/whisper/VERSION.txt, oder den Ordner mit STYXMTR_WHISPER_BIN nennen")
    for name in WHISPER_DLLS:
        shutil.copy2(WHISPER_BIN / name, BUNDLE / name)
    shutil.copy2(ROOT / "packaging" / "LIESMICH.txt", BUNDLE / "LIESMICH.txt")
    shutil.copy2(ROOT / "packaging" / "THIRD-PARTY-NOTICES.txt", BUNDLE / "THIRD-PARTY-NOTICES.txt")
    shutil.copytree(ROOT / "packaging" / "licenses", BUNDLE / "licenses")

    print("== Qt dazulegen (windeployqt)")
    # Without the shader compilers of the Windows SDK: if the build runs in an
    # MSVC environment (vcvars64), windeployqt otherwise finds dxcompiler.dll and
    # dxil.dll and adds them - 15.8 MB that StyXmtr does not need.
    no_sdk_compilers = ["--no-system-d3d-compiler", "--no-system-dxc-compiler"]
    subprocess.run([str(QT_BIN / "windeployqt.exe"), "--release", "--qmldir", str(ROOT / "src" / "app" / "qml"),
                    "--no-translations", "--no-compiler-runtime", *no_sdk_compilers, "--no-opengl-sw",
                    str(BUNDLE / "styxmtr.exe")], check=True, capture_output=True)
    for helper in ("styxmtr-service.exe", "styxmtr-calibrate.exe"):
        subprocess.run([str(QT_BIN / "windeployqt.exe"), "--release", "--no-translations", "--no-compiler-runtime",
                        *no_sdk_compilers, str(BUNDLE / helper)], check=True, capture_output=True)

    # Counter-check: does the bundle start without Qt in PATH?
    clean = {k: v for k, v in os.environ.items() if k.upper() != "PATH"}
    clean["PATH"] = os.environ.get("SystemRoot", "C:\\Windows") + "\\System32"
    probe = subprocess.run([str(BUNDLE / "styxmtr-service.exe"), "--version"], capture_output=True, text=True,
                           env=clean, timeout=30)
    if probe.returncode != 0:
        raise SystemExit(f"Das Buendel startet nicht ohne Qt im PATH: {probe.stderr}")

    print("== Installer (Inno Setup)")
    iscc = find_iscc()
    run_iscc([str(iscc), "/Q", f"/DAppVersion={ver}", f"/DBundleDir={BUNDLE}", f"/DOutputDir={DIST}",
              str(ROOT / "packaging" / "windows" / "styxmtr.iss")])
    setup = DIST / f"StyXmtr-{ver}-win64-setup.exe"
    if not setup.is_file():
        raise SystemExit(f"Installer fehlt: {setup}")
    files = sum(1 for p in BUNDLE.rglob("*") if p.is_file())
    print(f"\nFertig: {setup} ({setup.stat().st_size / 1e6:.1f} MB, {files} Dateien im Buendel)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
