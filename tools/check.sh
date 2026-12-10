#!/usr/bin/env bash
# Build and test StyXmtr on Linux or macOS, without GitHub.
# Runs in the source tree:
#
#     bash tools/check.sh            Release: build, all tests
#     bash tools/check.sh --debug    in addition Debug (without tst_app, tst_rig)
#
# Builds into build/check-release and build/check-debug, next to the release
# builds of build_release_*.sh, which it does not touch. The tests use a
# settings folder of their own and open no windows. The last line says
# "CHECK OK" or "CHECK FAILED"; the exit code is 0 or 1.
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

case "$(uname -s)" in
    Darwin)
        PRESET=macos
        QT="${STYXMTR_QT:-$HOME/Qt/6.8.3/macos}"
        export PATH="/opt/homebrew/bin:$QT/bin:$PATH"
        JOBS="$(sysctl -n hw.ncpu)"
        ;;
    Linux)
        PRESET=linux
        JOBS="$(nproc)"
        ;;
    *)
        echo "Nur Linux und macOS; unter Windows tools\\check_windows.cmd." >&2
        exit 1
        ;;
esac

TMPHOME="$(mktemp -d)"
trap 'rm -rf "$TMPHOME"' EXIT
export STYXMTR_HOME="$TMPHOME/home"
export STYXMTR_NO_OPEN=1
export QT_QPA_PLATFORM=offscreen
export PLUTOTRX_CONFIG="$TMPHOME/cfg.json"
export LOGRUNNER_HOME="$TMPHOME"
# As root (WSL by default, containers) Qt WebEngine refuses to start with its
# sandbox, and tst_app crashes at the first web view.
if [[ $EUID -eq 0 ]]; then
    export QTWEBENGINE_DISABLE_SANDBOX=1
fi

failed=0

# $1 Release|Debug, $2 extra ctest arguments
run() {
    local config="$1"
    local dir="build/check-$(echo "$config" | tr '[:upper:]' '[:lower:]')"
    echo "== $config: konfigurieren"
    if ! cmake --preset "$PRESET" -B "$dir" -DCMAKE_BUILD_TYPE="$config" >"$dir.configure.log" 2>&1; then
        tail -30 "$dir.configure.log"
        echo "== $config: KONFIGURIEREN FEHLGESCHLAGEN"
        failed=1
        return
    fi
    echo "== $config: bauen"
    if ! cmake --build "$dir" -j "$JOBS" >"$dir.build.log" 2>&1; then
        grep -E "error|Error" "$dir.build.log" | head -30
        echo "== $config: BAUEN FEHLGESCHLAGEN ($dir.build.log)"
        failed=1
        return
    fi
    echo "== $config: testen"
    # shellcheck disable=SC2086
    if ! ctest --test-dir "$dir" --output-on-failure $2; then
        echo "== $config: TESTS FEHLGESCHLAGEN"
        failed=1
        return
    fi
    echo "== $config: gruen"
}

mkdir -p build
run Release ""
if [ "${1:-}" = "--debug" ]; then
    # Without optimization the DSP chain does not keep up in real time.
    run Debug '--exclude-regex ^tst_(app|rig)$'
fi

if [ "$failed" -eq 0 ]; then
    echo "CHECK OK ($(uname -s) $(uname -m))"
    exit 0
fi
echo "CHECK FAILED ($(uname -s) $(uname -m))"
exit 1
