#!/usr/bin/env bash
# Build StyXmtr for Linux and package it as an archive. Runs on the machine
# the archive is for, in the source tree: on the Raspberry Pi 5 (aarch64) or on
# a PC (x86_64), each with Debian 13 or another system with Qt 6.8 or newer.
#
#     bash tools/build_release_linux.sh [--skip-tests] [--rade <path/rade_speech.so>]
#                                       [--qt <Qt prefix, e.g. /opt/Qt/6.8.3/gcc_64>]
#
# Result: dist/StyXmtr-<version>-linux-arm64.tar.gz or -linux-x64.tar.gz with
# the three programs, rade_speech.so, install.sh, notices and licenses. RADE
# comes with the archive, so it works without LogRunner: without --rade the
# script takes build/rade/rade_speech.so and builds it with native/rade/build.sh
# if it is missing (needs autoconf, automake, libtool). On the
# target Qt comes from the system packages (install.sh fetches them). The
# archive runs on systems whose glibc is at least as new as the build machine's.
#
# With --qt the archive brings its own Qt (from aqt), for systems whose Qt is
# older than 6.8, such as Linux Mint 22 / Ubuntu 24.04: build there, so that the
# glibc fits. Result: -linux-x64-qt.tar.gz with lib/, plugins/, qml/,
# libexec/QtWebEngineProcess, resources/ and translations/ next to the programs,
# laid out like the Qt prefix, so that the run paths Qt ships with keep working.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# A build folder of its own, configured without the development search paths
# (STYXMTR_RADE_DEV_DIR, STYXMTR_ORT_DIR), which would end up inside the program.
# The development build in build/linux stays as it is.
BUILD="$ROOT/build/release-linux"
DIST="$ROOT/dist"
BUNDLE="$DIST/StyXmtr"
SKIP_TESTS=0
RADE=""
QT_DIR=""

while [[ $# -gt 0 ]]; do
    case $1 in
        --skip-tests) SKIP_TESTS=1; shift ;;
        --rade) RADE=$2; shift 2 ;;
        --qt) QT_DIR=$2; shift 2 ;;
        *) echo "unbekannter Schalter: $1" >&2; exit 2 ;;
    esac
done

case $(uname -m) in
    aarch64) PLATFORM=linux-arm64; ELF_MACHINE=183 ;;
    x86_64)  PLATFORM=linux-x64;   ELF_MACHINE=62 ;;
    *) echo "nur fuer aarch64 und x86_64, hier: $(uname -m)" >&2; exit 1 ;;
esac

# The machine field of an ELF file (offset 18): 183 aarch64, 62 x86_64.
# A library for the other architecture would only fail on the target.
elf_machine() { od -An -tu2 -j18 -N2 "$1" 2>/dev/null | tr -d ' '; }
matches_platform() { [[ "$(elf_machine "$1")" == "$ELF_MACHINE" ]]; }

SUFFIX=$PLATFORM
CONFIGURE_QT=()
if [[ -n $QT_DIR ]]; then
    [[ -f $QT_DIR/lib/libQt6Core.so.6 ]] || { echo "kein Qt unter $QT_DIR" >&2; exit 1; }
    command -v patchelf >/dev/null 2>&1 || { echo "patchelf fehlt: sudo apt install patchelf" >&2; exit 1; }
    SUFFIX=$PLATFORM-qt
    CONFIGURE_QT=(-DCMAKE_PREFIX_PATH="$QT_DIR")
    BUILD="$ROOT/build/release-linux-qt"
fi

# RADE: our own build from native/rade, made here if it is missing or built
# for another platform. A release without RADE is not acceptable.
if [[ -z $RADE ]]; then
    RADE="$ROOT/build/rade/rade_speech.so"
    if [[ ! -f $RADE ]] || ! matches_platform "$RADE"; then
        echo "== RADE bauen (native/rade/build.sh)"
        rm -f "$RADE"
        bash "$ROOT/native/rade/build.sh" >/dev/null || {
            echo "RADE liess sich nicht bauen: sudo apt install build-essential cmake autoconf automake libtool" >&2
            exit 1
        }
    fi
fi
[[ -f $RADE ]] && matches_platform "$RADE" || { echo "rade_speech.so fehlt oder passt nicht zu $PLATFORM: $RADE" >&2; exit 1; }

