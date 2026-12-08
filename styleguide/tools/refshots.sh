# Reference screenshots of the original app via --screenshot (no change to the code).
#
#   bash styleguide/tools/refshots.sh [styxmtr.exe] [output-folder] [work-folder]
#
# Defaults: build/windows/styxmtr.exe, styleguide/screenshots/original and a
# new temp folder. Each shot gets its own STYXMTR_HOME with an INI
# (theme, window size, connection, open areas), so the user's settings
# stay untouched. STYXMTR_NO_OPEN=1 prevents a real Pluto from being
# opened; "synth" is the built-in simulator. The script switches PTT
# via rigctld ("T 1") and keeps the connection open for 9 s.
# Needs: Git Bash (cygpath), Python on PATH, Qt bin (set below).
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
EXE=${1:-$REPO/build/windows/styxmtr.exe}
OUT=${2:-$HERE/../screenshots/original}
NEW=${3:-$(mktemp -d)}
mkdir -p "$OUT" "$NEW"
export PATH=/c/Qt/6.8.3/msvc2022_64/bin:$PATH
ALL='sections\waterfall=true
sections\voiceKeyer=true
sections\rigControls=true
sections\detail=true
sections\tune=true
sections\audioPanel=true
sections\memories=true
sections\sMeter=true
sections\rxPanel=true
sections\txPanel=true
sections\freedvPanel=true
sections\scopePanel=true
sections\recordingPanel=true
sections\beaconPanel=true
sections\mmPanel=true'
# shot NAME THEME W H CONNECTION PTT(0/1) EXTRA_UI_LINES
shot() {
  H="$NEW/ref_home_$1"; rm -rf "$H"; mkdir -p "$H/lr"
  { echo "[ui]"; echo "choice=$2"; echo "language=de"; echo "window\width=$3"; echo "window\height=$4";
    echo "window\x=40"; echo "window\y=20"; echo "window\maximized=false"; printf '%s\n' "$7";
    echo; echo "[connection]"; echo "last=$5"; echo; echo "[local]"; echo "uri=ip:192.0.2.1"; } > "$H/StyXmtr.ini"
  (STYXMTR_HOME=$(cygpath -w "$H") LOGRUNNER_HOME=$(cygpath -w "$H/lr") PLUTOTRX_CONFIG=$(cygpath -w "$H/lr/plutotrx.toml") \
   STYXMTR_NO_OPEN=1 "$EXE" --null-audio --rigctld-port 45${RANDOM:0:2} \
   --screenshot "$(cygpath -w "$OUT/$1.png")" --after 16 > "$NEW/$1.log" 2>&1) &
  pid=$!
  if [ "$6" = 1 ]; then
    sleep 11; port=$(grep -o "127.0.0.1:[0-9]*" "$NEW/$1.log" | head -1 | cut -d: -f2)
    python -c "import socket,sys;s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),3);s.sendall(b'T 1\n');print('ptt',s.recv(64));import time;time.sleep(9)" "$port"
  fi
  wait $pid; echo "$1: $(grep -o 'Bildschirmfoto.*' "$NEW/$1.log")"
}
shot main_dark dunkel 1280 800 synth 0 ""
shot main_light hell 1280 800 synth 0 ""
shot main_dark_tx dunkel 1280 1000 synth 1 ""
shot main_light_tx hell 1280 1000 synth 1 ""
shot all_dark dunkel 1280 1400 synth 0 "$ALL"
shot all_light hell 1280 1400 synth 0 "$ALL"
shot layout2_dark dunkel 1280 1000 synth 0 "layout=2"
shot layout2_light hell 1280 1000 synth 0 "layout=2"
shot offline_dark dunkel 1280 800 local 0 ""
shot offline_light hell 1280 800 local 0 ""
echo Fertig
