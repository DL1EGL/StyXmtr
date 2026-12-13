#!/usr/bin/env bash
# Builds whisper.cpp for the transcription on macOS and Linux (Raspberry Pi 5)
# and installs it into ../deps/whisper.cpp-1.9.6/<platform>, where CMake and
# build_release_mac.sh / build_release_linux.sh look for it.
#
#     tools/build_whisper.sh [source folder]
#
# The source is the tag in third_party/whisper/VERSION.txt (v1.9.6); without an
# argument it is cloned into ../deps/whisper.cpp-1.9.6-src. Built without
# GGML_NATIVE, so that the libraries run on every machine of the platform, not
# only on the one that built them; on the Pi with the dot product of the
# Cortex-A76. Without OpenMP, as on Windows: it brought no speed and would
# need libgomp next to the program. On the Mac with Metal, the shaders built
# into the library: Turbo there runs five to six times faster than on the CPU
# (RTF 0.11 to 0.19 instead of 0.65 to 1.2 on an M2). The libraries find each
# other next to themselves (rpath).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS="$ROOT/../deps"
SRC="${1:-$DEPS/whisper.cpp-1.9.6-src}"
case "$(uname -s)-$(uname -m)" in
    Darwin-arm64)  PLATFORM=osx-arm64;   RPATH='@loader_path'; EXTRA=(-DGGML_METAL=ON -DGGML_METAL_EMBED_LIBRARY=ON) ;;
    Linux-aarch64) PLATFORM=linux-arm64; RPATH='$ORIGIN'; EXTRA=(-DGGML_METAL=OFF -DGGML_CPU_ARM_ARCH=armv8.2-a+dotprod+fp16) ;;
    Linux-x86_64)  PLATFORM=linux-x64;   RPATH='$ORIGIN'; EXTRA=(-DGGML_METAL=OFF -DGGML_AVX=ON -DGGML_AVX2=ON -DGGML_FMA=ON -DGGML_F16C=ON) ;;
    *) echo "Plattform $(uname -s)-$(uname -m) kennt dieses Skript nicht" >&2; exit 1 ;;
esac
if [[ ! -d $SRC ]]; then
    git clone --depth 1 --branch v1.9.6 https://github.com/ggml-org/whisper.cpp "$SRC"
fi
OUT="$DEPS/whisper.cpp-1.9.6/$PLATFORM"
cmake -S "$SRC" -B "$SRC/build-$PLATFORM" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
    -DGGML_NATIVE=OFF -DGGML_BLAS=OFF -DGGML_OPENMP=OFF -DWHISPER_BUILD_TESTS=OFF \
    -DWHISPER_BUILD_EXAMPLES=OFF -DWHISPER_BUILD_SERVER=OFF \
    -DCMAKE_INSTALL_PREFIX="$OUT" -DCMAKE_INSTALL_RPATH="$RPATH" -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
    "${EXTRA[@]}" >/dev/null
cmake --build "$SRC/build-$PLATFORM" -j"$(getconf _NPROCESSORS_ONLN)"
cmake --install "$SRC/build-$PLATFORM" >/dev/null
echo "whisper.cpp in $OUT/lib:"
ls "$OUT/lib" | grep -E 'whisper|ggml'