echo "== $PLATFORM: konfigurieren und bauen"
cd "$ROOT"
# Without libudev-dev CMake silently builds a version without MX Creative Console
# (STYXMTR_NO_HIDAPI): not acceptable for a release.
if ! pkg-config --exists libudev; then
    echo "libudev-dev fehlt - ohne baut StyXmtr ohne MX Creative Console:" >&2
    echo "    sudo apt install libudev-dev" >&2
    exit 1
fi
# ONNX Runtime for Mic NR; StyXmtr looks for it next to the program.
ORT="${STYXMTR_ORT_LIB:-$ROOT/../deps/onnxruntime-1.32.0/$PLATFORM/libonnxruntime.so}"
if [[ -f $ORT ]] && ! matches_platform "$ORT"; then
    echo "Hinweis: $ORT ist nicht fuer $PLATFORM gebaut - weggelassen." >&2
    ORT=""
fi
# whisper.cpp for the transcription (tools/build_whisper.sh); models are downloaded on request.
WHISPER_LIB="${STYXMTR_WHISPER_LIBDIR:-$ROOT/../deps/whisper.cpp-1.9.6/$PLATFORM/lib}"
cmake --preset linux -B "$BUILD" -DSTYXMTR_RADE_DEV_DIR= -DSTYXMTR_ORT_DIR= -DSTYXMTR_WHISPER_DIR= -DSTYXMTR_OPUSMT_DIR= \
    -DSTYXMTR_WEBSDR="${STYXMTR_WEBSDR:-OFF}" \
    "${CONFIGURE_QT[@]}" >/dev/null
cmake --build "$BUILD" -j"$(nproc)"
if [[ $SKIP_TESTS -eq 0 ]]; then
    echo "== Testen"
    # The release build knows no search path for RADE and ONNX Runtime; the
    # tests find them through these variables.
    PLUTOTRX_CONFIG="$(mktemp -d)" PLUTOTRX_RADE_LIB="$RADE" STYXMTR_ORT_LIB="$ORT" \
        ctest --test-dir "$BUILD" --output-on-failure
fi
VERSION="$("$BUILD/styxmtr-service" --version | awk '{print $NF}')"
echo "== Version $VERSION"

rm -rf "$BUNDLE"
mkdir -p "$BUNDLE"
for program in styxmtr styxmtr-service styxmtr-calibrate; do
    install -m 755 "$BUILD/$program" "$BUNDLE/$program"
done
strip "$BUNDLE"/styxmtr* || true
install -m 755 "$RADE" "$BUNDLE/rade_speech.so"
strip --strip-unneeded "$BUNDLE/rade_speech.so" || true
if [[ -n $ORT && -f $ORT ]]; then
    install -m 755 "$ORT" "$BUNDLE/libonnxruntime.so"
else
    echo "Hinweis: ONNX Runtime fuer $PLATFORM nicht gefunden - Mic NR geht dann nicht." >&2
fi
if [[ -f $WHISPER_LIB/libwhisper.so ]] && matches_platform "$(readlink -f "$WHISPER_LIB/libwhisper.so")"; then
    cp -a "$WHISPER_LIB"/libwhisper.so* "$WHISPER_LIB"/libggml*.so* "$BUNDLE/"
else
    echo "Hinweis: whisper.cpp fuer $PLATFORM nicht in $WHISPER_LIB (tools/build_whisper.sh) - Transcription geht dann nicht." >&2
fi
install -m 755 "$ROOT/packaging/linux/install.sh" "$BUNDLE/install.sh"
# Icon for the start menu entry and the desktop launcher (install.sh).
install -m 644 "$ROOT/src/app/images/icon_256.png" "$BUNDLE/styxmtr.png"
cp "$ROOT/packaging/LIESMICH.txt" "$ROOT/packaging/THIRD-PARTY-NOTICES.txt" "$BUNDLE/"
cp -r "$ROOT/packaging/licenses" "$BUNDLE/licenses"

