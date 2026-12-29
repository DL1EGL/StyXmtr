#!/usr/bin/env bash
# Install StyXmtr on the Raspberry Pi or on a Linux PC, or update it to a
# new version (modelled on LogRunner's install.sh).
#
# Ships in the archive next to the program:
#
#     tar xzf StyXmtr-<Version>-linux-arm64.tar.gz   # Pi (aarch64)
#     tar xzf StyXmtr-<Version>-linux-x64.tar.gz     # PC (x86_64)
#     bash StyXmtr/install.sh                 # application (with window)
#     bash StyXmtr/install.sh --service-only  # service only (Pi at the Pluto in the case)
#
# Steps:
#   1. check: archive fits this machine (aarch64 or x86_64), not root,
#      no overlay file system
#   2. system packages: Qt 6.8 or newer and libiio0 (for the service only
#      Qt Core/Network); an older Qt stops the installation. An archive with
#      its own Qt (-linux-x64-qt, for Linux Mint 22) only needs the system
#      libraries that Qt and Qt WebEngine load
#   3. copy the program to ~/Programme/StyxMTR; the existing version is
#      moved aside, and only that last one is kept
#   4. start menu entry with icon, launcher on the desktop and udev rule
#      for the MX Creative Console (not with --service-only)
#   5. optionally the network service (styxmtr-service --net, port 52100)
#
# It does not touch data: the configuration lives under ~/LogRunner/plutotrx,
# the service's key and log under ~/StyXmtr/PlutoService.
#
# Options:
#   --service-only   service only, without window and without GUI packages
#   --service        set up the service without asking
#   --no-service     stop and remove an installed service
#   --no-apt         do not touch system packages
#   --yes            answer all questions with yes
#   --update         unattended, for the update from inside StyXmtr: asks
#                    nothing, never calls sudo and leaves the service as it
#                    is. Ends with exit code 3, before anything is changed,
#                    if system packages are missing; then the normal run
#                    (with the sudo password) has to do it.
set -euo pipefail

SOURCE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TARGET="$HOME/Programme/StyxMTR"
DATA_DIR="$HOME/LogRunner"
SERVICE_DIR="$HOME/StyXmtr/PlutoService"
UNIT_NAME="styxmtr-dienst.service"
UNIT_FILE="$HOME/.config/systemd/user/$UNIT_NAME"
LOGRUNNER_UNIT="logrunner-pluto.service"
APPS="$HOME/.local/share/applications"

SERVICE_ONLY=0
SERVICE=ask
USE_APT=1
YES=0
UPDATE=0
# Exit code of --update when the sudo password is needed (update_helper.sh).
NEEDS_SUDO=3

say()  { printf '%s\n' "$*"; }
step() { printf '\n== %s\n' "$*"; }
warn() { printf 'Achtung: %s\n' "$*" >&2; }
die()  { printf '\nAbgebrochen: %s\n' "$*" >&2; exit 1; }

ask() {
    local question=$1 default=${2:-n} answer hint
    [[ $YES -eq 1 ]] && return 0
    hint=$([[ $default == y ]] && echo "[J/n]" || echo "[j/N]")
    read -r -p "$question $hint " answer || answer=""
    answer=${answer:-$default}
    [[ $answer =~ ^[JjYy] ]]
}

while [[ $# -gt 0 ]]; do
    case $1 in
        --service-only) SERVICE_ONLY=1; shift ;;
        --service)      SERVICE=yes; shift ;;
        --no-service)   SERVICE=no; shift ;;
        --no-apt)       USE_APT=0; shift ;;
        --yes|-y)       YES=1; shift ;;
        --update)       UPDATE=1; YES=1; shift ;;
        -h|--help)      sed -n '2,38p' "$0"; exit 0 ;;
        *) die "unbekannter Schalter: $1 (--help zeigt alle)" ;;
    esac
done

# ---------------------------------------------------------------------------
step "1/5  Pruefen"
MACHINE=$(uname -m)
case $MACHINE in
    aarch64) ELF_MACHINE=183; PLATFORM=linux-arm64 ;;
    x86_64)  ELF_MACHINE=62;  PLATFORM=linux-x64 ;;
    *) die "nur fuer 64-bit-ARM (Raspberry Pi) und 64-bit-PC (x86_64), hier: $MACHINE" ;;
