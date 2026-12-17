#!/usr/bin/env bash
# Finishes the update that "Install" under Settings > About starts on Linux.
# StyXmtr has unpacked the downloaded archive into <work dir>/StyXmtr, starts
# this script and exits. The script then
#
#   1. waits until StyXmtr has really exited (it releases the PTT and the
#      Pluto first, and the single-instance lock would block the new start),
#   2. installs with install.sh --update, which asks nothing and never
#      calls sudo,
#   3. starts the new version.
#
# If install.sh needs the sudo password (exit code 3) or stops for another
# reason, a terminal opens with the normal install.sh: there the user sees
# every step and types the password. Built into the program as resource
# :/linux/update_helper.sh, so it is the running version that decides how
# the new one is installed.
#
#     bash update_helper.sh <pid of StyXmtr> <work dir>
set -u

PID=${1:?pid}
WORK=${2:?work dir}
SOURCE="$WORK/StyXmtr"
TARGET="$HOME/Programme/StyxMTR"
LOG="${XDG_CACHE_HOME:-$HOME/.cache}/styxmtr-update.log"
NEEDS_SUDO=3

mkdir -p "$(dirname "$LOG")"
exec >"$LOG" 2>&1
echo "StyXmtr-Update $(date '+%Y-%m-%d %H:%M:%S') aus $SOURCE"

# Like the start menu entry: in the program folder, detached from this script.
start_styxmtr() {
    [[ -x $TARGET/styxmtr ]] || return 1
    (cd "$TARGET" && setsid "$TARGET/styxmtr" </dev/null >/dev/null 2>&1 &)
}

for _ in $(seq 1 120); do
    kill -0 "$PID" 2>/dev/null || break
    sleep 0.5
done
if kill -0 "$PID" 2>/dev/null; then
    echo "StyXmtr (PID $PID) laeuft nach 60 s noch."
fi

bash "$SOURCE/install.sh" --update
rc=$?
echo "install.sh --update: Exitcode $rc"
if [[ $rc -eq 0 ]]; then
    start_styxmtr
    rm -rf -- "$WORK"
    exit 0
fi

# The script the terminal runs: the normal install.sh, then the program.
RUN="$WORK/im_terminal.sh"
{
    echo '#!/usr/bin/env bash'
    printf 'SOURCE=%q\nTARGET=%q\nWORK=%q\n' "$SOURCE" "$TARGET" "$WORK"
    if [[ $rc -eq $NEEDS_SUDO ]]; then
        echo 'echo "Fuer das StyXmtr-Update fehlen Systempakete. Dafuer fragt install.sh nach dem sudo-Passwort."'
    else
        echo 'echo "Das StyXmtr-Update kam nicht durch. Hier laeuft es noch einmal mit allen Meldungen."'
    fi
    cat <<'EOF'
echo
if bash "$SOURCE/install.sh"; then
    rm -rf -- "$WORK"
    echo
    read -r -p "Enter startet StyXmtr. " _
    cd "$TARGET" && setsid "$TARGET/styxmtr" </dev/null >/dev/null 2>&1 &
    sleep 1
else
    echo
    echo "Das Archiv liegt noch in $SOURCE."
    echo "Noch einmal versuchen mit: bash $SOURCE/install.sh"
    read -r -p "Enter schliesst dieses Fenster. " _
fi
EOF
} >"$RUN"
chmod 755 "$RUN"

# x-terminal-emulator is Debian's choice of the user's terminal (Mint, Pi OS).
for term in x-terminal-emulator gnome-terminal mate-terminal xfce4-terminal konsole lxterminal xterm; do
    command -v "$term" >/dev/null 2>&1 || continue
    echo "Terminal: $term"
    case $term in
        gnome-terminal) setsid "$term" -- "$RUN" </dev/null >/dev/null 2>&1 & ;;
        *)              setsid "$term" -e "$RUN" </dev/null >/dev/null 2>&1 & ;;
    esac
    exit 0
done

# No terminal: start the version that is there and say where to go on.
echo "Kein Terminal gefunden."
start_styxmtr
if command -v notify-send >/dev/null 2>&1; then
    notify-send "StyXmtr-Update" "Bitte im Terminal ausfuehren: bash $SOURCE/install.sh"
fi
exit 1