if [[ -n $QT_DIR ]]; then
    echo "== Qt aus $QT_DIR mitnehmen"
    # Plugins: X11 and Wayland, TLS, image formats, input methods, themes
    # (file dialogs via the portal). Not eglfs (no desktop).
    mkdir -p "$BUNDLE/plugins/platforms"
    for plugin in libqxcb.so libqwayland-egl.so libqwayland-generic.so libqoffscreen.so; do
        cp "$QT_DIR/plugins/platforms/$plugin" "$BUNDLE/plugins/platforms/"
    done
    for dir in xcbglintegrations wayland-decoration-client wayland-graphics-integration-client \
               wayland-shell-integration platforminputcontexts imageformats iconengines tls \
               networkinformation platformthemes; do
        [[ -d $QT_DIR/plugins/$dir ]] && cp -r "$QT_DIR/plugins/$dir" "$BUNDLE/plugins/"
    done
    # QML: the modules qmlimportscanner finds in src/app/qml, as whole top folders.
    mkdir -p "$BUNDLE/qml"
    for top in $("$QT_DIR/libexec/qmlimportscanner" -rootPath "$ROOT/src/app/qml" -importPath "$QT_DIR/qml" |
                 sed -n 's|.*"path": *"'"$QT_DIR"'/qml/\([^/"]*\).*|\1|p' | sort -u); do
        cp -r "$QT_DIR/qml/$top" "$BUNDLE/qml/"
    done
    # Qt WebEngine (multimedia beacon): helper process, resources, locales.
    mkdir -p "$BUNDLE/libexec" "$BUNDLE/translations/qtwebengine_locales"
    cp "$QT_DIR/libexec/QtWebEngineProcess" "$BUNDLE/libexec/"
    cp -r "$QT_DIR/resources" "$BUNDLE/"
    for locale in de en-US es fr it pt-BR pt-PT; do
        cp "$QT_DIR/translations/qtwebengine_locales/$locale.pak" "$BUNDLE/translations/qtwebengine_locales/"
    done
    for language in de en es fr it pt; do
        cp "$QT_DIR"/translations/qt*_"$language".qm "$BUNDLE/translations/" 2>/dev/null || true
    done
    # Libraries: whatever programs, plugins and the helper process load from Qt
    # (their run paths point into the still empty lib/, hence LD_LIBRARY_PATH).
    mkdir -p "$BUNDLE/lib"
    find "$BUNDLE" -type f \( -name '*.so' -o \( -name 'styxmtr*' ! -name '*.png' \) -o -name QtWebEngineProcess \) -print0 |
        LD_LIBRARY_PATH="$QT_DIR/lib" xargs -0 -n1 ldd 2>/dev/null | awk -v q="$QT_DIR/lib/" 'index($3, q) == 1 {print $3}' | sort -u |
        while read -r lib; do cp -L "$lib" "$BUNDLE/lib/"; done
    # The programs find lib/ next to them; Qt finds the rest through qt.conf
    # (also next to the helper process, which looks for its own).
    for program in styxmtr styxmtr-service styxmtr-calibrate; do
        patchelf --set-rpath '$ORIGIN/lib' "$BUNDLE/$program"
    done
    printf '[Paths]\nPrefix=.\n' > "$BUNDLE/qt.conf"
    printf '[Paths]\nPrefix=..\n' > "$BUNDLE/libexec/qt.conf"
    cp "$QT_DIR/../../Licenses/"* "$BUNDLE/licenses/" 2>/dev/null || true
    missing=$(find "$BUNDLE" -type f \( -name '*.so*' -o \( -name 'styxmtr*' ! -name '*.png' \) -o -name QtWebEngineProcess \) -print0 |
              xargs -0 -n1 env -u LD_LIBRARY_PATH ldd 2>/dev/null | grep -c "libQt6.*not found" || true)
    [[ $missing -eq 0 ]] || { echo "Qt-Bibliotheken fehlen im Buendel ($missing)" >&2; exit 1; }
    echo "   $(du -sh "$BUNDLE" | cut -f1) im Buendel, $(ls "$BUNDLE/lib" | wc -l) Bibliotheken"
fi

ARCHIVE="$DIST/StyXmtr-$VERSION-$SUFFIX.tar.gz"
tar -C "$DIST" -czf "$ARCHIVE" StyXmtr
echo "Fertig: $ARCHIVE ($(du -h "$ARCHIVE" | cut -f1))"