esac
[[ $EUID -ne 0 ]] || die "bitte als normaler Benutzer starten, nicht mit sudo"
if command -v findmnt >/dev/null 2>&1 && [[ "$(findmnt -n -o FSTYPE /)" == overlay ]]; then
    if command -v raspi-config >/dev/null 2>&1; then
        die "das Dateisystem ist schreibgeschuetzt (Overlay). Erst abschalten: sudo raspi-config nonint disable_overlayfs, dann neu starten."
    fi
    die "das Dateisystem ist schreibgeschuetzt (Overlay). Erst abschalten, dann neu starten."
fi
[[ -x $SOURCE/styxmtr-service ]] || die "styxmtr-service fehlt neben install.sh - Archiv vollstaendig entpackt?"
# The machine field of the ELF file (offset 18): 183 aarch64, 62 x86_64. Checked
# before the program runs, because Qt may still be missing here.
if [[ "$(od -An -tu2 -j18 -N2 "$SOURCE/styxmtr-service" 2>/dev/null | tr -d ' ')" != "$ELF_MACHINE" ]]; then
    die "dieses Archiv ist nicht fuer $MACHINE gebaut. Hier passt StyXmtr-<Version>-$PLATFORM.tar.gz."
fi
case $SOURCE/ in
    "$DATA_DIR"/*) die "das Programm gehoert nicht in den Datenordner $DATA_DIR" ;;
esac
NEW_VERSION="$("$SOURCE/styxmtr-service" --version 2>/dev/null | awk '{print $NF}')" || NEW_VERSION=""
say "StyXmtr ${NEW_VERSION:-?} aus $SOURCE"

SERVICE_WAS_ACTIVE=0
if command -v systemctl >/dev/null 2>&1 && systemctl --user is-active --quiet "$UNIT_NAME" 2>/dev/null; then
    SERVICE_WAS_ACTIVE=1
    say "Die StyXmtr-Bridge laeuft - sie wird fuer das Update angehalten."
    systemctl --user stop "$UNIT_NAME"
fi
if pgrep -x styxmtr >/dev/null 2>&1; then
    die "StyXmtr laeuft gerade. Bitte erst beenden."
fi

# ---------------------------------------------------------------------------
step "2/5  Systempakete"
# Debian 13 appends "t64" to some names; take whichever name apt knows.
pick() {
    local name
    for name in "$@"; do
        if apt-cache show "$name" >/dev/null 2>&1; then
            echo "$name"
            return
        fi
    done
}
# Installs what is missing from the list in "wanted" (empty names are skipped).
install_missing() {
    local pkg missing=()
    for pkg in "${wanted[@]}"; do
        [[ -z $pkg ]] && continue
        dpkg -s "$pkg" >/dev/null 2>&1 || missing+=("$pkg")
    done
    if [[ ${#missing[@]} -eq 0 ]]; then
        say "Alles da."
    elif [[ $UPDATE -eq 1 ]]; then
        say "Fehlt: ${missing[*]}"
        say "Dafuer wird das sudo-Passwort gebraucht - bitte install.sh ohne --update starten."
        exit "$NEEDS_SUDO"
    else
        say "Fehlt: ${missing[*]}"
        say "Dafuer wird das sudo-Passwort gebraucht."
        sudo apt-get update -qq
        sudo apt-get install -y "${missing[@]}"
    fi
}
if [[ $USE_APT -eq 0 ]]; then
    say "Uebersprungen (--no-apt)."
elif ! command -v apt-get >/dev/null 2>&1; then
    warn "kein apt - die Pakete bitte von Hand installieren (Qt 6, libiio0)."
elif [[ -f $SOURCE/lib/libQt6Core.so.6 ]]; then
    # Own Qt in lib/: no Qt from apt, so no check of its version either.
    wanted=(libiio0 "$(pick libglib2.0-0t64 libglib2.0-0)" libdbus-1-3)
    if [[ $SERVICE_ONLY -eq 0 ]]; then
        wanted+=("$(pick libudev1)" "$(pick libasound2t64 libasound2)" libmp3lame0 libpulse0
                 libfontconfig1 libfreetype6 libegl1 libgl1 libopengl0 libxkbcommon0 libxkbcommon-x11-0
                 libxcb1 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0
                 libxcb-render-util0 libxcb-shape0 libxcb-xinerama0 libxcb-xkb1 libxcb-xfixes0 libxcb-sync1
                 libxcb-shm0 libxcb-glx0 libx11-xcb1 libwayland-client0 libwayland-cursor0 libwayland-egl1
                 # Qt WebEngine (multimedia beacon)
                 libnss3 libxshmfence1 libxkbfile1 libxcomposite1 libxdamage1 libxrandr2 libxtst6
                 libgbm1 libdrm2)
    fi
    install_missing
else
    wanted=("$(pick libqt6core6t64 libqt6core6)" libqt6network6 libiio0)
    if [[ $SERVICE_ONLY -eq 0 ]]; then
        # MX Creative Console: hidapi reads via libudev.
        wanted+=("$(pick libudev1)")
        wanted+=(libqt6gui6 libqt6qml6 libqt6quick6 libqt6quickcontrols2-6 libqt6quicktemplates2-6
                 libqt6qmlmodels6 libqt6qmlworkerscript6 libqt6opengl6 libqt6dbus6
                 qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts
                 qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript
                 qml6-module-qtcore qt6-qpa-plugins qt6-wayland "$(pick libasound2t64 libasound2)"
                 # Multimedia beacon: qo100info.html and bulletins in the web view
                 libqt6websockets6 libqt6webenginecore6 libqt6webenginequick6
                 qml6-module-qtwebengine qml6-module-qtwebchannel
                 # Recording: file dialog and MP3
                 qml6-module-qtquick-dialogs libmp3lame0)
        meta="$(pick libqt6qmlmeta6)"
        [[ -n $meta ]] && wanted+=("$meta")
    fi
    # The programs are built against Qt 6.8; an older Qt (Ubuntu 24.04 has 6.4)
    # would only fail when starting.
    core="$(pick libqt6core6t64 libqt6core6)"
    qt=""
    [[ -n $core ]] && qt="$(LC_ALL=C apt-cache policy "$core" 2>/dev/null | awk '/Candidate:/ {print $2}')"
    if [[ -n $qt && $qt != "(none)" ]] && ! dpkg --compare-versions "$qt" ge 6.8; then
        hint=""
        [[ $PLATFORM == linux-x64 ]] && hint=" Fuer aeltere Systeme wie Linux Mint 22 gibt es StyXmtr-<Version>-linux-x64-qt.tar.gz mit eigenem Qt."
        die "dieses System bietet Qt $qt, StyXmtr braucht Qt 6.8 oder neuer (zum Beispiel Debian 13 oder Ubuntu 25.04).$hint"
    fi
    install_missing
fi

# ---------------------------------------------------------------------------
step "3/5  Programm nach $TARGET"
if [[ -d $TARGET ]]; then
    # One version to go back to is enough; with its own Qt each one weighs
    # about 340 MB, and an update from inside StyXmtr would pile them up.
    for old in "$TARGET".alt-*; do
        [[ -d $old ]] || continue
        rm -rf -- "$old"
        say "Aeltere Fassung geloescht: $old"
    done
    ASIDE="$TARGET.alt-$(date +%Y%m%d-%H%M%S)"
    mv "$TARGET" "$ASIDE"
    say "Vorige Fassung beiseitegelegt: $ASIDE"
fi
mkdir -p "$TARGET"
cp -a "$SOURCE/." "$TARGET/"
say "Kopiert."

# ---------------------------------------------------------------------------
step "4/5  Startmenue"
if [[ $SERVICE_ONLY -eq 1 ]]; then
    say "Uebersprungen (--service-only)."
else
    mkdir -p "$APPS"
    cat > "$APPS/styxmtr.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=StyXmtr
Comment=ADALM-Pluto ueber QO-100 und auf 2 m bis 13 cm
Exec="$TARGET/styxmtr"
Path=$TARGET
Icon=$TARGET/styxmtr.png
StartupWMClass=styxmtr
Terminal=false
Categories=HamRadio;Network;
EOF
    # The second window for an RTL-SDR stick, next to the one with the Pluto.
    cat > "$APPS/styxmtr-rtl.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=StyXmtr RTL
Comment=Zweites Fenster fuer einen RTL-SDR-Stick (nur Empfang, braucht librtlsdr)
Exec="$TARGET/styxmtr" --rtl
Path=$TARGET
Icon=$TARGET/styxmtr.png
Terminal=false
Categories=HamRadio;Network;
EOF
    # The problem report without GUI, for when StyXmtr does not start.
    cat > "$APPS/styxmtr-diagnose.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=StyXmtr Fehlerbericht
Comment=Bericht fuer die Fehlersuche als Datei anlegen und oeffnen
Exec="$TARGET/styxmtr" --diagnose
Path=$TARGET
Icon=$TARGET/styxmtr.png
Terminal=false
Categories=HamRadio;Network;
EOF
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$APPS" >/dev/null 2>&1 || true
    fi
    say "Eintrag angelegt: Startmenue > Hamradio > StyXmtr"

    # Launcher on the desktop (the folder of the desktop's language, such as
    # ~/Schreibtisch). Cinnamon/Nemo and GNOME only start it once it is
    # executable and marked trusted; without a session bus the user confirms
    # it once with a double click.
    DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || true)"
    [[ -n $DESKTOP_DIR && $DESKTOP_DIR != "$HOME" ]] || DESKTOP_DIR="$HOME/Desktop"
    if [[ -d $DESKTOP_DIR ]]; then
        install -m 755 "$APPS/styxmtr.desktop" "$DESKTOP_DIR/styxmtr.desktop"
        if command -v gio >/dev/null 2>&1; then
            gio set "$DESKTOP_DIR/styxmtr.desktop" metadata::trusted true >/dev/null 2>&1 || true
        fi
        say "Verknuepfung auf dem Schreibtisch: $DESKTOP_DIR/styxmtr.desktop"
    else
        say "Kein Schreibtisch-Ordner gefunden, keine Verknuepfung angelegt."
    fi

    # MX Creative Console without Logi Options+: keypad (USB) and dialpad
    # (Bluetooth) belong to root by default, as does the USB relay with an
    # ATtiny45 (PTT, since 21 Dec 2026). The rule gives them to the
    # logged-in user and the plugdev group. The file keeps its name.
    RULE=/etc/udev/rules.d/70-styxmtr-mx-console.rules
    RULE_TEXT='# StyXmtr: Logitech MX Creative Console ohne Logi Options+ (Keypad, Dialpad)
KERNEL=="hidraw*", SUBSYSTEMS=="hid", KERNELS=="*:046D:C354.*", MODE="0660", GROUP="plugdev", TAG+="uaccess"
KERNEL=="hidraw*", SUBSYSTEMS=="hid", KERNELS=="*:046D:BC00.*", MODE="0660", GROUP="plugdev", TAG+="uaccess"
# StyXmtr: USB-Relais mit ATtiny45 (USBRelay1 bis USBRelay8) fuer die PTT
KERNEL=="hidraw*", SUBSYSTEMS=="hid", KERNELS=="*:16C0:05DF.*", MODE="0660", GROUP="plugdev", TAG+="uaccess"'
    if [[ -f $RULE ]] && [[ "$(cat "$RULE")" == "$RULE_TEXT" ]]; then
        say "MX Creative Console: Regel schon da."
    elif [[ ! -d /etc/udev/rules.d ]]; then
        warn "kein udev - die MX Creative Console braucht Leserechte auf /dev/hidraw*."
    elif [[ $UPDATE -eq 1 ]]; then
        # Not a reason to stop the update: only the console needs it.
        say "MX Creative Console: udev-Regel fehlt. Anlegen mit: bash $TARGET/install.sh"
    else
        say "MX Creative Console: udev-Regel anlegen - dafuer wird das sudo-Passwort gebraucht."
        if printf '%s\n' "$RULE_TEXT" | sudo tee "$RULE" >/dev/null; then
            sudo udevadm control --reload-rules || true
            sudo udevadm trigger --subsystem-match=hidraw || true
            say "Regel angelegt: $RULE"
        else
            warn "Regel nicht angelegt - StyXmtr findet die Konsole dann ohne Rechte."
        fi
    fi
fi

# ---------------------------------------------------------------------------
step "5/5  StyXmtr-Bridge"
# A user service; "linger" starts it at power-on already, without a
# login, because the case has no screen. Port 52100 is the same as LogRunner's
# service: both cannot run at once, and this script does not set up a second
# one next to it.
if ! command -v systemctl >/dev/null 2>&1; then
    say "Uebersprungen: kein systemd auf diesem System."
elif [[ $SERVICE == no ]]; then
    if [[ -f $UNIT_FILE ]]; then
        systemctl --user disable --now "$UNIT_NAME" 2>/dev/null || true
        rm -f -- "$UNIT_FILE"
        systemctl --user daemon-reload || true
        say "StyXmtr-Bridge abgeschaltet und entfernt."
    else
        say "Keine StyXmtr-Bridge eingerichtet - nichts zu tun."
    fi
elif [[ $UPDATE -eq 1 ]]; then
    # The unit only names $TARGET, which stays the same: nothing to rewrite.
    if [[ $SERVICE_WAS_ACTIVE -eq 1 ]]; then
        systemctl --user start "$UNIT_NAME" || true
        say "StyXmtr-Bridge laeuft wieder ($UNIT_NAME)."
    else
        say "StyXmtr-Bridge unveraendert."
    fi
else
    WANT=0
    if [[ -f $UNIT_FILE || $SERVICE == yes || $SERVICE_ONLY -eq 1 ]]; then
        WANT=1
    elif ask "Steht dieser Rechner am Pluto, und sollen StyXmtr oder LogRunner an einem anderen PC ihn uebers Netz nutzen?" n; then
        WANT=1
    fi
    if [[ $WANT -eq 1 ]] && systemctl --user is-enabled --quiet "$LOGRUNNER_UNIT" 2>/dev/null; then
        warn "LogRunners Dienst ($LOGRUNNER_UNIT) ist eingerichtet und belegt Port 52100."
        if ask "LogRunners Dienst abschalten und die StyXmtr-Bridge einrichten? (rueckgaengig: systemctl --user enable --now $LOGRUNNER_UNIT)" n; then
            systemctl --user disable --now "$LOGRUNNER_UNIT" || true
        else
            WANT=0
            say "Nicht eingerichtet - LogRunners Dienst bleibt. Er spricht dieselbe Leitung; StyXmtr am PC verbindet sich auch mit ihm."
        fi
    fi
    if [[ $WANT -eq 1 ]]; then
        mkdir -p "$(dirname "$UNIT_FILE")"
        cat > "$UNIT_FILE" <<EOF
[Unit]
Description=StyXmtr-Bridge (Pluto im Netz)
After=network-online.target
Wants=network-online.target

[Service]
ExecStart="$TARGET/styxmtr-service" --net
WorkingDirectory=$TARGET
Restart=on-failure
RestartSec=5
# Beim Anhalten SIGTERM: Der Dienst laesst die PTT los und gibt den Pluto zurueck.
KillSignal=SIGTERM
TimeoutStopSec=40

[Install]
WantedBy=default.target
EOF
        systemctl --user daemon-reload
        systemctl --user enable "$UNIT_NAME" >/dev/null
        if ! loginctl show-user "$USER" -p Linger 2>/dev/null | grep -q "=yes"; then
            say "Damit der Dienst schon beim Einschalten startet, ohne Anmeldung - dafuer wird das sudo-Passwort gebraucht."
            sudo loginctl enable-linger "$USER" || warn "linger nicht gesetzt - der Dienst startet dann erst nach einer Anmeldung."
        fi
        systemctl --user restart "$UNIT_NAME"
        say "StyXmtr-Bridge laeuft ($UNIT_NAME)."
        say "Adresse dieses Rechners: $(hostname -I 2>/dev/null | cut -d' ' -f1)  (Port 52100)"
        KEY="$SERVICE_DIR/schluessel.txt"
        for _ in 1 2 3 4 5 6 7 8 9 10; do
            [[ -s $KEY ]] && break
            sleep 1
        done
        if [[ -s $KEY ]]; then
            say "Schluessel:        $(cat "$KEY")"
        else
            warn "noch kein Schluessel angelegt. Nachsehen mit: journalctl --user -u $UNIT_NAME"
        fi
        say "Anhalten: systemctl --user stop $UNIT_NAME   Protokoll: $SERVICE_DIR/dienst.log"
    elif [[ $SERVICE_WAS_ACTIVE -eq 1 ]]; then
        systemctl --user start "$UNIT_NAME" || true
    else
        say "Nicht eingerichtet. Spaeter mit: bash $TARGET/install.sh --service"
    fi
fi

printf '\nFertig: StyXmtr %s liegt in %s.\n' "${NEW_VERSION:-}" "$TARGET"
if [[ $SERVICE_ONLY -eq 0 ]]; then
    say "Starten ueber das Startmenue (Hamradio) oder mit:"
    say "    $TARGET/styxmtr"
fi
