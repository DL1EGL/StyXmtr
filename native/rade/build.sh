#!/usr/bin/env bash
# Build rade_speech (RADE V1/V2 for StyXmtr) and put it into build/rade/.
#
#   bash native/rade/build.sh
#
# A build folder configured after that finds it there by itself; for an existing
# one pass -DSTYXMTR_RADE_DEV_DIR=<repository>/build/rade,
# or put the library next to the program.
#
# Windows: in the MSYS2 shell "MINGW64" (gcc, cmake, ninja or make,
# autoconf, automake, libtool). macOS: the Xcode tools plus
# `brew install cmake autoconf automake libtool`. Raspberry Pi OS / Debian:
# `sudo apt install build-essential cmake autoconf automake libtool`.
#
# The build runs in a folder without spaces (RADE_BUILD_DIR, default
# ~/.cache/styxmtr-rade): autotools and libtool cannot handle spaces in the
# path, and a checkout may well live in one.
set -euo pipefail

RADE_C_URL=https://github.com/freedv/rade_c.git
# Pinned: the release rade_speech.c was written and measured against (v2.0.0).
RADE_C_COMMIT=9d7a950dd6139d3a054a57a98aa19fae52471f6c

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
work="${RADE_BUILD_DIR:-$HOME/.cache/styxmtr-rade}"
mkdir -p "$work"

if [ ! -d "$work/rade_c/.git" ]; then
    git clone "$RADE_C_URL" "$work/rade_c"
fi
git -C "$work/rade_c" fetch --quiet origin
git -C "$work/rade_c" checkout --quiet "$RADE_C_COMMIT"

# The sources of this folder go outside as well: CMake itself copes with
# spaces, but the Opus ExternalProject lives in the build folder.
mkdir -p "$work/src"
cp "$here/CMakeLists.txt" "$here/rade_speech.c" "$work/src/"

# Under MSYS2 "MSYS Makefiles": then the steps of the Opus build also run in
# the MSYS shell. With Ninja, CMake calls cmd.exe, and the `sh` on the Windows
# path is often the one from Git for Windows, whose aclocal looks for its
# macros under a different root folder and fails.
# Elsewhere Unix Makefiles, never Ninja: rade_c builds Opus with
# BUILD_COMMAND $(MAKE), which Ninja rejects ("bad $-escape").
generator=(-G "Unix Makefiles")
if [ "${MSYSTEM:-}" != "" ]; then
    generator=(-G "MSYS Makefiles")
    # ACLOCAL_PATH comes back mangled through the Windows CMake
    # ("/msys64/usr/share/aclocal"); without it aclocal finds its macros itself.
    unset ACLOCAL_PATH
fi
# A build folder made with another generator cannot be reused.
if [ -f "$work/out/CMakeCache.txt" ] &&
   ! grep -q "^CMAKE_GENERATOR:INTERNAL=${generator[1]}\$" "$work/out/CMakeCache.txt"; then
    rm -rf "$work/out"
fi

cmake -S "$work/src" -B "$work/out" "${generator[@]}" \
    -DCMAKE_BUILD_TYPE=Release -DRADE_C_DIR="$work/rade_c"
cmake --build "$work/out" --target rade_speech

case "$(uname -s)" in
    MINGW*|MSYS*) lib=rade_speech.dll ;;
    Darwin) lib=rade_speech.dylib ;;
    *) lib=rade_speech.so ;;
esac
mkdir -p "$repo/build/rade"
cp "$work/out/$lib" "$repo/build/rade/$lib"
echo "done: build/rade/$lib"
