#!/usr/bin/env bash
# Build StyXmtr for macOS (arm64) and package it as an archive.
# Runs on the Mac, in the source tree; Qt 6.8.3 is installed via aqt under ~/Qt:
#
#     bash tools/build_release_mac.sh [--skip-tests] [--rade <rade_speech.dylib>]
#                                     [--libiio <iio.framework>]
#
# Result: dist/StyXmtr-<version>-macos-arm64.zip (unpacked next to it in
# dist/StyXmtr-<version>/StyXmtr) with StyXmtr.app (Qt,
# WebEngine, service, calibration, rade_speech.dylib, iio.framework), notices
# and licenses. Ad hoc signed; without a Developer ID Gatekeeper asks on the first
# start (right-click > Open). Nothing is uploaded.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# A build folder of its own, configured without the development search paths
# (STYXMTR_RADE_DEV_DIR, STYXMTR_ORT_DIR), which would end up inside the program.
# The development build in build/macos stays as it is.
BUILD="$ROOT/build/release-macos"
DIST="$ROOT/dist"
QT="${STYXMTR_QT:-$HOME/Qt/6.8.3/macos}"
SKIP_TESTS=0
RADE=""
LIBIIO=""

while [[ $# -gt 0 ]]; do
    case $1 in
        --skip-tests) SKIP_TESTS=1; shift ;;
        --rade) RADE=$2; shift 2 ;;
        --libiio) LIBIIO=$2; shift 2 ;;
        *) echo "unbekannter Schalter: $1" >&2; exit 2 ;;
    esac
done
export PATH="/opt/homebrew/bin:$QT/bin:$PATH"

if [[ -z $RADE ]]; then
    for candidate in "$ROOT/../AdalmPluto/plutotrx/native/rade_speech.dylib" \
                     "$HOME"/lr/ap096b*/plutotrx/native/rade_speech.dylib \
                     "$ROOT/build/rade/rade_speech.dylib"; do
        # No break: the last one found wins, so build/rade, listed last, takes precedence.
        [[ -f $candidate ]] && RADE=$candidate
    done
fi
if [[ -z $LIBIIO ]]; then
    for candidate in "$ROOT/../libiio/Library/Frameworks/iio.framework" \
                     "$HOME/lr/libiio/Library/Frameworks/iio.framework" \
                     "/Library/Frameworks/iio.framework"; do
        [[ -d $candidate ]] && LIBIIO=$candidate && break
    done
fi

echo "== Konfigurieren und bauen"
cd "$ROOT"
# ONNX Runtime for Mic NR, from the NuGet package Microsoft.ML.OnnxRuntime.
ORT="${STYXMTR_ORT_LIB:-$ROOT/../deps/onnxruntime-1.32.0/osx-arm64/libonnxruntime.dylib}"
# whisper.cpp for the transcription (tools/build_whisper.sh); models are downloaded on request.
WHISPER_LIB="${STYXMTR_WHISPER_LIBDIR:-$ROOT/../deps/whisper.cpp-1.9.6/osx-arm64/lib}"
cmake --preset macos -B "$BUILD" -DSTYXMTR_RADE_DEV_DIR= -DSTYXMTR_ORT_DIR= -DSTYXMTR_WHISPER_DIR= -DSTYXMTR_OPUSMT_DIR= \
    -DSTYXMTR_WEBSDR="${STYXMTR_WEBSDR:-OFF}" \
    ${STYXMTR_PRERELEASE:+-DSTYXMTR_PRERELEASE=$STYXMTR_PRERELEASE} >/dev/null
cmake --build "$BUILD" -j8
if [[ $SKIP_TESTS -eq 0 ]]; then
    echo "== Testen"
    TMPHOME="$(mktemp -d)"
    # The release build knows no search path for RADE and ONNX Runtime; the
    # tests find them through these variables.
    PLUTOTRX_CONFIG="$TMPHOME/cfg.json" LOGRUNNER_HOME="$TMPHOME" QT_QPA_PLATFORM=offscreen \
        PLUTOTRX_RADE_LIB="$RADE" STYXMTR_ORT_LIB="$ORT" \
        ctest --test-dir "$BUILD" --output-on-failure
fi
VERSION="$("$BUILD/styxmtr-service" --version | awk '{print $NF}')"
echo "== Version $VERSION"

