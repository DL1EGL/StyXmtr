#!/usr/bin/env bash
# Build StyXmtr for Linux and package it as an archive. Runs on the machine
# the archive is for, in the source tree: on the Raspberry Pi 5 (aarch64) or on
# a PC (x86_64), each with Debian 13 or another system with Qt 6.8 or newer.
#
#     bash tools/build_release_linux.sh [--skip-tests] [--rade <path/rade_speech.so>]
#
# Result: dist/StyXmtr-<version>-linux-arm64.tar.gz or -linux-x64.tar.gz with
# the three programs, rade_speech.so, install.sh, notices and licenses. On the
# target Qt comes from the system packages (install.sh fetches them). The
# archive runs on systems whose glibc is at least as new as the build machine's.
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

while [[ $# -gt 0 ]]; do
    case $1 in
        --skip-tests) SKIP_TESTS=1; shift ;;
        --rade) RADE=$2; shift 2 ;;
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

if [[ -z $RADE ]]; then
    for candidate in "$ROOT/build/rade/rade_speech.so" \
                     "$HOME/Programme/LogRunner/_internal/plutotrx/native/rade_speech.so" \
                     "$ROOT/../AdalmPluto/plutotrx/native/rade_speech.so"; do
        [[ -f $candidate ]] && matches_platform "$candidate" && RADE=$candidate && break
    done
fi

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
if [[ -n $RADE && -f $RADE ]] && ! matches_platform "$RADE"; then
    echo "Hinweis: $RADE ist nicht fuer $PLATFORM gebaut - weggelassen." >&2
    RADE=""
fi
if [[ -f $ORT ]] && ! matches_platform "$ORT"; then
    echo "Hinweis: $ORT ist nicht fuer $PLATFORM gebaut - weggelassen." >&2
    ORT=""
fi
cmake --preset linux -B "$BUILD" -DSTYXMTR_RADE_DEV_DIR= -DSTYXMTR_ORT_DIR= >/dev/null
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
if [[ -n $RADE && -f $RADE ]]; then
    install -m 755 "$RADE" "$BUNDLE/rade_speech.so"
else
    echo "Hinweis: rade_speech.so nicht gefunden - RADE geht dann nur mit installiertem LogRunner." >&2
fi
if [[ -n $ORT && -f $ORT ]]; then
    install -m 755 "$ORT" "$BUNDLE/libonnxruntime.so"
else
    echo "Hinweis: ONNX Runtime fuer $PLATFORM nicht gefunden - Mic NR geht dann nicht." >&2
fi
install -m 755 "$ROOT/packaging/linux/install.sh" "$BUNDLE/install.sh"
cp "$ROOT/packaging/LIESMICH.txt" "$ROOT/packaging/THIRD-PARTY-NOTICES.txt" "$BUNDLE/"
cp -r "$ROOT/packaging/licenses" "$BUNDLE/licenses"

ARCHIVE="$DIST/StyXmtr-$VERSION-$PLATFORM.tar.gz"
tar -C "$DIST" -czf "$ARCHIVE" StyXmtr
echo "Fertig: $ARCHIVE ($(du -h "$ARCHIVE" | cut -f1))"