# One folder per version: StyXmtr is often started directly from dist
# (otherwise building a new version emptied the folder an older one was running from).
# If something is running from the target folder, the build aborts instead of deleting.
STAGE="$DIST/StyXmtr-$VERSION"
BUNDLE="$STAGE/StyXmtr"
APP="$BUNDLE/StyXmtr.app"
if pgrep -f "$APP/Contents/MacOS/" >/dev/null; then
    echo "Aus $APP laeuft gerade ein Programm - erst beenden, dann neu bauen." >&2
    exit 1
fi
rm -rf "$STAGE"
mkdir -p "$BUNDLE"
ditto "$BUILD/StyXmtr.app" "$APP"
for program in styxmtr-service styxmtr-calibrate; do
    install -m 755 "$BUILD/$program" "$APP/Contents/MacOS/$program"
done

echo "== Qt dazulegen (macdeployqt)"
macdeployqt "$APP" -qmldir="$ROOT/src/app/qml" \
    -executable="$APP/Contents/MacOS/styxmtr-service" \
    -executable="$APP/Contents/MacOS/styxmtr-calibrate" 2>&1 | grep -v -E "sql|mimerapi|iodbc|libpq" || true
# macdeployqt always adds database drivers; StyXmtr needs none.
rm -rf "$APP/Contents/PlugIns/sqldrivers"

mkdir -p "$APP/Contents/Frameworks"
# RADE comes with StyXmtr, so it works without LogRunner.
if [[ -n $RADE && -f $RADE ]]; then
    install -m 755 "$RADE" "$APP/Contents/Frameworks/rade_speech.dylib"
else
    echo "rade_speech.dylib fehlt: erst bash native/rade/build.sh" >&2
    exit 1
fi
if [[ -n $LIBIIO && -d $LIBIIO ]]; then
    ditto "$LIBIIO" "$APP/Contents/Frameworks/iio.framework"
    # Only the library and its dependencies: codesign does not accept tools and
    # headers at the top of the framework ("unsealed contents").
    rm -rf "$APP/Contents/Frameworks/iio.framework/Tools" "$APP/Contents/Frameworks/iio.framework/Headers" \
           "$APP/Contents/Frameworks/iio.framework/Versions/Current/Headers"
else
    echo "Hinweis: iio.framework nicht gefunden - der Pluto braucht es dann unter /Library/Frameworks." >&2
fi
# LAME for MP3 (recording): built from LAME 3.100, without
# decoder and thus without mpg123 (~/lr/lame, --disable-decoder, macOS 13.3).
LAME="${STYXMTR_LAME_DYLIB:-$HOME/lr/lame/lib/libmp3lame.0.dylib}"
if [[ -f $LAME ]]; then
    install -m 755 "$LAME" "$APP/Contents/Frameworks/libmp3lame.0.dylib"
    install_name_tool -id @rpath/libmp3lame.0.dylib "$APP/Contents/Frameworks/libmp3lame.0.dylib"
else
    echo "Hinweis: $LAME nicht gefunden - Recording speichert dann nur WAV." >&2
fi
if [[ -f $ORT ]]; then
    install -m 755 "$ORT" "$APP/Contents/Frameworks/libonnxruntime.dylib"
else
    echo "Hinweis: $ORT nicht gefunden - Mic NR geht dann nicht." >&2
fi
if [[ -f $WHISPER_LIB/libwhisper.dylib ]]; then
    cp -a "$WHISPER_LIB"/libwhisper*.dylib "$WHISPER_LIB"/libggml*.dylib "$APP/Contents/Frameworks/"
else
    echo "Hinweis: whisper.cpp nicht in $WHISPER_LIB (tools/build_whisper.sh) - Transcription geht dann nicht." >&2
fi
cp "$ROOT/packaging/LIESMICH.txt" "$ROOT/packaging/THIRD-PARTY-NOTICES.txt" "$BUNDLE/"
cp -R "$ROOT/packaging/licenses" "$BUNDLE/licenses"

echo "== Ad hoc signieren"
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"

# Counter-check: the service in the bundle starts without Qt in PATH.
env -i HOME="$HOME" "$APP/Contents/MacOS/styxmtr-service" --version

ARCHIVE="$DIST/StyXmtr-$VERSION-macos-arm64.zip"
rm -f "$ARCHIVE"
ditto -c -k --keepParent "$BUNDLE" "$ARCHIVE"
echo "Fertig: $ARCHIVE ($(du -h "$ARCHIVE" | cut -f1))"
