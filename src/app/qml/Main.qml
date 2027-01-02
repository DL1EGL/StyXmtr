// The main window like LogRunner's TRX window with a Pluto: collapsible sections
// Waterfall (with frequency row; controls in the sidebar), Voice-Keyer and Gerät bedienen
// (operate device: tabs and instruments), the status bar at the bottom.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

ApplicationWindow {
    id: window
    required property Radio radio

    // The memory column on the left with its line takes 8 + 280 + 8 + 1 px; while it is
    // shown the window is that much wider (requested by the author, 16 Dec 2026), so
    // the page keeps its width. Never wider than the free part of the screen.
    readonly property int memoryColumnWidth: 297
    readonly property int pageMinimumWidth: 1140
    width: Math.min(1280 + memoryColumnWidth, Screen.desktopAvailableWidth)
    height: 800
    // Narrower, the detail waterfalls slide under the control column.
    minimumWidth: Math.min(pageMinimumWidth + (leftColumn.visible ? memoryColumnWidth : 0),
                           Math.max(pageMinimumWidth, Screen.desktopAvailableWidth))
    minimumHeight: 560
    visible: true
    // Unfolding the memory column widens a window that is too narrow for it; past the
    // right edge of the screen it moves to the left.
    onMinimumWidthChanged: {
        if (!geometryReady || visibility !== Window.Windowed || width >= minimumWidth)
            return
        width = minimumWidth
        const right = Screen.virtualX + Screen.desktopAvailableWidth
        if (x + width > right)
            x = Math.max(Screen.virtualX, right - width)
    }

    // Size and position for the next start (all settings are remembered). If the
    // remembered position is no longer on a screen (different monitor), the
    // window stays where the system puts it.
    Settings {
        id: windowStore
        category: "ui/window"
        property int width: 0
        property int height: 0
        property int x: -100000
        property int y: -100000
        property bool maximized: false
    }
    function restoreGeometry() {
        // Never larger than the free part of the screen: a full screen size
        // remembered as window size (before 11 Dec 2026) put the title bar
        // out of reach and the status bar under the task bar.
        if (windowStore.width >= minimumWidth && windowStore.height >= minimumHeight) {
            width = Math.max(minimumWidth, Math.min(windowStore.width, Screen.desktopAvailableWidth))
            height = Math.max(minimumHeight, Math.min(windowStore.height, Screen.desktopAvailableHeight - 40))
        }
        // y is the top of the content: with less than 20 px above it the title
        // bar would lie off the screen.
        const free = Qt.rect(Screen.virtualX, Screen.virtualY, Screen.desktopAvailableWidth, Screen.desktopAvailableHeight)
        if (windowStore.x >= free.x - 50 && windowStore.y >= free.y + 20 && windowStore.x < free.x + free.width - 100
                && windowStore.y < free.y + free.height - 100) {
            x = windowStore.x
            y = windowStore.y
        }
        if (Theme.fullScreen)
            visibility = Window.FullScreen
        else if (windowStore.maximized)
            visibility = Window.Maximized
        geometryReady = true
    }
    // Full screen on and off (Settings > Darstellung > Hauptfenster, each layout its
    // own). Changing the layout can switch it as well. Leaving full screen always
    // leads to the normal window in its remembered size, also when it was
    // maximized before: maximized and full screen look almost alike on a wide
    // screen, and the way back through Qt's normal window flickered.
    Connections {
        target: Theme
        function onFullScreenChanged() {
            // While the window changes, its sizes are the screen's, not the
            // window's: remember nothing until it has settled.
            fullScreenSettle.restart()
            if (Theme.fullScreen) {
                if (window.visibility === Window.Windowed)
                    window.beforeFullScreen = Qt.rect(window.x, window.y, window.width, window.height)
                else if (windowStore.width >= window.minimumWidth && windowStore.height >= window.minimumHeight)
                    window.beforeFullScreen = Qt.rect(windowStore.x, windowStore.y, windowStore.width, windowStore.height)
            }
            window.visibility = Theme.fullScreen ? Window.FullScreen : Window.Windowed
            if (!Theme.fullScreen)
                windowStore.maximized = false
            // Back to exactly the normal window, not to the screen's size. A
            // position never stored stays where the system puts it.
            const r = window.beforeFullScreen
            if (!Theme.fullScreen && r.width > 0) {
                if (r.x > -100000 && r.y > -100000) {
                    window.x = r.x
                    window.y = r.y
                }
                window.width = r.width
                window.height = r.height
            }
            // Settings is modal: if the full screen window covered it, nothing
            // could be clicked any more and only the task manager helped.
            Qt.callLater(window.raiseSettings)
        }
    }
    property bool geometryReady: false
    property rect beforeFullScreen: Qt.rect(0, 0, 0, 0)
    // Once settled, remember the state it ended in: a window maximized during
    // the settle time would otherwise not be remembered as maximized.
    Timer {
        id: fullScreenSettle
        interval: 600
        onTriggered: window.rememberGeometry()
    }
    function rememberGeometry() {
        if (!geometryReady || visibility === Window.FullScreen || Theme.fullScreen
                || fullScreenSettle.running)
            return
        windowStore.maximized = visibility === Window.Maximized
        if (visibility === Window.Windowed) {
            windowStore.width = width
            windowStore.height = height
            windowStore.x = x
            windowStore.y = y
        }
    }
    onWidthChanged: rememberGeometry()
    onHeightChanged: rememberGeometry()
    onXChanged: rememberGeometry()
    onYChanged: rememberGeometry()
    onVisibilityChanged: rememberGeometry()
    // With version number: this shows at a glance which beta is running.
    // Only name and version; device and address are in the footer and under
    // Settings > About.
    title: "StyXmtr" + (Qt.application.version ? " " + Qt.application.version : "")

    readonly property color accent: Theme.accent
    readonly property color dim: Theme.dim

    palette.window: Theme.window
    palette.windowText: Theme.text
    palette.base: Theme.field
    palette.alternateBase: Theme.pane
    palette.text: Theme.text
    palette.button: Theme.button
    palette.buttonText: Theme.text
    palette.highlight: Theme.highlight
    palette.highlightedText: Theme.highlightText
    palette.mid: Theme.border
    palette.dark: Theme.shadow
    palette.light: Theme.light
    palette.placeholderText: Theme.placeholder

    // Is there an S9 reference for unit and S-meter? The beacon on QO-100, on a
    // direct band up to 30 MHz and from 144 MHz the IARU definition.
    readonly property bool levelReference: !!radio.beacon.locked
                                           || (!!(radio.band || {}).direct && (radio.frequencyHz >= 144e6 || radio.frequencyHz <= 30e6))
    function rxValue(key, fallback) {
        const value = radio.rx[key]
        return value === undefined ? fallback : value
    }
    function scopeValue(key, fallback) {
        const value = radio.scope[key]
        return value === undefined ? fallback : value
    }
    function khz(hz) {
        return Theme.num((hz / 1000), 3)
    }
    // The radio in use is a receiver (Settings > Radio, Art): whatever only serves
    // transmitting is hidden, not locked. The operator's choice of groups, panels and
    // tiles stays stored and returns with the next transceiver (DESIGN.md 4.11).
    readonly property bool receiveOnly: radio.receiveOnly
    readonly property var transmitTiles: ["rxmute", "micmute", "micnr", "eq", "ptt", "vox", "peep", "cwid", "split", "xit"]
    readonly property var transmitPanels: ["audioPanel", "txPanel", "voiceKeyer"]
    // A Web-SDR delivers finished audio instead of I/Q: RADE, the memory receivers, IQ
    // Record and everything about the beacon are hidden in the same way (requested by the
    // author, 1 Jan 2027). Of the area Tune a receiver only keeps QTOC-Decode, which
    // needs I/Q too.
    readonly property var iqTiles: ["iqrecord", "qtoc", "notch", "agc", "autovfo", "autorit"]
    // Auto-VFO, Auto-RIT, AGC, Auto notch and the temperatures have nothing to act on
    // there either (requested by the author, 1 Jan 2027).
    readonly property var iqPanels: ["tune"]
    function panelHidden(key) {
        return receiveOnly && transmitPanels.includes(key) || web && iqPanels.includes(key)
    }
    // What the large frequency display shows: "VFO A" or "VFO B" before the digits,
    // in split "RX" after them. The VFO shown is the active one, which receives; the
    // other transmits (PlutoRig::txFrequencyHz). While on air in split the display
    // shows the transmitting VFO with "TX" and is not tuned. Requested by the author,
    // 18 Dec 2026.
    function frequencyView(vfoState, onAir, frequencyHz) {
        const active = vfoState.vfo || ""
        const split = active !== "" && !!vfoState.split && !receiveOnly
        const other = active === "a" ? "b" : "a"
        const tx = split && onAir
        const shown = tx ? other : active
        return {
            hz: tx ? (vfoState["freq_" + other + "_hz"] || 0) : frequencyHz,
            vfoLabel: shown ? "VFO " + shown.toUpperCase() : "",
            roleLabel: split ? (tx ? "TX" : "RX") : "",
            tunable: !tx
        }
    }
    // S-meter at the beacon: beacon = S9, above that S9+dB. Without a locked beacon a dash.
    function sMeterText(m) {
        if (m.s === undefined) {
            return "S –"
        }
        return m.plus_db > 0 ? "S9+" + m.plus_db : "S" + Math.round(m.s)
    }
    // State of the beacon correction in one line.
    // The warning when the sample rate does not arrive completely (tx: the
    // transmit stream). At the smallest rate a smaller one does not exist: then the
    // computer or the link does not keep up, and the load says which.
    readonly property bool web: !!radio.activeRadio.web // a receiver on the Internet
    readonly property bool usbReceiver: !!radio.activeRadio.usb_receiver // RTL-SDR or Airspy instead of a Pluto
    readonly property string deviceName: radio.activeRadio.device_name || "Pluto"
    function linkText(link, tx) {
        const msps = hz => Theme.num(hz / 1e6, 3)
        const measured = msps(tx ? link.tx_measured_hz : link.measured_hz)
        const wanted = msps(tx ? link.tx_wanted_hz : link.wanted_hz)
        const head = tx ? qsTr("Senden: Pluto bekommt nur %1 von %2 MS/s").arg(measured).arg(wanted)
                        : qsTr("%1 liefert nur %2 von %3 MS/s").arg(deviceName).arg(measured).arg(wanted)
        if (!(tx ? link.tx_lowest_rate : link.lowest_rate))
            return qsTr("%1: kleinere Abtastrate wählen").arg(head)
        if (link.cpu_own === undefined)
            return qsTr("%1: Rechner oder Verbindung kommt nicht nach").arg(head)
        return qsTr("%1: Rechner oder Verbindung kommt nicht nach (StyXmtr %2 % des Rechners)")
                   .arg(head).arg(Theme.num(link.cpu_own * 100, 0))
    }
    function linkHint(link, tx) {
        if (!(tx ? link.tx_lowest_rate : link.lowest_rate))
            return tx ? qsTr("Abtastrate zu hoch für den Sendestrom zum Pluto: Signal reißt und wird breit. Unter Einstellungen > Radio senken oder Pluto schneller anbinden")
                      : usbReceiver ? qsTr("%1 schafft diese Abtastrate nicht: Der Ton setzt aus, die Bake rastet nicht ein. Abtastrate unter Einstellungen > Radio senken oder das Gerät an einen anderen USB-Anschluss stecken").arg(deviceName)
                      : qsTr("Pluto-Verbindung schafft diese Abtastrate nicht: Der Ton setzt aus, die Bake rastet nicht ein. Abtastrate unter Einstellungen > Radio senken oder Anbindung beschleunigen")
        const load = link.cpu_own === undefined ? ""
                   : " " + (link.cpu_all === undefined
                            ? qsTr("CPU-Last StyXmtr: %1 %").arg(Theme.num(link.cpu_own * 100, 0))
                            : qsTr("CPU-Last: StyXmtr %1 %, gesamt %2 %")
                                  .arg(Theme.num(link.cpu_own * 100, 0)).arg(Theme.num(link.cpu_all * 100, 0)))
        if (usbReceiver)
            return qsTr("Kleinste Abtastrate aktiv. Ursache: Rechner zu langsam oder USB-Verbindung stockt") + load
        return qsTr("Kleinste Abtastrate aktiv. Ursache: Rechner zu langsam oder Pluto-Verbindung stockt")
               + load + " "
               + qsTr("Bei hoher Rechnerlast: andere Programme schließen, Energieplan auf Höchstleistung (Laptop am Netz). Sonst Pluto direkt per USB oder über schnelleres Netz anbinden. Prozessor und Last stehen im Fehlerbericht (Einstellungen > Fehlerbericht)")
    }
    function beaconText(b) {
        if (b.lock === undefined) {
            return ""
        }
        const hz = Math.abs(b.offset_hz) < 0.05 ? 0 : b.offset_hz // no "-0,0"
        const offset = (hz >= 0 ? "+" : "") + Theme.num(hz, 1) + " Hz"
        // Correction off: still measured (S9 reference, MM beacon), but not
        // applied, so the state says that instead of "locked".
        const state = b.correction === false ? qsTr("Korrektur deaktiviert")
                    : b.locked ? qsTr("eingerastet") : (b.lock === "verloren" ? qsTr("verloren, gehalten") : qsTr("sucht"))
        return qsTr("Bake %1  %2").arg(state).arg(offset) + (b.pll_locked ? "  ·  PLL" : "")
               + (b.pinned ? "  ·  " + qsTr("festgelegt") : "")
    }

    // The text of the middle beacon: per block the most recently read frame.
    SettingsDialog {
        id: settingsDialog
        radio: window.radio
        onReporterWindowWanted: reporterWindow.open()
    }
    // Who listens where on QO-100 (StyXmtr-Reporter).
    ReporterWindow {
        id: reporterWindow
        radio: window.radio
        onStationChosen: station => window.tuneToStation(station)
    }
    function tuneToStation(station) {
        if (reporterWindow.canTune)
            recallMark({ hz: station.hz, mode: station.mode, filter: "", nr: "" })
    }
    // "listens" counts: the label stands above a signal that comes from somebody else.
    function stationsTip(list) {
        const most = 12
        const lines = list.slice(0, most).map(s => {
            const ago = radio.reporter.minutesAgo(s.utc)
            const mhz = Theme.freq(s.hz / 1e6, 6, true)
            return ago < 1 ? qsTr("%1 hört auf %2 MHz, %3, gerade gemeldet").arg(s.call).arg(mhz).arg(s.mode)
                           : qsTr("%1 hört auf %2 MHz, %3, vor %4 min").arg(s.call).arg(mhz).arg(s.mode).arg(ago)
        })
        if (list.length > most)
            lines.push(qsTr("und %1 weitere").arg(list.length - most))
        return lines.join("\n")
    }
    // The text of the transcription: one window, whichever panel opens it.
    TranscriptionWindow {
        id: transcriptionWindow
        transcriber: window.radio.transcriber
    }
    // The picture of HamDRM in large, likewise one window, and that of the ALT-Modem.
    FileModemWindow {
        id: hamdrmWindow
        prefix: "hamdrm"
        title: "HamDRM"
        modem: window.radio.hamdrm
    }
    FileModemWindow {
        id: altWindow
        prefix: "alt"
        title: "ALT-Modem"
        modem: window.radio.altModem
    }
    // The preset for weak computers stops the transcription; its window goes with it.
    Connections {
        target: window.radio
        function onLowLoadPresetApplied() { transcriptionWindow.close() }
    }

    // -- Start window: registration and beta ---------------------------------
    // Only appears when there is something to say: trial period, reminder before
    // expiry, or locked. When locked it cannot be dismissed.
    Popup {
        id: startWindow
        objectName: "startWindow"
        readonly property var reg: window.radio.registration || ({})
        readonly property bool blocked: reg.usable === false
        readonly property bool wanted: blocked || reg.mode === "trial" || !!reg.remind
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 520
        modal: true
        closePolicy: blocked ? Popup.NoAutoClose : Popup.CloseOnEscape
        // After a key was accepted the window stays until "Weiter", so the user
        // sees that it worked (registered, it would otherwise vanish at once).
        visible: (wanted || keyAccepted) && !dismissed
        property bool dismissed: false
        property bool keyAccepted: false
        background: Rectangle { color: Theme.popup; border.color: Theme.border; radius: 6 }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Label {
                text: "StyXmtr " + (startWindow.reg.version || "")
                font.pixelSize: 20
                color: window.accent
            }
            Label {
                objectName: "startText"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.text
                text: {
                    const r = startWindow.reg
                    switch (r.mode) {
                    case "beta": return qsTr("Diese Beta läuft am %1 ab, in %2 Tagen. Danach startet sie nicht mehr; die neue Version gibt es auf der Website.")
                                        .arg(r.expires).arg(r.days_left)
                    case "beta_expired": return qsTr("Diese Beta ist am %1 abgelaufen. Bitte die neue Version holen.").arg(r.expires)
                    case "trial": return qsTr("StyXmtr ist kostenlos. Nach %1 Tagen (am %2) braucht es eine Registrierung mit Rufzeichen und E-Mail-Adresse.")
                                         .arg(r.days_left).arg(r.expires)
                    case "expired": return r.problem === "callsign"
                                    ? qsTr("Der Schlüssel gehört zum Rufzeichen %1, eingestellt ist ein anderes.").arg(r.callsign)
                                    : qsTr("Die 30 Tage ohne Registrierung sind vorbei. Die Registrierung ist kostenlos.")
                    default: return ""
                    }
                }
            }
            RowLayout {
                visible: !startWindow.keyAccepted && startWindow.reg.mode !== "beta" && startWindow.reg.mode !== "beta_expired"
                Layout.fillWidth: true
                KeyField {
                    id: keyField
                    objectName: "keyField"
                    Layout.fillWidth: true
                }
                Button {
                    text: qsTr("Übernehmen")
                    enabled: keyField.text.length > 10
                    onClicked: {
                        const error = window.radio.installKey(keyField.text)
                        keyError.text = error
                        if (error === "") {
                            keyField.text = ""
                            startWindow.keyAccepted = true
                            window.radio.open()
                        }
                    }
                }
            }
            Label {
                id: keyError
                visible: text !== ""
                color: Theme.warn
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Label {
                objectName: "startKeyAccepted"
                visible: startWindow.keyAccepted
                color: Theme.good
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                text: qsTr("Schlüssel angenommen. Registriert für %1%2.")
                          .arg(startWindow.reg.callsign || "")
                          .arg(startWindow.reg.holder ? " (" + startWindow.reg.holder + ")" : "")
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    visible: startWindow.reg.mode === "trial" || startWindow.reg.mode === "expired"
                    text: qsTr("Registrieren")
                    onClicked: Qt.openUrlExternally(startWindow.reg.register_url)
                }
                Button {
                    visible: startWindow.reg.mode === "beta_expired" || startWindow.reg.mode === "beta"
                    text: qsTr("Neue Version holen")
                    onClicked: Qt.openUrlExternally(startWindow.reg.download_url)
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: startWindow.blocked ? qsTr("Beenden") : qsTr("Weiter")
                    onClicked: startWindow.blocked ? Qt.quit() : (startWindow.dismissed = true)
                }
            }
        }
    }

    Popup {
        id: beaconTextPopup
        objectName: "beaconTextPopup"
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 620)
        height: Math.min(parent.height - 40, 520)
        modal: true
        background: Rectangle { color: Theme.popup; border.color: Theme.border; radius: 4 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label {
                color: window.dim
                font.pixelSize: 12
                readonly property var t: window.radio.beaconText
                text: t.frames_uncoded === undefined ? qsTr("Kein Bakentext - die Bake ist nicht eingerastet.")
                      : qsTr("Gelesen: %1 unkodiert, %2 mit FEC, %3 gefallen").arg(t.frames_uncoded).arg(t.frames_fec).arg(t.failed)
                        + "  ·  " + (t.timing ? qsTr("Takt steht") : qsTr("Takt wird gesucht"))
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                Column {
                    spacing: 10
                    Repeater {
                        model: Object.keys(window.radio.beaconText.blocks || {})
                        delegate: Column {
                            required property string modelData
                            readonly property var m: window.radio.beaconText.blocks[modelData]
                            spacing: 2
                            Label {
                                color: Theme.good
                                font.pixelSize: 12
                                text: qsTr("Block %1").arg(modelData) + "  ·  " + (m.kind === "fec" ? "FEC" : qsTr("unkodiert"))
                                      + (m.corrected > 0 ? ", " + qsTr("%1 Byte korrigiert").arg(m.corrected) : "")
                                      + "  ·  " + new Date(m.received_at * 1000).toLocaleTimeString(Theme.locale, "HH:mm:ss")
                            }
                            Label {
                                color: Theme.text
                                font.family: Fonts.mono
                                font.pixelSize: 12
                                text: m.lines.join("\n")
                            }
                        }
                    }
                }
            }
            Button {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Schließen")
                onClicked: beaconTextPopup.close()
            }
        }
    }

    // -- Quit and full screen ------------------------------------------------
    // In full screen there is no title bar and no close button: Exit in the
    // status bar and Ctrl+Q (Cmd+Q on the Mac) ask first, so that a stray click in
    // the corner does not end the program. While transmitting the PTT drops
    // first. F11 switches full screen like the check box under Darstellung, Esc
    // leaves it (only in the main window and not while the quit question is open).
    function askQuit() {
        // While the modal Settings are open the main window takes no clicks:
        // bring them to the front instead of a question nobody can answer.
        if (settingsDialog.visible) {
            raiseSettings()
            return
        }
        quitPopup.open()
    }
    function raiseSettings() {
        if (!settingsDialog.visible)
            return
        settingsDialog.raise()
        settingsDialog.requestActivate()
    }
    function quitNow() {
        const tx = window.radio.transmit
        if (tx && tx.ptt)
            tx.setPtt(false)
        window.close()
    }
    Shortcut {
        sequences: ["F11"]
        context: Qt.ApplicationShortcut
        onActivated: Theme.setFullScreen(!Theme.fullScreen)
    }
    Shortcut {
        sequences: ["Esc"]
        enabled: Theme.fullScreen && !quitPopup.opened
        onActivated: Theme.setFullScreen(false)
    }
    Shortcut {
        sequences: ["Ctrl+Q"]
        context: Qt.ApplicationShortcut
        onActivated: window.askQuit()
    }
    Popup {
        id: quitPopup
        objectName: "quitPopup"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        padding: 16
        background: Rectangle { color: Theme.popup; border.color: Theme.border; radius: 4 }
        ColumnLayout {
            spacing: 8
            Label {
                text: qsTr("StyXmtr beenden?")
                color: Theme.text
                font.bold: true
            }
            Label {
                objectName: "quitWhileTransmitting"
                visible: !!window.radio.transmit && window.radio.transmit.ptt
                text: qsTr("StyXmtr sendet gerade. Die PTT fällt zuerst ab.")
                color: Theme.warn
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                Button {
                    objectName: "quitCancel"
                    text: qsTr("Abbrechen")
                    onClicked: quitPopup.close()
                }
                Button {
                    objectName: "quitConfirm"
                    text: qsTr("Beenden")
                    onClicked: {
                        quitPopup.close()
                        window.quitNow()
                    }
                }
            }
        }
    }

    // The columns in groups with headers to fold; the states stay remembered. Since
    // 18 Dec 2026 the only arrangement (requested by the author): "Klassisch" without
    // headers and the choice in Settings > Darstellung are gone.
    // The columns' measures: a button of the column, the bold heading "Instrumente",
    // the values right of RIT, XIT, AF, MIC and PWR ("+2500 Hz", as VfoBlock), the
    // spacing inside a group.
    readonly property real buttonHeight: buttonProbe.implicitHeight
    readonly property real headingHeight: headingProbe.implicitHeight
    readonly property int offsetValueWidth: Math.ceil(offsetMetrics.advanceWidth("+2500 Hz")) + 2
    readonly property int columnSpacing: 10
    // Where the memory receivers stand: "left", "right" or "" (in no place).
    readonly property string memoryRxSide: Theme.sidebarLeftOrder.indexOf("memoryRx") >= 0 ? "left"
                                         : Theme.sidebarOrder.indexOf("memoryRx") >= 0 ? "right" : ""
    onMemoryRxSideChanged: if (memoryRxSide === "") memoryRxColumn.parent = groupParking
    // Gap above a group in its column (order: the keys shown, top to bottom): 6 px
    // above every header except the first, the gap between two button rows, open or
    // closed alike (requested by the author, 11 Dec 2026; before half gap + 10).
    function groupTop(order, key) {
        return order.indexOf(key) <= 0 ? 0 : 6
    }
    // Top of a column. The heading "Instrumente" on the level of the first (lowest)
    // row of the memory markers in the spot strip; the instruments themselves start
    // at the top edge of the spectrum. Every header is as high as a button and grows
    // upwards by the difference, so the instruments keep their place.
    function columnTop(order) {
        // The strip's real height: it can be higher than its rows, so that the fold
        // button keeps 8 px to the window edge and the band scope.
        const base = waterfallSection.open
                     ? waterfallSection.headerHeight + spotStrip.height - spotStrip.rowHeight - spotStrip.bottomGap
                     : 8
        const raised = base - (buttonHeight - headingHeight)
        if (order.length > 0 && order[0] === "memoryRx")
            return Math.max(8, raised)
        return Math.max(0, raised)
    }
    // Below the heading "Instrumente" down to the top edge of the spectrum, when the
    // group comes first (row plus gap of the strip); further down like any group.
    readonly property real instrumentsFirstTop: Math.max(4, spotStrip.rowHeight + spotStrip.bottomGap
                                                            - headingHeight)
    Settings {
        id: sidebarGroups
        category: "ui/sidebarGroups"
        property bool instruments: true
        property bool bandMode: true
        property bool receive: true
        property bool vfo: true
        property bool audio: true
        property bool transmit: true
        property bool panelRow1: true
        property bool panelRow2: true
        property bool clock: true // until 18 Dec 2026, the one clock
        property bool clockLocal: true
        property bool clockUtc: true
        property bool instrumentsRx: true
        property bool instrumentsTx: true
        property bool instrumentsStatus: true
        property bool callsign: true
        property bool gpo: true
    }
    // The left column unfolded or folded in (button at the left above the band
    // scope), the same for both layouts.
    Settings {
        id: leftColumnStore
        category: "ui/leftColumn"
        property bool shown: true
    }

    // -- Layout 2: the window grows when an area does not fit ------------------
    // A display in area 1 opens: it and the button bar of area 2 (with the 150 px
    // of area 2 below it) must fit. An area in area 2 opens: it must fit below
    // that button bar. If not, the window grows by what is missing, at most to
    // the screen; only as a normal window, not maximized or in full screen.
    property string pendingFit: ""
    readonly property real maxFitHeight: Screen.desktopAvailableHeight - 40
    function requestFit(what) {
        if (!layout2 || visibility !== Window.Windowed)
            return
        pendingFit = what
        fitTimer.restart()
    }
    function fitNow() {
        const what = pendingFit
        pendingFit = ""
        if (!layout2 || visibility !== Window.Windowed || what === "")
            return
        const barBottom = area2Buttons.mapToItem(lowerColumn, 0, area2Buttons.height).y
        let needed = barBottom + area2.Layout.minimumHeight
        if (what !== "area1") {
            const section = findSection(what)
            if (!section)
                return
            needed = Math.max(needed, barBottom + section.height)
        }
        const missing = Math.ceil(needed - lower.availableHeight)
        if (missing <= 0)
            return
        const wanted = Math.min(height + missing, Math.max(height, maxFitHeight))
        if (wanted <= height)
            return
        // Grow downwards; if the screen ends, move the window up.
        const bottom = Screen.virtualY + Screen.desktopAvailableHeight
        if (y + wanted > bottom - 8)
            y = Math.max(Screen.virtualY + 32, bottom - 8 - wanted)
        height = wanted
    }
    function findSection(key) {
        for (const child of area2Content.children)
            if (child.objectName === "area2_" + key)
                return child
        return null
    }
    Timer {
        id: fitTimer
        // After the opened area has been loaded and laid out.
        interval: 60
        onTriggered: window.fitNow()
    }
    Connections {
        target: uiState
        function onArea1Changed() { if (uiState.area1 !== "") window.requestFit("area1") }
    }

    // Which areas are open and which tab is active, remembered as in LogRunner.
    Settings {
        id: uiState
        category: "ui/sections"
        property bool waterfall: true
        // Right column shown or folded away (button at the top right above the
        // band scope, requested by the author, 13 Dec 2026).
        property bool sidebar: true
        property bool voiceKeyer: true
        property bool rigControls: false
        property string tab: "audio"
        property bool detail: false
        property bool tune: false
        property bool audioPanel: false
        property bool memories: true
        property bool sMeter: true
        property string unit: "s"
        // Share of the spectrum above the waterfall, like LogRunner's scope.split.
        property real split: 0.38
        // Step for the mouse wheel on the waterfall: the digit of the frequency display turned last.
        property int step: 10
        property int peakLabel: 4
        // Max hold in the spectrum: hold time in ms, 0 off, -1 permanent.
        property int maxHold: 0
        // Max hold from the smoothed curve, off by default.
        property bool maxHoldSmoothed: false
        // Layout 2: the displays open in the upper area, comma-separated ("" = none;
        // one at most while Panel-Reihe 1 shows one at a time), and the control
        // areas that only exist there individually.
        property string area1: ""
        // Height of every display in area 1 that has been open already (JSON, key ->
        // pixels): all get the largest, so that the area does not jump when switching.
        // The last value per display, so the height may also shrink again.
        property string area1Heights: "{}"
        property bool rxPanel: false
        property bool txPanel: false
        property bool freedvPanel: false
        property bool scopePanel: false
        property bool recordingPanel: false
        property bool transcriptionPanel: false
        property bool cwPanel: false
        property bool hamdrmPanel: false
        property bool altPanel: false
        // Layout 1: beacon sync and MM beacon as areas of their own (in layout 2 they
        // belong to area 1, uiState.area1).
        property bool beaconPanel: false
        property bool mmPanel: false
        // The area "User-Btn" (Settings > User), both layouts.
        property bool userPanel: false
    }
    Settings {
        id: memoryStore
        category: "ui/memories"
        property string slots: "[]"
        property int count: 10
    }
    readonly property var memorySlots: {
        try {
            return JSON.parse(memoryStore.slots || "[]")
        } catch (e) {
            return []
        }
    }

    // Tabs without a button of their own (their content is in the sidebar): if
    // Gerät bedienen were there, it could no longer be closed.
    Component.onCompleted: {
        // The Filter tab has been merged into Receive.
        if (uiState.tab === "filter")
            uiState.tab = "rx"
        if (["audio", "band", "mode", "vfo"].indexOf(uiState.tab) >= 0)
            uiState.rigControls = false
        // In layout 1 every tab of Gerät bedienen toggles as an area of its own.
        // If the former shared area was open, it is now its tab.
        const ownArea = { beacon: "beaconPanel", rx: "rxPanel", freedv: "freedvPanel",
                          mmbeacon: "mmPanel", tx: "txPanel", scope: "scopePanel" }
        if (uiState.rigControls && ownArea[uiState.tab])
            uiState[ownArea[uiState.tab]] = true
        uiState.rigControls = false
        radio.stepHz = uiState.step
        restoreGeometry()
    }

    // Only what is visible is polled: detail view and beacon image.
    // The displays open in area 1 of layout 2.
    readonly property var area1Open: uiState.area1 === "" ? [] : uiState.area1.split(",")
    readonly property bool detailShown: (layout2 ? area1Open.includes("detail") : uiState.detail) && radio.connected
    readonly property bool beaconShown: (layout2 ? area1Open.includes("beacon") && tabAvailable("beacon")
                                                 : (uiState.beaconPanel && tabAvailable("beacon"))
                                                   || (uiState.rigControls && rigControls.shown === "beacon")) && radio.connected

    // -- Layout 2 --------------------------------------------------------------------
    // Exactly one display on top, as high as its content; below it the control areas,
    // any number, in an area that fills the rest and scrolls by itself.
    readonly property bool layout2: Theme.layout === 2
    // Arrow keys for the frequency: free as long as nothing with focus needs them itself.
    // Blocked only for text fields (cursorPosition), lists (currentIndex), sliders
    // and spin boxes (stepSize) and the divider above the waterfall (fraction).
    // Also blocked while another window of the program has the focus (settings, side
    // windows): Qt counts the main window as active as long as one of its own windows
    // is, so its shortcuts took the arrow keys from the sliders under Settings >
    // Darstellung (reported 21 Dec 2026). The main window then has no focus item.
    readonly property bool arrowsTune: {
        const item = activeFocusItem
        if (!item)
            return false
        return item.cursorPosition === undefined && item.currentIndex === undefined
               && item.stepSize === undefined && item.fraction === undefined
    }
    // Move the step to the next power of ten above (factor 10) or below
    // (0.1), between 1 Hz and 1 GHz - like a click on the neighbouring digit.
    function moveStep(factor) {
        const now = Math.max(1, radio.stepHz)
        const power = factor > 1 ? Math.floor(Math.log10(now) + 1e-9) + 1 : Math.ceil(Math.log10(now) - 1e-9) - 1
        const next = Math.min(1000000000, Math.max(1, Math.pow(10, power)))
        uiState.step = next
        radio.stepHz = next
    }
    function tuneSteps(count) {
        if (radio.connected && radio.frequencyHz > 0) {
            radio.turnTo(radio.frequencyHz + count * Math.max(1, radio.stepHz))
            radio.noteTuningStep(Math.max(1, radio.stepHz))
        }
    }
    readonly property var area1HeightMap: {
        try {
            return JSON.parse(uiState.area1Heights || "{}")
        } catch (e) {
            return ({})
        }
    }
    readonly property real area1Height: Math.max(0, ...Object.values(area1HeightMap).map(Number))
    function noteArea1Height(key, h) {
        const rounded = Math.ceil(h)
        if (!(rounded > 0) || area1HeightMap[key] === rounded)
            return
        const next = Object.assign({}, area1HeightMap)
        next[key] = rounded
        uiState.area1Heights = JSON.stringify(next)
    }
    // Icons to the left of the labels of the area buttons.
    readonly property var sectionIcons: ({
        beacon: "beacon_sync", beaconPanel: "beacon_sync", detail: "detail",
        mmbeacon: "mm_beacon", mmPanel: "mm_beacon", sMeter: "s_plot",
        audioPanel: "audio", rxPanel: "receive", freedvPanel: "freedv",
        memories: "memory", txPanel: "transmit", tune: "tune",
        voiceKeyer: "voice_keyer", scopePanel: "waterfall",
        recordingPanel: "recording", transcriptionPanel: "transcription", cwPanel: "cw", hamdrmPanel: "hamdrm",
        altPanel: "alt_modem", userPanel: "user"
    })
    // Radio.deviceNotice in words: which of the sound cards went or came back.
    function deviceNoticeText(notice) {
        const parts = []
        if (notice && notice.gone && notice.gone.length > 0)
            parts.push(qsTr("Audiogerät abgezogen: %1").arg(notice.gone.join(", ")))
        if (notice && notice.back && notice.back.length > 0)
            parts.push(qsTr("Audiogerät angesteckt: %1").arg(notice.back.join(", ")))
        return parts.join("; ")
    }
    function sectionIcon(key) {
        const name = sectionIcons[key]
        return name ? "qrc:/icons/" + name + ".png" : ""
    }
    // A click on the tag of a special frequency: mode, frequency, filter and NR, each only
    // if the row sets it. The mode first, because RADE lands on its calling frequency. In
    // the data modes the rig manages filter and NR itself. RADE only with its library and
    // while the modes are not both deselected.
    function recallMark(mark) {
        const modeFits = mark.mode !== "" && radio.modes.indexOf(mark.mode) >= 0
            && (!mark.mode.startsWith("RADE") || tabAvailable("freedv"))
        const mode = modeFits ? mark.mode : radio.mode
        if (mode !== radio.mode)
            radio.setMode(mode)
        radio.setFrequency(mark.hz)
        if (modeFits)
            radio.keepMode()
        if (Choices.dataModes.indexOf(mode) >= 0)
            return
        if (mark.filter !== "")
            radio.setRx("filter", mark.filter)
        if (mark.nr !== "")
            radio.setRx("nr_mode", mark.nr)
    }
    function tabAvailable(key) { return rigControls.tabs.some(t => t.key === key) }
    // The buttons have the same (English) names in all languages, hence also the
    // same order; the title of the area stays translated (label).
    function sortedByLabel(list) {
        return list.slice().sort((a, b) => a.button.localeCompare(b.button, "en", { sensitivity: "base" }))
    }
    readonly property var area1Items: sortedByLabel([
        { key: "beacon", label: qsTr("Baken-Sync."), button: "Beacon sync", tab: "beacon" },
        { key: "detail", label: qsTr("Detail"), button: "Detail", comp: detailComp },
        { key: "mmbeacon", label: qsTr("MM-Bake"), button: "MM beacon", tab: "mmbeacon" },
        { key: "sMeter", label: qsTr("S-Plot"), button: "S-Plot", comp: sMeterComp }
    ].filter(i => !i.tab || tabAvailable(i.tab)))
    // Layout 1: the tabs of Gerät bedienen as areas of their own, each independent
    // (previously they replaced each other).
    readonly property var layout1TabItems: sortedByLabel([
        { key: "beaconPanel", label: qsTr("Baken-Sync."), button: "Beacon sync", tab: "beacon" },
        { key: "rxPanel", label: qsTr("Empfang"), button: "Receive", tab: "rx" },
        { key: "freedvPanel", label: qsTr("FreeDV"), button: "FreeDV", tab: "freedv" },
        { key: "mmPanel", label: qsTr("MM-Bake"), button: "MM beacon", tab: "mmbeacon" },
        { key: "txPanel", label: qsTr("Senden"), button: "Transmit", tab: "tx" },
        { key: "scopePanel", label: qsTr("Bandscope"), button: "Bandscope", tab: "scope" }
    ].filter(i => tabAvailable(i.tab)))
    readonly property var area2Items: sortedByLabel([
        { key: "audioPanel", label: qsTr("Audio"), button: "Audio", comp: audioComp },
        { key: "rxPanel", label: qsTr("Empfang"), button: "Receive", tab: "rx" },
        { key: "freedvPanel", label: qsTr("FreeDV"), button: "FreeDV", tab: "freedv" },
        { key: "memories", label: qsTr("Memory"), button: "Memory", comp: memoryComp },
        { key: "txPanel", label: qsTr("Senden"), button: "Transmit", tab: "tx" },
        { key: "tune", label: qsTr("Tune"), button: "Tune", comp: tuneComp },
        { key: "voiceKeyer", label: qsTr("Voice-Keyer"), button: "Voice-Keyer", comp: voiceKeyerComp },
        { key: "userPanel", label: "User-Btn", button: "User-Btn", comp: userComp },
        { key: "recordingPanel", label: qsTr("Recording"), button: "Recording", comp: recordingComp },
        { key: "transcriptionPanel", label: qsTr("Transkription"), button: "Transcription", comp: transcriptionComp },
        { key: "cwPanel", label: "CW Decoder", button: "CW Decoder", comp: cwComp },
        { key: "hamdrmPanel", label: "HamDRM", button: "HamDRM", comp: hamdrmComp },
        { key: "altPanel", label: "ALT-Modem", button: "ALT-Modem", comp: altComp },
        // Stays here rather than in area 1.
        { key: "scopePanel", label: qsTr("Bandscope"), button: "Bandscope", tab: "scope" }
    ].filter(i => (!i.tab || tabAvailable(i.tab)) && !panelHidden(i.key)))
    Component { id: detailComp; DetailView { radio: window.radio } }
    Component { id: sMeterComp; SMeterPlot { radio: window.radio } }
    Component { id: audioComp; AudioPanel { tx: window.radio.transmit; dataMode: window.radio.dataAudio } }
    Component {
        id: memoryComp
        MemoryKeys {
            radio: window.radio
            store: memoryStore
        }
    }
    Component { id: tuneComp; TunePanel { tx: window.radio.transmit; radio: window.radio } }
    Component { id: voiceKeyerComp; VoiceKeyer { tx: window.radio.transmit; dataMode: window.radio.dataAudio } }
    Component { id: userComp; UserColumns {} }
    // The area "User-Btn" (requested by the author, 18 Dec 2026): one to five columns
    // (Theme.userColumnCount, before always four) side by side, each up to three groups
    // of the left and right column as chosen under Settings > User-Btn
    // (Theme.userColumns, three places since 21 Dec 2026); the same group may stand in
    // several columns and beside the sidebar. Within a column the groups stand one
    // below the other like in the columns: empty places are skipped, 6 px above every
    // group but the first (window.groupTop). A Loader per group like the places of
    // the columns, which hand key and first to their group.
    // Width: an equal share each, or with Theme.userFixedWidth the standard width of
    // the groups (21 Dec 2026): 250 like the Bedienspalte, 280 with a memory receiver
    // like the left column; the columns stand in the middle, the rest stays free
    // in equal parts left and right (requested by the author, 22 Dec 2026; before
    // the columns started on the left).
    readonly property int userStandardWidth: 250
    readonly property int userMemoryRxWidth: 280
    // With the standard width the columns stand in the middle: the free room goes
    // in equal parts to the two fillers, which take no spacing; when the columns
    // do not fit, they start on the left as before.
    component UserColumns: RowLayout {
        objectName: "userColumns"
        spacing: 0
        Item {
            objectName: "userColumnsLeft"
            visible: Theme.userFixedWidth
            Layout.fillWidth: true
        }
        RowLayout {
            id: userColumns
            objectName: "userColumnsInner"
            Layout.fillWidth: !Theme.userFixedWidth
            // Not capped by the columns' maximum width, which follows the width itself.
            Layout.maximumWidth: Number.POSITIVE_INFINITY
            Layout.alignment: Qt.AlignTop
            spacing: 12 // like the main column to the sidebar
            Repeater {
                model: Theme.userColumnsShown
                delegate: ColumnLayout {
                    id: userColumn
                    required property var modelData
                    required property int index
                    readonly property var order: modelData.filter(key => key !== "" && window.groupComponent(key) !== null)
                    readonly property real columnWidth: order.some(key => /^memoryRx[1-8]$/.test(key))
                                                        ? window.userMemoryRxWidth : window.userStandardWidth
                    objectName: "userColumn_" + (index + 1)
                    spacing: 0
                    // Without the tick an equal share each: the same small preferred width
                    // for all, no minimum, and the layout spreads the rest evenly. An empty
                    // column has no width of its own, and a group's implicit width would win
                    // otherwise. Until 22 Dec 2026 the share was the minimum width, taken from
                    // the current width: the columns grew with the window but never shrank
                    // again (reported by the author).
                    Layout.fillWidth: !Theme.userFixedWidth
                    Layout.preferredWidth: Theme.userFixedWidth ? columnWidth : 1
                    Layout.minimumWidth: Theme.userFixedWidth ? columnWidth : 0
                    Layout.maximumWidth: Theme.userFixedWidth ? columnWidth : Number.POSITIVE_INFINITY
                    Layout.alignment: Qt.AlignTop
                    Repeater {
                        model: userColumn.order
                        delegate: Loader {
                            required property string modelData
                            required property int index
                            readonly property string key: modelData
                            readonly property bool first: index === 0
                            objectName: "userPlace_" + (userColumn.index + 1) + "_" + (index + 1)
                            Layout.fillWidth: true
                            Layout.topMargin: window.groupTop(userColumn.order, key)
                            sourceComponent: window.groupComponent(key)
                        }
                    }
                }
            }
        }
        Item {
            objectName: "userColumnsRight"
            visible: Theme.userFixedWidth
            Layout.fillWidth: true
        }
    }
    Component { id: recordingComp; RecordingPanel { recorder: window.radio.recorder; iqRecorder: window.web ? null : window.radio.iqRecorder; tx: window.radio.transmit; receiveOnly: window.receiveOnly; receiverName: window.usbReceiver || window.web ? window.deviceName : "" } }
    Component { id: transcriptionComp; TranscriptionPanel { transcriber: window.radio.transcriber; textWindow: transcriptionWindow } }
    Component { id: cwComp; CwPanel { reader: window.radio.cwReader } }
    Component { id: hamdrmComp; HamDrmPanel { modem: window.radio.hamdrm; receiveOnly: window.receiveOnly; simplex: window.radio.hearsNoOwnSignal; pictureWindow: hamdrmWindow } }
    Component { id: altComp; AltModemPanel { modem: window.radio.altModem; receiveOnly: window.receiveOnly; simplex: window.radio.hearsNoOwnSignal; pictureWindow: altWindow } }
    // A tab of Gerät bedienen as an area of its own.
    Component {
        id: rigTabComp
        RigControls {
            objectName: "rigTab"
            radio: window.radio
            showTabs: false
            lastQo100Hz: window.lastQo100Hz
            peakLabel: uiState.peakLabel
            onPeakLabelChosen: v => uiState.peakLabel = v
            maxHold: uiState.maxHold
            onMaxHoldChosen: v => { uiState.maxHold = v; waterfall.clearHold() }
            maxHoldSmoothed: uiState.maxHoldSmoothed
            onMaxHoldSmoothedChosen: on => uiState.maxHoldSmoothed = on
            unit: uiState.unit
            onUnitChosen: u => uiState.unit = u
            onDecodeRequested: beaconTextPopup.open()
        }
    }
    // An area in layout 2: only the content, loaded while it is open. Instead of
    // a heading the button bar of the area is on top.
    // Title of the Audio area with the active AF set.
    readonly property string audioTitle: qsTr("Audio (AF-Set %1)").arg(window.radio.afSet)

    component AreaSection: Section {
        id: areaSection
        required property var item
        required property bool shownNow
        // Area 1: all displays the same height.
        property bool equalHeight: false
        Layout.fillWidth: true
        // Audio says in its title which AF set it applies to.
        title: item.key === "audioPanel" ? window.audioTitle : item.label
        showHeader: false
        // Area 2 keeps the headings of the sub-areas,
        // area 1 shows only one display below its button bar anyway.
        showTitle: !equalHeight
        // Below the button bar of area 2 the line already runs at full width;
        // its own line would be shorter by the scroll bar.
        titleLine: equalHeight || window.firstArea2Key !== item.key
        open: shownNow
        Loader {
            id: areaLoader
            Layout.fillWidth: true
            Layout.topMargin: areaSection.showTitle ? 0 : 6
            // With a fixed height the Loader stretches the content; charts grow with it.
            Layout.preferredHeight: areaSection.equalHeight && item
                                    ? Math.max(window.area1Height, item.implicitHeight) : -1
            active: areaSection.shownNow
            sourceComponent: areaSection.item.comp || rigTabComp
            // A tab on its own: as high as its content, without a minimum height.
            onLoaded: if (areaSection.item.tab) {
                item.current = areaSection.item.tab
                item.minPageHeight = 0
            }
            readonly property real naturalHeight: item ? item.implicitHeight : 0
            onNaturalHeightChanged: if (areaSection.equalHeight) window.noteArea1Height(areaSection.item.key, naturalHeight)
        }
    }
    // The two panel rows (requested by the author, 12 Dec 2026): row 1 the
    // displays (area 1 of layout 2), row 2 the controls (area 2). In layout 1
    // under their headings in the sidebar, in layout 2 at the start of each bar.
    // The buttons of both panel rows in layout 1, alphabetical from left to right and
    // then downwards; the buttons are English in all languages.
    readonly property var layout1PanelItems: [
        { key: "detail", button: "Detail" },
        { key: "tune", button: "Tune" },
        { key: "audioPanel", button: "Audio" },
        { key: "memories", button: "Memory" },
        { key: "voiceKeyer", button: "Voice-Keyer" },
        { key: "userPanel", button: "User-Btn" },
        { key: "recordingPanel", button: "Recording" },
        { key: "transcriptionPanel", button: "Transcription" },
        { key: "cwPanel", button: "CW Decoder" },
        { key: "hamdrmPanel", button: "HamDRM" },
        { key: "altPanel", button: "ALT-Modem" },
        { key: "sMeter", button: "S-Plot" }
    ].filter(i => !panelHidden(i.key))
        .concat(layout1TabItems.map(i => ({ key: i.key, button: i.button })))
        .sort((a, b) => a.button.localeCompare(b.button, "en", { sensitivity: "base" }))
    readonly property var panelRow1Keys: ["beacon", "beaconPanel", "detail", "mmbeacon", "mmPanel", "sMeter"]
    // The buttons of one panel row in the sidebar (layout 1): two equal columns.
    component SectionButtonGrid: GridLayout {
        id: sectionGrid
        required property var items
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 6
        rowSpacing: 6 // like the buttons above
        Repeater {
            model: sectionGrid.items
            delegate: Button {
                required property var modelData
                readonly property bool isTab: modelData.key.startsWith("tab:")
                readonly property string tabKey: isTab ? modelData.key.substring(4) : ""
                objectName: "sectionButton"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: modelData.button
                font.pixelSize: 12
                icon.source: window.sectionIcon(modelData.key)
                icon.width: 16
                icon.height: 16
                icon.color: palette.buttonText
                checkable: true
                checked: isTab ? (uiState.rigControls && rigControls.shown === tabKey)
                               : !!uiState[modelData.key]
                highlighted: checked
                onClicked: {
                    if (isTab) {
                        if (uiState.rigControls && rigControls.shown === tabKey) {
                            uiState.rigControls = false
                        } else {
                            uiState.tab = tabKey
                            uiState.rigControls = true
                        }
                    } else {
                        window.setPanelShown(modelData.key, !uiState[modelData.key])
                    }
                }
            }
        }
    }
    // The button bar above an area in layout 2: divider, then the title of the
    // panel row and the buttons side by side; in a narrow window the row wraps.
    component AreaButtons: ColumnLayout {
        id: areaButtons
        required property var items
        required property string prefix
        // A line below the buttons too (area 2).
        property bool bottomLine: false
        Layout.fillWidth: true
        spacing: 0
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: Theme.border
        }
        Flow {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Layout.bottomMargin: 2
            spacing: 6
            Repeater {
                model: areaButtons.items
                delegate: Button {
                    required property var modelData
                    objectName: areaButtons.prefix + modelData.key
                    width: 120
                    text: modelData.button
                    font.pixelSize: 12
                    icon.source: window.sectionIcon(modelData.key)
                    icon.width: 16
                    icon.height: 16
                    icon.color: palette.buttonText
                    checkable: true
                    // Both rows through panelShown/setPanelShown, so that "Nur ein Panel
                    // zugleich" (Settings > Darstellung) applies to each.
                    checked: window.panelShown(modelData.key)
                    highlighted: checked
                    onClicked: {
                        const on = !window.panelShown(modelData.key)
                        window.setPanelShown(modelData.key, on)
                        if (on && window.sectionKeys.indexOf(modelData.key) >= 0)
                            window.requestFit(modelData.key)
                    }
                }
            }
        }
        Rectangle {
            visible: areaButtons.bottomLine
            Layout.fillWidth: true
            Layout.topMargin: 6
            implicitHeight: 1
            color: Theme.border
        }
    }
    // The four displays for MIDI and console: in layout 2 the one display in
    // area 1, in layout 1 one area each.
    // Plus the control areas Audio to Waterfall individually and one button per
    // group to cycle through them: each press shows the next one and hides the
    // previous one, after the last one the group is closed.
    readonly property var layout1Panels: ({ beacon: "beaconPanel", detail: "detail", mmbeacon: "mmPanel", sMeter: "sMeter" })
    readonly property var displayKeys: area1Items.map(i => i.key)
    readonly property var sectionKeys: area2Items.map(i => i.key)
    // The topmost open area in area 2: it does not get a line of its own.
    readonly property string firstArea2Key: {
        const first = area2Items.find(i => !!uiState[i.key])
        return first ? first.key : ""
    }
    // The display of Panel-Reihe 1 behind a key: "detail" or, in layout 1, also
    // "beaconPanel"; "" for anything else.
    function row1Key(key) {
        if (layout1Panels[key] !== undefined)
            return key
        for (const k in layout1Panels)
            if (layout1Panels[k] === key)
                return k
        return ""
    }
    function panelShown(key) {
        const d = row1Key(key)
        if (d !== "")
            return layout2 ? area1Open.includes(d) : !!uiState[layout1Panels[d]]
        return !!uiState[key]
    }
    function setRow1Shown(d, on) {
        if (layout2) {
            const open = area1Open.filter(k => k !== d)
            if (on)
                open.push(d)
            uiState.area1 = open.join(",")
        } else {
            uiState[layout1Panels[d]] = on
        }
    }
    function setPanelShown(key, on) {
        const d = row1Key(key)
        if (d !== "") {
            // Panel-Reihe 1 like radio buttons (Settings > Darstellung, requested by
            // the author, 18 Dec 2026): opening one closes the others. Without it
            // the displays stand one below the other.
            if (on && Theme.panelRow1Exclusive) {
                for (const k of displayKeys) {
                    if (k !== d && panelShown(k))
                        setRow1Shown(k, false)
                }
            }
            setRow1Shown(d, on)
        } else {
            // Panel-Reihe 2 like radio buttons (Settings > Darstellung): opening one
            // closes the others, whether by button, MIDI or console.
            if (on && Theme.panelRow2Exclusive && sectionKeys.indexOf(key) >= 0) {
                for (const k of sectionKeys) {
                    if (k !== key && uiState[k])
                        uiState[k] = false
                }
            }
            uiState[key] = on
        }
    }
    // Switched on with several open: the topmost one stays.
    Connections {
        target: Theme
        function onPanelRow1ExclusiveChanged() {
            if (!Theme.panelRow1Exclusive)
                return
            const open = window.displayKeys.filter(k => window.panelShown(k))
            for (const k of open.slice(1))
                window.setRow1Shown(k, false)
        }
        function onPanelRow2ExclusiveChanged() {
            if (!Theme.panelRow2Exclusive)
                return
            const open = window.sectionKeys.filter(k => !!uiState[k])
            for (const k of open.slice(1))
                uiState[k] = false
        }
    }
    function cyclePanels(keys) {
        let last = -1
        keys.forEach((k, i) => { if (panelShown(k)) last = i })
        keys.forEach(k => setPanelShown(k, false))
        if (last + 1 < keys.length)
            setPanelShown(keys[last + 1], true)
    }
    function togglePanel(key) {
        if (key === "next1")
            cyclePanels(displayKeys)
        else if (key === "next2")
            cyclePanels(sectionKeys)
        else if (displayKeys.indexOf(key) >= 0 || sectionKeys.indexOf(key) >= 0)
            setPanelShown(key, !panelShown(key))
    }
    function shownOf(keys) {
        const open = keys.filter(k => panelShown(k))
        return open.length ? open[open.length - 1] : ""
    }
    readonly property var panelsShown: {
        const out = {}
        for (const k of displayKeys.concat(sectionKeys))
            out[k] = panelShown(k)
        out.current1 = shownOf(displayKeys)
        out.current2 = shownOf(sectionKeys)
        out.next1 = out.current1 !== ""
        out.next2 = out.current2 !== ""
        return out
    }
    onPanelsShownChanged: radio.setPanelsShown(panelsShown)
    onDetailShownChanged: radio.setViewsWanted(detailShown, beaconShown)
    onBeaconShownChanged: radio.setViewsWanted(detailShown, beaconShown)

    // The last frequency on QO-100, for switching back with the band selection.
    property real lastQo100Hz: 10489750000
    Connections {
        target: window.radio
        function onStateChanged() {
            if ((window.radio.band || {}).band === "qo100" && window.radio.frequencyHz > 10e9)
                window.lastQo100Hz = window.radio.frequencyHz
        }
        // Memory key assigned via rigctld or MIDI (long press on the keypad):
        // fetch the list again and show enough keys for the new one to be included.
        // A button on MIDI or the console expands or collapses a display.
        function onPanelToggleRequested(key) { window.togglePanel(key) }
        function onMemoriesStored() {
            const json = window.radio.memorySlotsJson()
            memoryStore.slots = json
            try {
                memoryStore.count = Math.min(50, Math.max(memoryStore.count, JSON.parse(json).length))
            } catch (e) {
            }
        }
    }

    // Spacing between the groups of the sidebar: half as large as the earlier
    // value (button height plus twice the column spacing).
    readonly property real halfGap: Math.max(0, (buttonHeight + 2 * columnSpacing) / 2 - 2 * columnSpacing)
    readonly property var autoVfoState: radio.autoVfo || ({})
    readonly property var autoRitState: radio.autoRit || ({})
    readonly property bool vfoUsable: radio.connected && (radio.vfo || {}).vfo !== undefined
    readonly property bool qo100: (radio.band || {}).band === "qo100"
    readonly property bool ssb: radio.mode === "USB" || radio.mode === "LSB"

    function autoVfoText() {
        const av = autoVfoState
        switch (av.state) {
        case "listening": return qsTr("Höre zu … %1 s").arg(Theme.num((av.seconds || 0), 1))
        case "done": return qsTr("VFO um %1 Hz geschoben").arg((av.shift_hz >= 0 ? "+" : "") + av.shift_hz)
        case "ambiguous": return qsTr("nicht eindeutig")
        case "no_speech": return qsTr("keine Sprache")
        case "aborted": return qsTr("abgebrochen")
        case "cancelled": return qsTr("abgebrochen")
        case "refused": return qsTr("abgelehnt")
        default: return ""
        }
    }
    function mhz(hz) {
        return Theme.num((hz / 1e6), 3) + " MHz"
    }
    // The two rows of the status line below the frequency display (StatusStrip, K26),
    // each a list of groups. Each item reads its state where the button for it reads
    // it, so line and buttons never disagree. `can`: a click on the tile works, by the
    // same rule that enables the button. `widest`: the longest texts of an item whose
    // text changes; its place is as wide as they need, so nothing beside it moves.
    function statusRows() {
        const on = b => b ? "on" : "off"
        const rx = key => window.rxValue(key, undefined)
        const bandName = key => key === "qo100" ? "QO-100" : key === "general" ? "---" : key
        const tx = window.radio.transmit
        const txs = tx ? (tx.settings || {}) : {}
        const vfo = window.radio.vfo || {}
        const band = (window.radio.band || {}).band || ""
        const filter = String(rx("filter") || "")
        const agc = String(rx("agc") || "")
        const offset = hz => (hz > 0 ? " +" : hz < 0 ? " \u2212" : " ") + Theme.num(Math.abs(hz || 0), 0)
        const peep = txs.roger_peep
        const dataMode = !!window.radio.dataAudio
        const st = window.radio.recorder ? (window.radio.recorder.state || {}) : {}
        const iq = window.radio.iqRecorder ? (window.radio.iqRecorder.state || {}) : {}
        const txOk = !!tx && tx.available
        const autoRitOn = !!(window.radio.autoRit || {}).active
        const receivers = memoryRxColumn.receivers || []
        // Memory receivers only, not the memory buttons M1 … Mx: those merely hand their
        // value to the active VFO and have no state (requested by the author, 22 Dec 2026).
        const memories = []
        const shown = items => items.filter(item => !(receiveOnly && transmitTiles.includes(item.key))
                                                    && !(web && iqTiles.includes(item.key)))
        // A memory receiver counts as on only while switched on, filled or not does
        // not matter; holding its audio („Ton dieses Empfängers halten“) shows it in
        // `good` (requested by the author, 21 Dec 2026). Only as many as set under
        // Darstellung > Memory-Receiver (shownCount), not all eight.
        for (let i = 0; !web && i < Math.min(receivers.length, memoryRxColumn.shownCount); ++i) {
            const running = !!receivers[i] && !!receivers[i].on
            const held = running && memoryRxColumn.held === i
            memories.push({ key: "mr" + (i + 1), text: "MR" + (i + 1), state: held ? "good" : on(running),
                            can: !!receivers[i],
                            tip: held ? qsTr("Memory-Receiver an, Ton gehalten")
                                      : running ? qsTr("Memory-Receiver an") : qsTr("Memory-Receiver aus") })
        }
        // Two rows of whole groups, the groups in alphabetical order of their names, which
        // are not shown (requested by the author, 22 Dec 2026). The names are those of the
        // operating column and its areas; the order is the same in every language.
        return [
            [
                [ // Audio
                    { key: "afset1", text: "AF-Set 1", state: on(window.radio.afSet === 1), tip: "AF-Set 1",
                      can: true },
                    { key: "afset2", text: "AF-Set 2", state: on(window.radio.afSet === 2), tip: "AF-Set 2",
                      can: true },
                    { key: "afmute", text: "AF Mute", state: !dataMode && !!rx("af_mute") ? "warn" : "off", tip: qsTr("Empfangston stumm"),
                      can: window.radio.connected && window.radio.rx.af_mute !== undefined && !dataMode },
                    { key: "rxmute", text: "RX Mute", state: !dataMode && txs.tx_rx_mute ? "warn" : "off", tip: qsTr("RX beim Senden leiser (Ducking)"),
                      can: txOk && txs.tx_rx_mute !== undefined && !dataMode },
                    { key: "micmute", text: "Mic Mute", state: !dataMode && tx && tx.micMuted ? "warn" : "off", tip: qsTr("Mikro stumm (VOX tastet nicht)"),
                      can: !!tx && !dataMode },
                    { key: "micnr", text: "Mic NR", state: on(!dataMode && !!tx && tx.micNr), tip: "Mic NR",
                      can: !!tx && !dataMode },
                    { key: "eq", text: "EQ", state: on(!dataMode && !!tx && tx.eqOn), tip: "EQ",
                      can: !!tx && !dataMode }
                ],
                [ // Band/Mode
                    { key: "band", text: bandName(band), state: band ? "on" : "off", tip: qsTr("Band"),
                      widest: window.statusBands.map(b => bandName(b.key)).concat(["---"]),
                      can: window.vfoUsable && window.statusBands.some(b => b.key !== band) },
                    { key: "mode", text: window.radio.mode || "–", state: window.radio.mode ? "on" : "off", tip: qsTr("Betriebsart"),
                      widest: window.shownModes,
                      can: window.radio.connected && window.shownModes.length > 1 }
                ],
                [ // Empfang
                    { key: "filter", text: filter ? "FIL " + filter.replace("fil", "") : "FIL", state: on(filter !== ""), tip: qsTr("Filter"),
                      widest: ["FIL 0"],
                      can: window.radio.connected && window.radio.rx.filter !== undefined },
                    { key: "nr", text: "NR", state: on(String(rx("nr_mode") || "off") !== "off"), tip: qsTr("Rauschminderung"),
                      can: window.radio.connected && window.radio.rx.nr_mode !== undefined },
                    { key: "notch", text: "Auto notch", state: on(!!rx("auto_notch")), tip: "Auto notch",
                      can: window.radio.connected && window.radio.rx.auto_notch !== undefined },
                    { key: "agc", text: "HW AGC " + (agc === "slow" ? "Slow" : agc === "fast" ? "Fast" : "Off"), state: on(agc === "slow" || agc === "fast"), tip: "HW AGC",
                      widest: ["HW AGC Off", "HW AGC Slow", "HW AGC Fast"],
                      can: window.radio.connected && window.radio.rx.agc !== undefined },
                    { key: "sql", text: "SQL", state: on(!!rx("squelch_on")), tip: qsTr("Rauschsperre"),
                      can: window.radio.connected && window.radio.rx.squelch_on !== undefined }
                ],
                memories // Memory-Receiver
            ].map(shown),
            [
                [ // Recording
                    { key: "record", text: "Record" + (st.recording ? " " + (st.elapsed || "0:00") : ""), state: st.recording ? "rec" : "off", tip: qsTr("Aufnahme"),
                      widest: ["Record 00:00"],
                      can: !!window.radio.recorder && !st.saving },
                    { key: "iqrecord", text: "IQ Record", state: iq.recording ? "rec" : "off", tip: qsTr("IQ-Aufnahme"),
                      can: !!iq.available && !iq.playing }
                ],
                [ // Transmit, PTT in `tx` while transmitting
                    { key: "ptt", text: "PTT", state: tx && tx.onAir ? "tx" : "off", tip: qsTr("Senden"),
                      can: txOk },
                    { key: "vox", text: "VOX", state: on(!dataMode && !!tx && tx.vox), tip: "VOX",
                      can: txOk && !dataMode },
                    { key: "peep", text: "Roger beep", state: on(!dataMode && peep === "quindar"), tip: "Roger beep",
                      can: txOk && peep !== undefined && !tx.vox && !dataMode },
                    { key: "cwid", text: "CW ID", state: on(!dataMode && peep === "cw_id"), tip: "CW ID",
                      can: txOk && txs.cw_id_text !== undefined && !tx.vox && !dataMode && (peep === "cw_id" || String(txs.cw_id_text) !== "") }
                ],
                [ // Tune
                    { key: "qtoc", text: "QTOC", state: window.radio.qtocDecode ? "good" : "off", tip: "QTOC-Decode",
                      can: true }
                ],
                [ // VFO
                    { key: "vfoa", text: "VFO A", state: on(vfo.vfo === "a"), tip: "VFO A",
                      can: window.vfoUsable },
                    { key: "vfob", text: "VFO B", state: on(vfo.vfo === "b"), tip: "VFO B",
                      can: window.vfoUsable },
                    { key: "split", text: "Split", state: on(!!vfo.split), tip: "Split",
                      can: window.vfoUsable },
                    { key: "rit", text: "RIT" + (vfo.rit ? offset(vfo.rit_offset) : ""), state: on(!!vfo.rit), tip: "RIT",
                      widest: ["RIT" + offset(2500), "RIT" + offset(-2500)],
                      can: window.vfoUsable },
                    { key: "xit", text: "XIT" + (vfo.xit ? offset(vfo.xit_offset) : ""), state: on(!!vfo.xit), tip: "XIT",
                      widest: ["XIT" + offset(2500), "XIT" + offset(-2500)],
                      can: window.vfoUsable },
                    { key: "autovfo", text: "Auto-VFO", state: on((window.radio.autoVfo || {}).state === "listening"), tip: "Auto-VFO",
                      can: window.vfoUsable && window.qo100 && window.ssb && !autoRitOn },
                    { key: "autorit", text: "Auto-RIT", state: on(!!(window.radio.autoRit || {}).active), tip: "Auto-RIT",
                      can: window.vfoUsable && ((window.qo100 && window.ssb) || autoRitOn) }
                ]
            ].map(shown)
        ]
    }

    // The modes offered: what is deselected under Settings / Display is missing; the
    // current mode always stays visible.
    readonly property var shownModes: ["LSB", "USB", "CW", "CW-R", "USB-D", "LSB-D", "CW-D", "CW-R-D", "AM", "FM", "WFM", "RADE", "RADE2"]
        .filter(m => window.radio.modes.indexOf(m) >= 0)
        .filter(m => Theme.hiddenModes.indexOf(m) < 0 || m === window.radio.mode).sort()
    readonly property var statusBands: Choices.bands(window.radio.band || {}, window.lastQo100Hz)
    // A click on a tile of the status line (requested by the author, 22 Dec 2026): what
    // the button or list of the function does. More than two values: on to the next one,
    // after the last the first again, in the order of the list.
    function statusClick(key) {
        const radio = window.radio
        const tx = radio.transmit
        const txs = tx ? (tx.settings || {}) : {}
        const vfo = radio.vfo || {}
        const next = (values, now) => values[(values.indexOf(now) + 1) % values.length]
        const toggleRx = name => radio.setRx(name, !window.rxValue(name, false))
        const receiver = /^mr([1-8])$/.exec(key)
        if (receiver) {
            // Off, on, on with its audio held, off. Without its view (column folded)
            // nothing can be held.
            const i = Number(receiver[1]) - 1
            const entry = memoryRxColumn.receivers[i]
            if (!entry)
                return
            if (!entry.on)
                memoryRxColumn.switchOn(i, true)
            else if (memoryRxColumn.held !== i && memoryRxColumn.viewsWanted)
                memoryRxColumn.held = i
            else {
                if (memoryRxColumn.held === i)
                    memoryRxColumn.held = -1
                memoryRxColumn.switchOn(i, false)
            }
            return
        }
        switch (key) {
        case "afset1": radio.afSet = 1; break
        case "afset2": radio.afSet = 2; break
        case "afmute": toggleRx("af_mute"); break
        case "rxmute": tx.setTx("tx_rx_mute", !txs.tx_rx_mute); break
        case "micmute": tx.micMuted = !tx.micMuted; break
        case "micnr": tx.micNr = !tx.micNr; break
        case "eq": tx.eqOn = !tx.eqOn; break
        case "band": {
            const bands = window.statusBands
            const at = bands.findIndex(b => b.key === (radio.band || {}).band)
            radio.setFrequency(bands[(at + 1) % bands.length].start_hz)
            break
        }
        case "mode": radio.setMode(next(window.shownModes, radio.mode)); break
        case "filter": radio.setRx("filter", next(["fil0", "fil1", "fil2", "fil3"], window.rxValue("filter", ""))); break
        case "nr": radio.setRx("nr_mode", next(["off", "omlsa"], window.rxValue("nr_mode", "off"))); break
        case "notch": toggleRx("auto_notch"); break
        case "agc": radio.setRx("agc", next(["off", "slow", "fast"], window.rxValue("agc", "off"))); break
        case "sql": {
            // Off, level, level and voice, like the list.
            const voice = radio.rx.squelch_mode !== undefined
            const now = !window.rxValue("squelch_on", false) ? "off" : window.rxValue("squelch_mode", "level")
            const wanted = next(voice ? ["off", "level", "voice"] : ["off", "level"], now)
            if (wanted !== "off" && voice)
                radio.setRx("squelch_mode", wanted)
            radio.setRx("squelch_on", wanted !== "off")
            break
        }
        case "record": radio.recorder.toggleRecord(); break
        case "iqrecord": radio.iqRecorder.toggleRecord(); break
        case "ptt": tx.setPtt(!tx.ptt); break
        case "vox": tx.vox = !tx.vox; break
        case "peep": tx.setTx("roger_peep", txs.roger_peep === "quindar" ? "off" : "quindar"); break
        case "cwid": tx.setTx("roger_peep", txs.roger_peep === "cw_id" ? "off" : "cw_id"); break
        case "qtoc": radio.setQtocDecode(!radio.qtocDecode); break
        case "vfoa": radio.setVfo("vfo_a"); break
        case "vfob": radio.setVfo("vfo_b"); break
        case "split":
        case "rit":
        case "xit": radio.setVfo(key, !vfo[key]); break
        case "autovfo": (radio.autoVfo || {}).state === "listening" ? radio.autoVfoCancel() : radio.autoVfoStart(); break
        case "autorit": radio.setAutoRit(!(radio.autoRit || {}).active); break
        }
    }

    // -- The groups of the two columns ---------------------------------------
    // Each group a Component, loaded per place (Loader in leftColumn and rightColumn),
    // so a group can stand in both columns (requested by the author, 17 Dec 2026).
    // The Loader is the parent of the group: it carries key and first.
    // Instrumente, Instrumente RX, Instrumente TX and Instrumente Status.
    Component {
        id: instrumentsGroup
        ColumnLayout {
            id: instrumentsBlock
            readonly property string key: parent ? parent.key : "instruments"
            readonly property bool first: parent ? parent.first : false
            // "", "Rx", "Tx" or "Status": suffix of the object names.
            readonly property string suffix: key.slice("instruments".length)
            readonly property string part: suffix === "" ? "all" : suffix.toLowerCase()
            readonly property string title: suffix === "" ? qsTr("Instrumente")
                                          : suffix === "Rx" ? qsTr("Instrumente RX")
                                          : suffix === "Tx" ? qsTr("Instrumente TX") : qsTr("Instrumente Status")
            objectName: "sidebarGroup_" + key
            spacing: 0
            // The header folds the instruments.
            GroupToggle {
                objectName: "groupInstruments" + instrumentsBlock.suffix
                title: instrumentsBlock.title
                // As high as the other headers (requested by the author, 11 Dec 2026).
                buttonHeight: window.buttonHeight
                open: sidebarGroups[instrumentsBlock.key]
                onOpenToggled: o => sidebarGroups[instrumentsBlock.key] = o
            }
            Instruments {
                visible: sidebarGroups[instrumentsBlock.key]
                Layout.fillWidth: true
                // First in its column: down to the top edge of the spectrum (row plus gap
                // of the strip); the header's extra height went upwards (columnTop).
                // Further down: 6 px below the header like the other groups.
                Layout.topMargin: instrumentsBlock.first ? window.instrumentsFirstTop : 6
                radio: window.radio
                part: instrumentsBlock.part
                namePrefix: instrumentsBlock.suffix === "" ? "" : "instruments" + instrumentsBlock.suffix + "_"
            }
        }
    }
    Component {
        id: bandModeGroup
        ColumnLayout {
            objectName: "sidebarGroup_bandMode"
            spacing: window.columnSpacing
            // Band and mode, below them one button height of spacing to the VFO block.
            // Side by side in two equally wide columns like VFO A / A = B, the
            // label above.
            GroupToggle {
                objectName: "groupBandMode"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: "Band/Mode"
                open: sidebarGroups.bandMode
                onOpenToggled: o => sidebarGroups.bandMode = o
            }
            GridLayout {
                objectName: "bandModeRow"
                visible: sidebarGroups.bandMode
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 6
                rowSpacing: 6 // all rows equally spaced, like Filter to Auto notch
                // Antenna selection above band and mode: ANT RX above Band,
                // ANT TX above Mode. Only with RX2 or TX2 (firmware 2r2t),
                // applies per band. The selection always follows the value like
                // CtlChoice (Binding instead of a plain binding, which the first choice broke).
                ComboBox {
                    id: rxAntennaChoice
                    objectName: "rxAntennaChoice"
                    popup.onClosed: focus = false // arrow keys tune again
                    Layout.row: 0
                    Layout.column: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property var keys: [1, 2]
                    visible: window.radio.rx.antenna !== undefined
                    model: ["ANT RX1", "ANT RX2"]
                    enabled: window.radio.connected && visible
                    onActivated: function (index) { window.radio.setRx("antenna", keys[index]) }
                    Binding on currentIndex {
                        value: rxAntennaChoice.keys.indexOf(Number(window.rxValue("antenna", 1)))
                        restoreMode: Binding.RestoreNone
                    }
                }
                ComboBox {
                    id: txAntennaChoice
                    objectName: "txAntennaChoice"
                    popup.onClosed: focus = false
                    Layout.row: 0
                    Layout.column: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property var keys: [1, 2]
                    readonly property var tx: window.radio.transmit
                    readonly property var s: tx ? tx.settings : ({})
                    visible: !window.receiveOnly && s.antenna !== undefined
                    model: ["ANT TX1", "ANT TX2"]
                    enabled: !!tx && tx.available && visible
                    onActivated: function (index) { tx.setTx("antenna", keys[index]) }
                    Binding on currentIndex {
                        value: txAntennaChoice.keys.indexOf(Number(txAntennaChoice.s.antenna === undefined ? 1 : txAntennaChoice.s.antenna))
                        restoreMode: Binding.RestoreNone
                    }
                }
                ComboBox {
                    id: bandChoice
                    objectName: "bandChoice"
                    // Release the focus after choosing, so that the arrow keys tune again
                    // (same as CtlChoice).
                    popup.onClosed: focus = false
                    Layout.row: 1
                    Layout.column: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property var list: Choices.bands(window.radio.band || {}, window.lastQo100Hz)
                    readonly property var options: list.map(b => [b.key, b.label])
                        .concat((window.radio.band || {}).band === "general" ? [["general", "---"]] : [])
                    model: options.map(o => "Band " + o[1])
                    currentIndex: options.findIndex(o => o[0] === (window.radio.band || {}).band)
                    enabled: window.vfoUsable
                    onActivated: function (index) {
                        const found = list.find(b => b.key === options[index][0])
                        if (found)
                            window.radio.setFrequency(found.start_hz)
                    }
                }
                ComboBox {
                    objectName: "modeChoice"
                    // Release the focus after choosing, so that the arrow keys tune again
                    // (same as CtlChoice).
                    popup.onClosed: focus = false
                    Layout.row: 1
                    Layout.column: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property var modes: window.shownModes
                    model: modes.map(m => "Mode " + m)
                    currentIndex: modes.indexOf(window.radio.mode)
                    enabled: window.radio.connected
                    onActivated: function (index) { window.radio.setMode(modes[index]) }
                }
                CtlCheck {
                    objectName: "followBandplan"
                    Layout.row: 2
                    Layout.column: 0
                    Layout.columnSpan: 2
                    label: "Mode Follow Bandplan"
                    labelWidth: labelImplicitWidth
                    value: window.radio.followBandplan
                    onToggled: on => window.radio.followBandplan = on
                    HoverHandler { id: followBandplanHover }
                    ToolTip.visible: followBandplanHover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Stellt die Betriebsart nach dem Bandplan ein, wenn der VFO in einen anderen Abschnitt kommt: auf QO-100, 2 m, 70 cm, 23 cm und 13 cm. Wo der Plan mehrere Betriebsarten erlaubt, bleibt Ihre Wahl. Von Hand gewählt, gilt eine Betriebsart bis zum nächsten Abschnitt.")
                }
            }
        }
    }
    Component {
        id: receiveGroup
        ColumnLayout {
            objectName: "sidebarGroup_receive"
            spacing: window.columnSpacing
            GroupToggle {
                objectName: "groupReceive"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: qsTr("Empfang")
                open: sidebarGroups.receive
                onOpenToggled: o => sidebarGroups.receive = o
            }
            // Filter, NR, Auto notch and AGC: own grid, so that the group
            // "Empfang" folds them.
            GridLayout {
                objectName: "receiveRow"
                visible: sidebarGroups.receive
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 6
                rowSpacing: 6
                // Below them Filter and NR, in addition to the Receive tab;
                // both places show the same value.
                ComboBox {
                    objectName: "filterChoice"
                    // Release the focus after choosing, so that the arrow keys tune again
                    // (same as CtlChoice).
                    popup.onClosed: focus = false
                    Layout.row: 0
                    Layout.column: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property var keys: ["fil0", "fil1", "fil2", "fil3"]
                    model: ["Filter FIL 0", "Filter FIL 1", "Filter FIL 2", "Filter FIL 3"]
                    currentIndex: keys.indexOf(window.rxValue("filter", ""))
                    enabled: window.radio.connected && window.radio.rx.filter !== undefined
                    onActivated: function (index) { window.radio.setRx("filter", keys[index]) }
                }
                ComboBox {
                    objectName: "nrChoice"
                    // Release the focus after choosing, so that the arrow keys tune again
                    // (same as CtlChoice).
                    popup.onClosed: focus = false
                    Layout.row: 0
                    Layout.column: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property var keys: ["off", "omlsa"]
                    model: ["NR Off", "NR OM-LSA"]
                    currentIndex: keys.indexOf(window.rxValue("nr_mode", ""))
                    enabled: window.radio.connected && window.radio.rx.nr_mode !== undefined
                    onActivated: function (index) { window.radio.setRx("nr_mode", keys[index]) }
                }
                // Below Filter the Auto-Notch as a button, AGC next to it. Not a
                // toggle button: the blue frame shows the state.
                Button {
                    id: autoNotchButton
                    objectName: "autoNotchButton"
                    visible: !window.web
                    readonly property bool on: !!window.rxValue("auto_notch", false)
                    Layout.row: 1
                    Layout.column: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    // Spacing comes from rowSpacing
                    text: "Auto notch"
                    enabled: window.radio.connected && window.radio.rx.auto_notch !== undefined
                    // On: the blue frame of a selected button (K3), not checkable.
                    checked: on
                    highlighted: on
                    onClicked: window.radio.setRx("auto_notch", !on)
                }
                ComboBox {
                    objectName: "agcChoice"
                    visible: !window.web
                    // Release the focus after choosing, so that the arrow keys tune again
                    // (same as CtlChoice).
                    popup.onClosed: focus = false
                    Layout.row: 1
                    Layout.column: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    // Spacing comes from rowSpacing
                    readonly property var keys: ["off", "slow", "fast"]
                    model: ["Off", "Slow", "Fast"]
                    displayText: "HW AGC " + currentText
                    currentIndex: keys.indexOf(window.rxValue("agc", ""))
                    enabled: window.radio.connected && window.radio.rx.agc !== undefined
                    onActivated: function (index) { window.radio.setRx("agc", keys[index]) }
                }
            }
            // Squelch below Auto-Notch and AGC: the selection
            // SQL-Aus/SQL-Pegel/SQL-Pegel&Voice (off/level/level & voice) as wide
            // as VFO A (Voice only works together with the level), the threshold to
            // its right without a label. The blue frame shows whether it is
            // on. The threshold applies in both kinds (dsp/channel.cpp: level AND
            // speech); with Voice, 0 % means: only the speech detection decides.
            // No "Squelch" label: the values say "SQL-".
            GridLayout {
                objectName: "squelchRow"
                visible: sidebarGroups.receive
                Layout.fillWidth: true; Layout.topMargin: -4 // the column has 10, here 6 like Band/Filter/Auto notch
                columns: 2
                columnSpacing: 6
                ComboBox {
                    id: squelchChoice
                    objectName: "squelchChoice"
                    // Release the focus after choosing, so that the arrow keys tune again
                    // (same as CtlChoice).
                    popup.onClosed: focus = false
                    // As wide as the VFO A button: half a row
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    readonly property bool on: !!window.rxValue("squelch_on", false)
                    readonly property var modes: ["level", "voice"]
                    model: ["SQL-Off", "SQL-Level", "SQL-Level&Voice"]
                    // Like the Fusion style's row, only with "&" as a character: MenuItem
                    // otherwise reads it as a shortcut and shows "SQL-Pegel_Voice".
                    delegate: MenuItem {
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        text: String(modelData).replace(/&/g, "&&")
                        font.weight: squelchChoice.currentIndex === index ? Font.DemiBold : Font.Normal
                        highlighted: squelchChoice.highlightedIndex === index
                        hoverEnabled: squelchChoice.hoverEnabled
                    }
                    currentIndex: !on ? 0 : Math.max(0, modes.indexOf(window.rxValue("squelch_mode", "level"))) + 1
                    enabled: window.radio.connected && window.radio.rx.squelch_on !== undefined
                    // On: the blue frame (K3). Fusion's ComboBox knows no highlighted of
                    // its own, its ButtonPanel takes it from the focus; here also from on.
                    Binding {
                        target: squelchChoice.background
                        property: "highlighted"
                        value: squelchChoice.on || squelchChoice.visualFocus
                    }
                    onActivated: function (index) {
                        if (index === 0) {
                            window.radio.setRx("squelch_on", false)
                            return
                        }
                        if (window.radio.rx.squelch_mode !== undefined)
                            window.radio.setRx("squelch_mode", modes[index - 1])
                        window.radio.setRx("squelch_on", true)
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("SQL-Pegel: Signal über Schwelle. SQL-Pegel&Voice: Signal über Schwelle und Sprache erkannt (Träger/Rauschen stumm). 0 % = nur Sprache")
                }
                CtlSlider {
                    objectName: "squelchThreshold"
                    // To the right of the selection, without a label
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    label: ""
                    sliderWidth: 60; valueWidth: 40
                    stretch: true; valueAlign: Text.AlignRight
                    from: 0; to: 100; unit: "%"
                    value: window.rxValue("squelch", 0)
                    available: window.radio.connected && window.radio.rx.squelch !== undefined
                    onMoved: v => window.radio.setRx("squelch", Math.round(v))
                }
            }
        }
    }
    Component {
        id: vfoGroup
        ColumnLayout {
            objectName: "sidebarGroup_vfo"
            spacing: window.columnSpacing
            GroupToggle {
                objectName: "groupVfo"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: "VFO"
                open: sidebarGroups.vfo
                onOpenToggled: o => sidebarGroups.vfo = o
            }
            VfoBlock {
                id: vfoBlock
                visible: sidebarGroups.vfo
                Layout.fillWidth: true
                radio: window.radio
                autoVfoText: window.autoVfoText()
            }
        }
    }
    Component {
        id: audioGroup
        ColumnLayout {
            objectName: "sidebarGroup_audio"
            spacing: window.columnSpacing
            // Switch AF set, above AF and MIC: the devices of the sets are
            // under Settings > Audio. The selected set is highlighted like
            // VFO A; not checkable, so that a second click on the active set
            // does not deselect anything.
            GroupToggle {
                objectName: "groupAudio"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: "Audio"
                open: sidebarGroups.audio
                onOpenToggled: o => sidebarGroups.audio = o
            }
            GridLayout {
                objectName: "afSetRow"
                visible: sidebarGroups.audio
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 6
                Repeater {
                    model: [1, 2]
                    delegate: Button {
                        required property int modelData
                        objectName: "afSet" + modelData + "Button"
                        text: "AF-Set " + modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1 // both the same width
                        checked: window.radio.afSet === modelData
                        highlighted: checked
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        readonly property string speaker: window.radio["outputDevice" + modelData] || qsTr("Standard (System)")
                        ToolTip.text: window.receiveOnly ? qsTr("Lautsprecher: %1").arg(speaker)
                            : qsTr("Lautsprecher: %1\nMikrofon: %2").arg(speaker)
                              .arg(window.radio["inputDevice" + modelData] || qsTr("Standard (System)"))
                        onClicked: window.radio.afSet = modelData
                    }
                }
            }
            // The items of the Audio tab, stacked above RX/TX.
            // The volume directly above AF Mute and Mic-Mute.
            CtlSlider {
                objectName: "afGain"
                visible: sidebarGroups.audio
                Layout.fillWidth: true
                // "AF" in all languages; the slider starts like the one of RIT and XIT:
                // button 56 px + 6 px spacing.
                label: "AF"
                // Value as wide as for RIT and XIT: the sliders end flush.
                labelWidth: 56; sliderWidth: 100; valueWidth: window.offsetValueWidth
                // Value right-aligned as for RIT and XIT.
                stretch: true; valueAlign: Text.AlignRight
                // 100 % in USB-D, LSB-D, CW-D and CW-R-D (the rig reports it).
                from: 0; to: window.rxValue("af_gain_max", 200); unit: "%"
                value: window.rxValue("af_gain", 100)
                available: window.radio.connected && window.radio.rx.af_gain !== undefined
                onMoved: v => window.radio.setRx("af_gain", Math.round(v))
            }
            // The microphone gain from the Audio area a second time, directly
            // reachable like AF. It belongs to the selected AF set and switches
            // with it; "MIC" in all languages.
            CtlSlider {
                objectName: "micGain"
                visible: sidebarGroups.audio && !window.receiveOnly
                Layout.fillWidth: true
                label: "MIC"
                labelWidth: 56; sliderWidth: 100; valueWidth: window.offsetValueWidth
                stretch: true; valueAlign: Text.AlignRight
                from: -20; to: 30; stepSize: 1; unit: " dB"
                value: window.radio.transmit.micGainDb
                // No effect in the data modes (DESIGN.md 6.6).
                available: !window.radio.dataAudio
                opacity: available ? 1.0 : 0.55
                onMoved: v => window.radio.transmit.micGainDb = Math.round(v)
            }
            // Mute as buttons side by side, half as wide as VFO A and
            // A = B; pressed = muted.
            GridLayout {
            objectName: "muteRow"
            visible: sidebarGroups.audio
            columns: 2
            columnSpacing: 6; rowSpacing: 6 // like the buttons above
            Button {
                id: afMuteButton
                objectName: "afMuteButton"
                // In the data modes (USB-D, LSB-D, CW-D, CW-R-D) the program always
                // gets the receive audio, AF Mute has no effect there - the button is
                // then disabled and shows nothing (otherwise it latched).
                readonly property bool dataMode: !!window.radio.dataAudio
                readonly property bool muted: !dataMode && !!window.rxValue("af_mute", false)
                Layout.fillWidth: true
                text: "AF Mute"
                // Not a toggle button: the blue frame shows the actual state.
                enabled: window.radio.connected && window.radio.rx.af_mute !== undefined && !dataMode
                opacity: dataMode ? 0.55 : 1.0
                ToolTip.visible: hovered && dataMode
                ToolTip.delay: 300
                ToolTip.text: qsTr("Datenmodi: AF Mute wirkungslos")
                checked: muted
                highlighted: muted
                onClicked: window.radio.setRx("af_mute", !muted)
            }
            // Mic-Mute: microphone or TX audio muted.
            Button {
                id: micMuteButton
                objectName: "micMuteButton"
                visible: !window.receiveOnly
                readonly property var tx: window.radio.transmit
                readonly property bool muted: !!tx && tx.micMuted
                Layout.fillWidth: true
                text: "Mic Mute"
                enabled: !window.radio.dataAudio
                opacity: enabled ? 1.0 : 0.55
                // Not a toggle button: the blue frame shows the actual state.
                checked: muted
                highlighted: muted
                onClicked: tx.micMuted = !muted
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Mikro stumm (VOX tastet nicht)")
            }
            }
        }
    }
    Component {
        id: transmitGroup
        ColumnLayout {
            objectName: "sidebarGroup_transmit"
            spacing: window.columnSpacing
            GroupToggle {
                objectName: "groupTransmit"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: "Transmit"
                open: sidebarGroups.transmit
                onOpenToggled: o => sidebarGroups.transmit = o
            }
            // Transmit power, until 11 Dec 2026 the first row of the Transmit area
            // (requested by the author). "PWR" in all languages, like AF and MIC.
            // In dBm, linear in dB between power_min_dbm (0 %) and the maximum
            // power (100 %) as in the rig; without a scale (no transmit) percent.
            // The maximum power itself is set in Settings > Radio.
            CtlSlider {
                id: rfPowerSlider
                objectName: "rfPowerSlider"
                visible: sidebarGroups.transmit
                Layout.fillWidth: true
                readonly property var tx: window.radio.transmit
                readonly property var settings: tx ? tx.settings : ({})
                label: "PWR"
                // A dBm value needs more room than "+2500 Hz".
                labelWidth: 56; sliderWidth: 100
                valueWidth: Math.max(window.offsetValueWidth, Math.ceil(powerMetrics.advanceWidth("-40.0 dBm")) + 2)
                stretch: true; valueAlign: Text.AlignRight
                from: 0; to: 100; unit: "%"
                property var meter: tx ? tx.meter : undefined
                valueText: meter && meter.power_min_dbm !== undefined && meter.power_max_dbm !== undefined
                           ? (v => Theme.num(meter.power_min_dbm + (meter.power_max_dbm - meter.power_min_dbm) * v / 100, 1)
                                       + " dBm")
                           : null
                value: settings.rf_power !== undefined ? settings.rf_power : 100
                available: !!tx && tx.available && settings.rf_power !== undefined
                onMoved: v => tx.setTx("rf_power", Math.round(v))
                FontMetrics { id: powerMetrics }
            }
            // No note on the maximum power below PWR (12 Dec 2026, requested by
            // the author): the slider at 100 % shows it in dBm already; whether a
            // new value waits for the next connection says Settings > Radio.
            // VOX and Roger-Peep on/off; threshold, delay and anti-VOX are in
            // the Audio area. Own grid, so that the group "Transmit" folds it.
            GridLayout {
            objectName: "voxRow"
            enabled: !window.radio.dataAudio // no effect in the data modes (DESIGN.md 6.6)
            opacity: enabled ? 1.0 : 0.55
            visible: sidebarGroups.transmit
            // 6 px below PWR, like the button rows.
            Layout.topMargin: -4
            columns: 2
            columnSpacing: 6; rowSpacing: 6
            Button {
                id: voxButton
                objectName: "voxButton"
                readonly property var tx: window.radio.transmit
                readonly property bool on: !!tx && tx.vox
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: "VOX"
                // Not a toggle button: the blue frame shows the actual state.
                enabled: !!tx && tx.available
                checked: on
                highlighted: on
                onClicked: tx.vox = !on
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("VOX an/aus (Einstellungen unter Audio)")
            }
            Button {
                id: rogerButton
                objectName: "rogerButton"
                readonly property var tx: window.radio.transmit
                readonly property var peep: tx ? tx.settings.roger_peep : undefined
                readonly property bool on: peep !== undefined && peep !== "off"
                // The most recently chosen kind (under Transmit), otherwise Quindar.
                property string lastPeep: "quindar"
                // Check the value itself, not on: on is still the old state here,
                // and lastPeep would remember "off" when switching off.
                onPeepChanged: if (peep !== undefined && peep !== "off") lastPeep = peep
                // The kind this button switches: the one set, otherwise the one chosen last.
                readonly property bool cwId: (on ? peep : lastPeep) === "cw_id"
                readonly property bool hasCallsign: !!tx && String(tx.settings.cw_id_text || "") !== ""
                // Both columns equally wide, whatever the text: the label changes
                // between "Roger beep" and "CW ID" and must not move VOX.
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                // Names the kind, like the buttons under Audio (author, 19 Dec 2026).
                text: cwId ? "CW ID" : "Roger beep"
                // Not a toggle button: the blue frame shows the actual state.
                // Disabled with VOX: then there is no Roger-Peep; CW ID also without a callsign.
                enabled: !!tx && tx.available && peep !== undefined && !tx.vox && (!cwId || on || hasCallsign)
                checked: on
                highlighted: on
                onClicked: tx.setTx("roger_peep", on ? "off" : lastPeep)
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: cwId ? (tx && tx.vox ? qsTr("Keine CW-ID mit VOX")
                                      : !hasCallsign && !on ? qsTr("Keine CW-ID ohne Rufzeichen (Einstellungen > Radio)")
                                      : qsTr("CW-ID an/aus (eigenes Rufzeichen in Morse nach Loslassen der PTT, USB/LSB)"))
                                   : tx && tx.vox ? qsTr("Kein Roger-Peep bei VOX")
                                   : qsTr("Roger-Peep: kurzer Ton beim PTT-Loslassen (USB/LSB)")
            }
            }
            Item { visible: sidebarGroups.transmit; implicitHeight: window.halfGap }
            // Switching between receive and transmit. Disabled with --no-tx.
            Button {
                id: rxTxButton
                visible: sidebarGroups.transmit
                objectName: "rxTxButton"
                readonly property var tx: window.radio.transmit
                Layout.fillWidth: true
                // PTT: red background while transmitting. The time left stands
                // in the instruments (PTT timer). After release it names the
                // roger peep or CW-ID that still transmits (author, 19 Dec 2026).
                text: tx.pttTail === "cw_id" ? "PTT CW-ID"
                      : tx.pttTail === "roger" ? "PTT Roger-Peep" : "PTT"
                font.bold: true
                checkable: true
                checked: tx.ptt
                enabled: tx.available
                // Red also while QTOC or a test signal keys the rig.
                palette.button: tx.onAir ? Theme.tx : Theme.button
                palette.buttonText: tx.onAir ? "white" : Theme.text
                onClicked: tx.setPtt(!tx.ptt)
                // Above the style's background (z -1), below the text: otherwise
                // Fusion draws a pressed button in its own colour.
                Rectangle {
                    objectName: "pttLit"
                    anchors.fill: parent
                    z: -0.5
                    radius: 2
                    visible: rxTxButton.tx.onAir
                    color: Theme.tx
                }
                ToolTip.visible: hovered
                ToolTip.text: tx.available ? qsTr("PTT (^)")
                                           : window.radio.activeRadio.receiver ? qsTr("Senden gesperrt: Das Radio ist ein Empfänger.")
                                           : qsTr("TX gesperrt (--no-tx)")
            }
        }
    }
    // Clock: date and time, HH:MM (requested by the author, 13 Dec 2026). Since
    // 18 Dec 2026 two groups, "Clock Local" and "Clock UTC", instead of one with a
    // zone setting under Darstellung; both may stand at once.
    Component {
        id: clockGroup
        ColumnLayout {
            id: clockBlock
            readonly property string key: parent ? parent.key : "clockUtc"
            readonly property bool local: key === "clockLocal"
            objectName: "sidebarGroup_" + key
            spacing: window.columnSpacing
            GroupToggle {
                objectName: clockBlock.local ? "groupClockLocal" : "groupClockUtc"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: clockBlock.local ? "Clock Local" : "Clock UTC"
                open: sidebarGroups[clockBlock.key]
                onOpenToggled: o => sidebarGroups[clockBlock.key] = o
            }
            ClockDisplay {
                objectName: clockBlock.local ? "clockDisplayLocal" : "clockDisplayUtc"
                visible: sidebarGroups[clockBlock.key]
                Layout.fillWidth: true
                zone: clockBlock.local ? "local" : "utc"
            }
        }
    }
    // Rufzeichen: the callsign of the station like the time of the clock (requested
    // by the author, 17 Dec 2026).
    Component {
        id: callsignGroup
        ColumnLayout {
            objectName: "sidebarGroup_callsign"
            spacing: window.columnSpacing
            GroupToggle {
                objectName: "groupCallsign"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: qsTr("Rufzeichen")
                open: sidebarGroups.callsign
                onOpenToggled: o => sidebarGroups.callsign = o
            }
            CallsignDisplay {
                objectName: "callsignDisplay"
                visible: sidebarGroups.callsign
                Layout.fillWidth: true
                callsign: window.radio.txCallsign
            }
        }
    }
    // GPO: the buttons for the USB relays (requested by the author, 26 Dec 2026).
    Component {
        id: gpoGroup
        ColumnLayout {
            objectName: "sidebarGroup_gpo"
            spacing: window.columnSpacing
            GroupToggle {
                objectName: "groupGpo"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: "GPO"
                open: sidebarGroups.gpo
                onOpenToggled: o => sidebarGroups.gpo = o
            }
            GpoButtons {
                objectName: "gpoButtons"
                visible: sidebarGroups.gpo
                Layout.fillWidth: true
                radio: window.radio
            }
        }
    }
    // Areas and tabs as buttons: one click expands, a second one collapses. Two
    // groups like the two button bars of layout 2 (requested by the author, 12 Dec
    // 2026): Panel-Reihe 1 the displays, Panel-Reihe 2 the controls. Layout 1 only;
    // in layout 2 the buttons are above the areas.
    Component {
        id: panelRowGroup
        ColumnLayout {
            id: panelGroup
            readonly property string key: parent ? parent.key : "panelRow1"
            objectName: "sidebarGroup_" + key
            spacing: window.columnSpacing
            GroupToggle {
                objectName: panelGroup.key === "panelRow1" ? "groupPanelRow1" : "groupPanelRow2"
                buttonHeight: window.buttonHeight
                // 6 px to its open group, like the button rows.
                Layout.bottomMargin: open ? -4 : 0
                title: panelGroup.key === "panelRow1" ? qsTr("Panel-Reihe 1") : qsTr("Panel-Reihe 2")
                open: sidebarGroups[panelGroup.key]
                onOpenToggled: o => sidebarGroups[panelGroup.key] = o
            }
            SectionButtonGrid {
                objectName: panelGroup.key
                visible: sidebarGroups[panelGroup.key]
                items: window.layout1PanelItems.filter(i => window.panelRow1Keys.includes(i.key)
                                                           === (panelGroup.key === "panelRow1"))
            }
        }
    }
    // Memory-Receiver: the one MemoryRxColumn moves into the place that holds it,
    // so its receivers and their state stay (only once in both columns).
    Component {
        id: memoryRxGroup
        Item {
            id: memoryRxSlot
            objectName: "sidebarGroup_memoryRx"
            implicitHeight: memoryRxColumn.implicitHeight
            Component.onCompleted: {
                memoryRxColumn.parent = memoryRxSlot
                memoryRxColumn.x = 0
                memoryRxColumn.y = 0
                memoryRxColumn.width = Qt.binding(() => memoryRxSlot.width)
            }
            // The Loader lets go of its item before destroying it later: take the
            // receivers back at once, so they never hang outside the window.
            function release() {
                if (memoryRxColumn.parent === memoryRxSlot)
                    memoryRxColumn.parent = groupParking
            }
            onParentChanged: if (!parent) release()
            Component.onDestruction: release()
        }
    }
    // A single memory receiver ("memoryRx1" … "memoryRx8", only in the area User-Btn,
    // requested by the author, 18 Dec 2026): a window of the one MemoryRxColumn,
    // which keeps storage, audio and the rig's auxiliary receiver. While it stands,
    // the column fetches the views even if its own group is folded or left out.
    Component {
        id: memoryRxSingleGroup
        MemoryRxWindow {
            readonly property string key: parent ? parent.key : "memoryRx1"
            objectName: "userGroup_" + key
            column: memoryRxColumn
            index: Math.max(0, Number(key.slice("memoryRx".length)) - 1)
            Component.onCompleted: memoryRxColumn.extraViews += 1
            Component.onDestruction: memoryRxColumn.extraViews -= 1
        }
    }
    function groupComponent(key) {
        if (receiveOnly && (key === "transmit" || key === "instrumentsTx"))
            return null
        if (web && (key.startsWith("memoryRx") || key === "instrumentsStatus"))
            return null
        if (key.startsWith("instruments"))
            return instrumentsGroup
        if (/^memoryRx[1-8]$/.test(key))
            return memoryRxSingleGroup
        switch (key) {
        case "bandMode": return bandModeGroup
        case "receive": return receiveGroup
        case "vfo": return vfoGroup
        case "audio": return audioGroup
        case "transmit": return transmitGroup
        case "clockLocal":
        case "clockUtc": return clockGroup
        case "callsign": return callsignGroup
        case "gpo": return gpoGroup
        case "panelRow1":
        case "panelRow2": return panelRowGroup
        case "memoryRx": return memoryRxGroup
        default: return null
        }
    }
    // Measures, and the memory receivers while no place holds them: never shown.
    Item {
        id: groupParking
        visible: false
        Button { id: buttonProbe }
        Label { id: headingProbe; text: qsTr("Instrumente"); font.bold: true }
        FontMetrics { id: offsetMetrics }
        MemoryRxColumn {
            id: memoryRxColumn
            radio: window.radio
            shown: window.web ? false
                 : window.memoryRxSide === "left" ? leftColumn.visible
                 : window.memoryRxSide === "right" ? uiState.sidebar : false
            onShowWanted: {
                if (window.memoryRxSide === "left")
                    leftColumnStore.shown = true
                else if (window.memoryRxSide === "right")
                    uiState.sidebar = true
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // The scrolling page; the memory column (MR1 … MR8) is its first column and
        // scrolls with it (requested by the author, 16 Dec 2026; before it stood beside
        // the page with a list of its own that scrolled).
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
        // Everything above the status bar scrolls like LogRunner's TRX window; the
        // waterfall display has a fixed height (Settings ▸ Display).
        ScrollView {
            id: lower
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            // Twice as wide as the style's default.
            ScrollBar.vertical: ScrollBar {
                id: verticalBar
                objectName: "verticalBar"
                parent: lower
                x: lower.width - width
                y: lower.topPadding
                height: lower.availableHeight
                active: lower.ScrollBar.horizontal.active
                // Visible as soon as the page does not fit into the window, not only
                // under the mouse.
                policy: size < 1.0 ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                Component.onCompleted: implicitWidth = 2 * implicitWidth
            }

            RowLayout {
                id: page
                // Margin left and right twice as wide as before (8 -> 16 px). On the right
                // the width of the scroll bar is always kept free: it lies above the
                // page and otherwise covered displays and buttons.
                // Always, not only when it is visible - this way nothing jumps when it appears.
                x: 8
                width: lower.availableWidth - 8 - verticalBar.width
                // 8 on either side of the vertical line before the sidebar, as far as
                // the horizontal lines are from the left edge of the window (12 Dec 2026).
                spacing: 8
            // The left column: seven places like the right one (Settings > Darstellung >
            // Bedienspalte > Reihenfolge linke Spalte, requested by the author, 17 Dec
            // 2026), by default the memory receivers (MR1 … MR8). It scrolls with the
            // page. Hidden while folded in or without a group.
            ColumnLayout {
                id: leftColumn
                objectName: "leftColumn"
                readonly property var order: Theme.sidebarLeftOrder.filter(key => window.groupComponent(key) !== null)
                visible: leftColumnStore.shown && order.length > 0
                Layout.alignment: Qt.AlignTop
                // Fixed: a column inherits "fills the width" from its children (as the
                // right one, see there).
                Layout.fillWidth: false
                Layout.preferredWidth: 280
                Layout.minimumWidth: 280
                Layout.maximumWidth: 280
                Layout.topMargin: window.columnTop(order)
                Layout.bottomMargin: 8
                spacing: 0
                Repeater {
                    model: leftColumn.order
                    delegate: Loader {
                        required property string modelData
                        required property int index
                        readonly property string key: modelData
                        readonly property bool first: index === 0
                        objectName: "leftPlace_" + key
                        Layout.fillWidth: true
                        Layout.topMargin: window.groupTop(leftColumn.order, key)
                        sourceComponent: window.groupComponent(key)
                    }
                }
            }
            // The line right of the column, like the one left of the sidebar (1 px
            // `border`), 8 on either side through the spacing of the page.
            Rectangle {
                objectName: "memoryRxLine"
                visible: leftColumn.visible
                Layout.fillHeight: true
                Layout.topMargin: 8
                Layout.bottomMargin: 8
                implicitWidth: 1
                color: Theme.border
            }
            ColumnLayout {
                id: lowerColumn
                Layout.fillWidth: true
                // Do not stretch to the height of the sidebar: the areas sit tightly
                // stacked and top-aligned.
                Layout.fillHeight: false
                Layout.preferredHeight: window.layout2 ? lower.availableHeight : -1
                Layout.alignment: Qt.AlignTop
                spacing: 0

                // -- Waterfall -----------------------------------------------------------
                Section {
                    id: waterfallSection
                    objectName: "waterfallSection"
                    Layout.fillWidth: true
                    title: qsTr("Wasserfall")
                    separator: false
                    // Without a collapse toggle: the waterfall is always there.
                    showHeader: false
                    open: true

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        SpotStrip {
                            id: spotStrip
                            Layout.fillWidth: true
                            rightReserve: sidebarToggle.width + 4
                            rightReserveHeight: sidebarToggle.anchors.bottomMargin + sidebarToggle.height
                            leftReserve: memoryRxToggle.visible ? memoryRxToggle.width + 4 : 0
                            leftReserveHeight: memoryRxToggle.visible ? memoryRxToggle.anchors.bottomMargin
                                                                        + memoryRxToggle.height : 0
                            // At least 8 above the button as well, the distance of the window edge.
                            minimumHeight: 8 + sidebarToggle.implicitHeight + sidebarToggle.anchors.bottomMargin
                            // Folds the right column in and out (requested by the author,
                            // 13 Dec 2026): ">" while it is folded away, "<" while it is shown.
                            // At the right above the band scope, in the strip.
                            // A normal button like those of the column (requested by the author,
                            // 13 Dec 2026, chosen from four widths: 1/8 of the column = 31 px),
                            // always whole: with one row of spots the strip grows to fit it.
                            // Folds the left column (the memory receivers MR1 … MR8)
                            // in and out (requested by the author, 16 Dec 2026): the mirror
                            // image of sidebarToggle, at the left above the band scope. "<"
                            // while the column is shown, ">" while it is folded away.
                            Button {
                                id: memoryRxToggle
                                objectName: "memoryRxToggle"
                                anchors.left: parent.left
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 8
                                width: 31
                                height: implicitHeight
                                padding: 0
                                leftPadding: 0
                                rightPadding: 0
                                // Only while the left column has a group.
                                visible: leftColumn.order.length > 0
                                text: leftColumnStore.shown ? "<" : ">"
                                focusPolicy: Qt.NoFocus // arrow keys keep tuning
                                onClicked: leftColumnStore.shown = !leftColumnStore.shown
                                ToolTip.visible: hovered
                                ToolTip.text: leftColumnStore.shown ? qsTr("Linke Spalte einklappen")
                                                                    : qsTr("Linke Spalte ausklappen")
                            }
                            Button {
                                id: sidebarToggle
                                objectName: "sidebarToggle"
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                // 8 px above the band scope, with any number of spot rows; at
                                // least 8 below the top edge of the window (minimumHeight).
                                anchors.bottomMargin: 8
                                // Folded and shown: its right edge on the right edge of the band
                                // scope, which is the right end of the strip (same column, same width).
                                width: 31
                                height: implicitHeight
                                padding: 0
                                leftPadding: 0
                                rightPadding: 0
                                text: uiState.sidebar ? "<" : ">"
                                focusPolicy: Qt.NoFocus // arrow keys keep tuning
                                onClicked: uiState.sidebar = !uiState.sidebar
                                ToolTip.visible: hovered
                                ToolTip.text: uiState.sidebar ? qsTr("Bedienspalte einklappen")
                                                              : qsTr("Bedienspalte ausklappen")
                            }
                            rows: Theme.store.spotRows
                            lowHz: waterfall.lowHz
                            highHz: waterfall.highHz
                            spots: (window.radio.multimedia || {}).spots || []
                            memories: window.memorySlots
                            // The special frequencies ticked in the settings, on whatever band
                            // they lie. A click tunes there and sets mode, filter and NR of the row.
                            // Plus the callsigns QTOC-Decode read in the last 5 s, on the
                            // dial frequency of the station (not the signal centre).
                            marks: Theme.specialFrequencies.map((f, i) => ({
                                        key: "special:" + i,
                                        text: f.flag, hz: f.hz, shown: f.shown && f.flag !== "" && f.hz > 0,
                                        tip: Theme.num(f.hz / 1e6, f.hz % 1000 ? 6 : 3) + " MHz  "
                                             + [f.mode, f.filter.toUpperCase().replace("FIL", "FIL "),
                                                f.nr === "" ? "" : f.nr === "off" ? "NR Off" : "NR OM-LSA",
                                                f.description].filter(t => t !== "").join("  ") }))
                                    .filter(m => m.shown)
                                    .concat((window.radio.qtocHeard || []).map(h => ({
                                        key: "qtoc:" + h.callsign, text: h.callsign, hz: h.dial_hz,
                                        tip: qsTr("%1 · QTOC  %2 MHz, C/N0 %3 dBHz").arg(h.callsign)
                                             .arg(Theme.num(h.dial_hz / 1e6, 6)).arg(Theme.num(h.cn0_db_hz, 0)) })))
                                    // The callsigns RADE V2 received in the last 30 s, on the dial
                                    // frequency of the station, like QTOC.
                                    .concat(((window.radio.rade || {}).recent || []).map(h => ({
                                        key: "rade:" + h.callsign, text: h.callsign, hz: h.dial_hz,
                                        tip: qsTr("%1 · FreeDV  %2 MHz").arg(h.callsign).arg(Theme.num(h.dial_hz / 1e6, 6)) })))
                            // The reporter's stations, without the own one.
                            stations: window.radio.reporter.labels
                                      ? window.radio.reporter.stations.filter(s => s.call !== reporterWindow.ownCall) : []
                            stationsTip: list => window.stationsTip(list)
                            onStationChosen: station => window.tuneToStation(station)
                            onTune: hz => window.radio.setFrequency(hz)
                            onMarkChosen: (key, hz) => {
                                if (key.startsWith("special:"))
                                    window.recallMark(Theme.specialFrequencies[Number(key.slice(8))])
                                else // A QTOC or RADE callsign sits on the dial frequency of that station.
                                    window.radio.setFrequency(hz)
                            }
                        }
                        Waterfall {
                            id: waterfall
                            objectName: "waterfall"
                            Layout.fillWidth: true
                            smoothing: Theme.smoothing; colors: Theme.scopeColors
                            autoLevels: Theme.store.waterfallLevels !== "fixed"
                            // Speed only for the waterfall: rows per frame (the rig stays at "medium").
                            rowsPerSweep: ({ fast: 2, mid: 1, slow: 0.5 })[window.scopeValue("scope_speed", "mid")] || 1
                            Layout.preferredHeight: Theme.store.scopeHeight
                            radio: window.radio
                            vfoHz: window.radio.frequencyHz
                            mode: window.radio.mode
                            spectrumFraction: uiState.split
                            // The instruments in the top right corner of the spectrum while the
                            // right column is folded away: the RX group while receiving, the TX
                            // group while transmitting, no Status; the same rows as under
                            // Instrumente, so they follow Pegelanzeigen, inertia and group names.
                            // On the right, the side where the column has them; 8 from the right
                            // edge and below the frequency numbers (top + 12).
                            Rectangle {
                                id: scopeInstrumentsBox
                                objectName: "scopeInstrumentsBox"
                                visible: !uiState.sidebar
                                x: parent.width - width - 8
                                y: 18
                                z: 2
                                width: 240
                                height: scopeInstruments.implicitHeight + 2 * 6
                                // Background 25 % transparent (opacity.scopeInstruments): only
                                // the fill, the rows, the labels and the border stay opaque.
                                // Dark in both themes, like the band scope under it.
                                readonly property color surface: Theme.onScope.pane
                                color: Qt.rgba(surface.r, surface.g, surface.b, 0.75)
                                border.color: Theme.onScope.border
                                radius: 2
                                Instruments {
                                    id: scopeInstruments
                                    namePrefix: "scope_"
                                    overlay: true
                                    radio: window.radio
                                    x: 6
                                    y: 6
                                    width: parent.width - 2 * 6
                                }
                            }
                            // Fine tuning: the IF around the VFO in the top left corner, level with
                            // and as high as the instruments box, while tuning with a step of
                            // 100 Hz and below, whatever tunes (Radio::fineTuning); gone 10 s
                            // after the last step.
                            FineTuneView {
                                id: fineTuneView
                                radio: window.radio
                                allowed: Theme.store.fineTuneShown
                                boxHeight: scopeInstrumentsBox.height
                                hamdrmOpen: window.panelShown("hamdrmPanel")
                                altOpen: window.panelShown("altPanel")
                                Connections {
                                    target: window.radio
                                    function onFineTuning() { fineTuneView.touch() }
                                }
                                Connections {
                                    target: Theme
                                    function onFineTunePreview() { fineTuneView.preview() }
                                }
                            }
                            // VFO letter and, in split, the TX line of the other VFO, as in LogRunner.
                            readonly property var vfoState: window.radio.vfo || ({})
                            vfoName: vfoState.vfo ? String(vfoState.vfo).toUpperCase() : ""
                            splitHz: vfoState.split && !window.receiveOnly ? (vfoState.vfo === "a" ? (vfoState.freq_b_hz || 0) : (vfoState.freq_a_hz || 0)) : 0
                            splitName: vfoState.vfo === "a" ? "B" : "A"
                            // The filter in CENT and in zoom (FIX x2 and up). At FIX 1x it is a
                            // few pixels wide, there the Detail view shows it. Not in WFM.
                            readonly property var rx: window.radio.rx || ({})
                            readonly property bool centred: window.scopeValue("scope_mode", "fixed") === "center"
                            readonly property bool showFilter: (zoomBar.visible || centred) && window.radio.mode !== "WFM"
                                                               && rx.filter_low !== undefined && rx.filter_high > rx.filter_low
                            passLowHz: showFilter ? rx.filter_low : 0
                            passHighHz: showFilter ? rx.filter_high : 0
                            // Absolute units only with an S9 reference: locked beacon, or a
                            // direct band from 144 MHz (S9 = -93 dBm per IARU Region 1).
                            unit: window.levelReference ? uiState.unit : ""
                            peakLabel: uiState.peakLabel
                            holdMs: uiState.maxHold
                            holdSmoothed: uiState.maxHoldSmoothed
                            // Ref. level and range determine the scale of the levels.
                            // While the S9 line is dragged the line stays: it is cleared once,
                            // after letting go, not with every step.
                            holdScale: s9Grab.active ? s9Grab.frozenScale
                                                     : window.scopeValue("scope_ref", 0) + "/" + window.scopeValue("scope_range", 60)

                            // Dragging the S9 line (DESIGN.md 6.3): without Shift the bottom
                            // edge stays and the scale spreads, with Shift it only moves.
                            // Computed from the values when grabbed, so the lagging image
                            // cannot feed back; to the rig at most every 80 ms.
                            QtObject {
                                id: s9Grab
                                objectName: "s9Grab"
                                property bool active: false
                                property bool swallow: false // this press grabbed the line: no tuning
                                property real below0: 0
                                property real ref0: 0
                                property real range0: 60
                                property real ref: 0
                                property real range: 60
                                property string frozenScale: ""
                                function begin() {
                                    below0 = waterfall.s9BelowDb()
                                    ref0 = window.scopeValue("scope_ref", 0)
                                    range0 = window.scopeValue("scope_range", 60)
                                    ref = ref0
                                    range = range0
                                    frozenScale = ref0 + "/" + range0
                                    active = true
                                }
                                function moveTo(y, shift) {
                                    const scale = waterfall.s9Drag(y, shift, below0, ref0, range0)
                                    ref = scale.ref
                                    range = scale.range
                                    if (!s9Send.running)
                                        s9Send.start()
                                }
                                function send() {
                                    if (ref !== window.scopeValue("scope_ref", 0))
                                        window.radio.setScope("scope_ref", ref)
                                    if (range !== window.scopeValue("scope_range", 60))
                                        window.radio.setScope("scope_range", range)
                                }
                                function finish() {
                                    s9Send.stop()
                                    if (ref !== ref0 || range !== range0)
                                        send()
                                    active = false
                                }
                            }
                            Timer {
                                id: s9Send
                                interval: 80
                                onTriggered: s9Grab.send()
                            }

                            // Not in CENT: there the image moves with the VFO.
                            VfoDrag {
                                id: vfoGrab
                                objectName: "vfoGrab"
                                radio: window.radio
                                usable: !waterfall.centred
                            }

                            MouseArea {
                                id: pointer
                                anchors.fill: parent
                                hoverEnabled: true
                                preventStealing: s9Grab.active || vfoGrab.held
                                // Grip of the S9 line: 4 px above and below, 8 px like the splitter.
                                function nearS9(y) {
                                    const line = waterfall.s9Y
                                    return !isNaN(line) && Math.abs(y - line) <= 4
                                }
                                readonly property bool overS9: containsMouse && nearS9(mouseY)
                                // Grip of the VFO line, 4 px on either side; the S9 line goes first.
                                function nearVfo(x) {
                                    const span = waterfall.highHz - waterfall.lowHz
                                    return vfoGrab.allowed && span > 0
                                           && Math.abs(x - (waterfall.vfoHz - waterfall.lowHz) / span * waterfall.width) <= 4
                                }
                                readonly property bool overVfo: containsMouse && !overS9 && nearVfo(mouseX)
                                cursorShape: vfoGrab.active ? Qt.SizeHorCursor
                                             : s9Grab.active || overS9 ? Qt.SizeVerCursor
                                             : overVfo ? Qt.SizeHorCursor : Qt.CrossCursor
                                // Snapped to the step under Darstellung, rounded to the
                                // nearer one; "Aus" tunes to the whole Hz as before.
                                function snapped(x) {
                                    const step = Math.max(1, Theme.store.pointerStep)
                                    return Math.round(waterfall.hzAt(x) / step) * step
                                }
                                onPressed: function (mouse) {
                                    s9Grab.swallow = mouse.button === Qt.LeftButton && nearS9(mouse.y)
                                    vfoGrab.swallow = false
                                    if (s9Grab.swallow)
                                        s9Grab.begin()
                                    else if (mouse.button === Qt.LeftButton && nearVfo(mouse.x))
                                        vfoGrab.begin(mouse.x, waterfall.lowHz, waterfall.highHz, waterfall.width)
                                }
                                onPositionChanged: function (mouse) {
                                    if (s9Grab.active)
                                        s9Grab.moveTo(mouse.y, (mouse.modifiers & Qt.ShiftModifier) !== 0)
                                    else if (vfoGrab.held)
                                        vfoGrab.moveTo(mouse.x)
                                }
                                onReleased: {
                                    if (s9Grab.active)
                                        s9Grab.finish()
                                    if (vfoGrab.held)
                                        vfoGrab.finish()
                                }
                                onCanceled: {
                                    if (s9Grab.active)
                                        s9Grab.finish()
                                    vfoGrab.cancel()
                                }
                                onClicked: function (mouse) {
                                    if (s9Grab.swallow || vfoGrab.swallow)
                                        return
                                    const hz = snapped(mouse.x)
                                    if (hz > 0)
                                        window.radio.setFrequency(hz)
                                }
                                // Double-click on the S9 line: back to 0 dB and 60 dB as from the factory.
                                onDoubleClicked: function (mouse) {
                                    if (!nearS9(mouse.y)) {
                                        // The second click of a quick pair still tunes, as before.
                                        const hz = snapped(mouse.x)
                                        if (hz > 0)
                                            window.radio.setFrequency(hz)
                                        return
                                    }
                                    s9Grab.active = false
                                    s9Send.stop()
                                    window.radio.setScope("scope_ref", 0)
                                    window.radio.setScope("scope_range", 60)
                                }
                                // Mouse wheel and Magic Mouse in whole notches (StepWheel).
                                // With a step of 100 Hz and below the fine tuning view opens
                                // (Radio::fineTuning).
                                StepWheel {
                                    onSteps: count => window.radio.tuneSteps(count)
                                }
                                // The frequency under the pointer, the one a click tunes to;
                                // beside the pointer, above it (below at the top edge), so it
                                // never sits under it. Can be switched off under Darstellung.
                                // Over the S9 line it says what dragging does, while dragging
                                // it shows the new ref. level and range.
                                ToolTip {
                                    objectName: "pointerFrequency"
                                    readonly property real hz: vfoGrab.active ? vfoGrab.hz
                                                              : pointer.containsMouse ? pointer.snapped(pointer.mouseX) : 0
                                    readonly property bool aboutS9: s9Grab.active || (!vfoGrab.active && pointer.overS9)
                                    visible: aboutS9 || vfoGrab.active || (Theme.store.pointerStep > 0 && pointer.containsMouse && hz > 0)
                                    x: Math.max(0, Math.min(pointer.mouseX + 14, pointer.width - width))
                                    y: pointer.mouseY - height - 6 >= 0 ? pointer.mouseY - height - 6 : pointer.mouseY + 20
                                    text: s9Grab.active
                                          ? qsTr("Ref.-Pegel %1 dB, Umfang %2 dB")
                                                .arg((s9Grab.ref > 0 ? "+" : "") + Theme.num(s9Grab.ref, 1))
                                                .arg(Theme.num(s9Grab.range, 0))
                                          : aboutS9 ? qsTr("S9 ziehen: spreizen, mit Umschalt verschieben, Doppelklick: zurück")
                                                    : window.khz(hz) + " kHz"
                                }
                            }
                            // Divider between spectrum and waterfall, like the detail view: 15 to 85 %.
                            SplitHandle {
                                objectName: "scopeSplit"
                                fraction: uiState.split
                                minimum: 0.15
                                maximum: 0.85
                                standard: 0.38
                                onMoved: f => uiState.split = f
                            }
                            // Band plan strip at the bottom edge: QO-100 and the direct bands
                            // 2 m to 13 cm (core/bandplan.cpp).
                            Item {
                                id: bandplanStripItem
                                objectName: "bandplanStrip"
                                readonly property var plan: window.radio.bandPlan((window.radio.band || {}).band || "")
                                visible: plan.length > 0 && waterfall.highHz > waterfall.lowHz
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 14
                                Repeater {
                                    model: bandplanStripItem.plan
                                    delegate: Rectangle {
                                        objectName: "bandplanPiece"
                                        required property var modelData
                                        readonly property real span: waterfall.highHz - waterfall.lowHz
                                        readonly property real x0: Math.max(0, (modelData[0] - waterfall.lowHz) / span * waterfall.width)
                                        readonly property real x1: Math.min(waterfall.width, (modelData[1] - waterfall.lowHz) / span * waterfall.width)
                                        visible: x1 > x0
                                        x: x0
                                        width: x1 - x0
                                        height: 14
                                        border.color: Theme.border
                                        border.width: 0.5
                                        color: ({ cw: Theme.dark ? "#2c3b63" : "#dfe6fb",
                                                  digital: Theme.dark ? "#27493a" : "#e3f2e7",
                                                  phone: Theme.dark ? "#4a2f39" : "#fbe7ea",
                                                  beacon: Theme.dark ? "#4d4430" : "#e8dcc0",
                                                  fm: Theme.dark ? "#3d3157" : "#ece4f8",
                                                  sat: Theme.dark ? "#22474b" : "#dcf0f1",
                                                  other: Theme.dark ? "#383b40" : "#e6e7ea" })[modelData[2]]
                                        Text {
                                            anchors.centerIn: parent
                                            visible: parent.width > implicitWidth + 4
                                            text: parent.modelData[3]
                                            color: Theme.textSoft
                                            font.pixelSize: 9
                                        }
                                    }
                                }
                            }
                            // Memory markers: dashed from the label in the spot strip down to
                            // the top edge of the band map, at half the brightness of the marker
                            // colour. Also used for the FreeDV mark (good) and the DX spots
                            // (scaleText, because text is almost black in the light theme and
                            // would disappear on the waterfall).
                            Item {
                                id: memoryLines
                                objectName: "memoryLines"
                                anchors.fill: parent
                                readonly property real bottomY: (bandplanStripItem.visible ? height - bandplanStripItem.height : height)
                                                               - (zoomBar.visible ? zoomBar.height : 0)
                                function halfOf(c) { return Qt.rgba(c.r * 0.5, c.g * 0.5, c.b * 0.5, 1.0) }
                                readonly property color lineColor: halfOf(Theme.accent)
                                readonly property color markLineColor: halfOf(Theme.good)
                                readonly property color spotLineColor: halfOf(scaleText)
                                readonly property color scaleText: "#aab9d2" // token scaleText (display colour, without a Theme entry)
                                Repeater {
                                    model: spotStrip.entries
                                    delegate: Item {
                                        objectName: modelData.memory ? "memoryLine" : modelData.mark ? "markLine" : "spotLine"
                                        readonly property color lineColor: modelData.memory ? memoryLines.lineColor
                                            : modelData.mark ? memoryLines.markLineColor : memoryLines.spotLineColor
                                        required property var modelData
                                        // Bottom edge of the label, seen from the waterfall (negative = above).
                                        readonly property real labelBottom: (spotStrip.rows - modelData.row) * spotStrip.rowHeight - spotStrip.height
                                        x: Math.round(modelData.at)
                                        y: labelBottom
                                        width: 1
                                        height: Math.max(0, memoryLines.bottomY - labelBottom)
                                        Repeater {
                                            model: Math.ceil(parent.height / 6)
                                            delegate: Rectangle {
                                                required property int index
                                                y: index * 6
                                                width: 1
                                                height: Math.min(3, parent.height - y)
                                                color: parent.lineColor
                                            }
                                        }
                                    }
                                }
                            }
                            // Zoom bar in the band scope: only in FIX with zoom above 1x. The
                            // handle is the visible section within the edge pair. The mouse wheel
                            // over the waterfall stays with the VFO; tuning is done by click.
                            // It sits at the bottom of the image, directly above the band plan
                            // strip, so it takes no space above the spectrum.
                            ScrollBar {
                                id: zoomBar
                                objectName: "zoomBar"
                                readonly property int zoom: parseInt(window.scopeValue("scope_zoom", "1x")) || 1
                                readonly property real wanted: window.scopeValue("scope_zoom_pos", 0.5)
                                property bool syncing: false
                                // While dragging, the service computes coarse (scope_moving), so the image
                                // follows faster; on release the chosen resolution applies again.
                                property bool moving: false
                                // While the user moves the view, the waterfall is empty and takes no
                                // rows; 300 ms after the last move (and after release) it starts anew.
                                // The spectrum keeps running.
                                function holdWaterfall() {
                                    waterfall.paused = true
                                    if (pressed)
                                        waterfallQuiet.stop()
                                    else
                                        waterfallQuiet.restart()
                                }
                                Timer {
                                    id: waterfallQuiet
                                    interval: 300
                                    onTriggered: waterfall.paused = false
                                }
                                onVisibleChanged: if (!visible) {
                                    waterfallQuiet.stop()
                                    waterfall.paused = false
                                }
                                visible: zoom > 1 && window.scopeValue("scope_mode", "fixed") === "fixed"
                                         && window.radio.connected
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: bandplanStripItem.visible ? bandplanStripItem.top : parent.bottom
                                orientation: Qt.Horizontal
                                policy: ScrollBar.AlwaysOn
                                size: 1 / zoom
                                // One notch or a click next to the handle: a quarter of the visible section.
                                stepSize: size / 4
                                // Own background with a frame: in dark mode the bar disappeared
                                // against the still black waterfall. Background and handle are
                                // then the same as for the vertical bar of the page.
                                background: Rectangle {
                                    objectName: "zoomBarBackground"
                                    color: Theme.window
                                    border.color: Theme.border
                                    border.width: 1
                                }
                                // 20 high, as wide as the vertical bar (R15).
                                Component.onCompleted: { implicitHeight = 2 * implicitHeight; sync() }
                                function sync() {
                                    if (pressed)
                                        return
                                    syncing = true
                                    position = Math.max(0, Math.min(1 - size, wanted - size / 2))
                                    syncing = false
                                }
                                onWantedChanged: sync()
                                onSizeChanged: sync()
                                onPressedChanged: {
                                    if (pressed)
                                        return
                                    if (waterfall.paused)
                                        waterfallQuiet.restart()
                                    sendPosition.start()
                                    if (moving) {
                                        moving = false
                                        window.radio.setScope("scope_moving", false)
                                    }
                                }
                                // At most every 80 ms to the service, with the latest position each time.
                                onPositionChanged: {
                                    if (syncing)
                                        return
                                    holdWaterfall()
                                    if (pressed && !moving) {
                                        moving = true
                                        window.radio.setScope("scope_moving", true)
                                    }
                                    if (!sendPosition.running)
                                        sendPosition.start()
                                }
                                Timer {
                                    id: sendPosition
                                    interval: 80
                                    onTriggered: window.radio.setScope("scope_zoom_pos", zoomBar.position + zoomBar.size / 2)
                                }
                                StepWheel {
                                    onSteps: count => zoomBar.position = Math.max(0, Math.min(1 - zoomBar.size,
                                                                                    zoomBar.position - count * zoomBar.stepSize))
                                }
                                // Double-click: centre the visible section on the VFO. The service
                                // computes this, it knows the edge pair and the VFO; the bar follows its
                                // position. Only after release, and without a pending position of its
                                // own: the bar still sets its own position on release.
                                function aimAtVfo() {
                                    sendPosition.stop()
                                    window.radio.setScope("scope_zoom_vfo", true)
                                }
                                TapHandler {
                                    onDoubleTapped: Qt.callLater(zoomBar.aimAtVfo)
                                }
                            }
                            // While a memory receiver holds the audio (its speaker button), its
                            // name in the middle of the spectrum, so nobody takes what is heard
                            // for VFO A or B (requested by the author, 17 Dec 2026). 48 px
                            // (font.heldNotePx; until 19 Dec 2026 24 px, doubled at the author's
                            // request) in the scope's text colour, 75 % transparent (opacity.scopeHeldNote);
                            // hovering a receiver alone does not show it.
                            Text {
                                objectName: "memoryRxHeldNote"
                                readonly property int slot: memoryRxColumn.held
                                // Wherever the receiver is shown: its column or, with the column
                                // folded, a single window in the area User-Btn (viewsWanted;
                                // reported by the author, 18 Dec 2026: only "shown" hid it there).
                                visible: memoryRxColumn.viewsWanted && slot >= 0 && memoryRxColumn.listening === slot
                                         && waterfall.rows > 0
                                x: (parent.width - width) / 2
                                y: (parent.height * waterfall.spectrumFraction - height) / 2
                                z: 1
                                color: Theme.onScope.text
                                opacity: 0.25
                                font.pixelSize: 48
                                text: qsTr("Memory-Receiver %1 aktiv!").arg("MR" + (slot + 1))
                            }
                            Text {
                                visible: waterfall.rows === 0
                                anchors.centerIn: parent
                                color: window.dim
                                font.pixelSize: 16
                                text: window.radio.busy ? qsTr("Rig wird geöffnet …")
                                    : window.radio.connected ? qsTr("Warte auf das erste Spektrum des Transceivers …")
                                    : qsTr("Keine Verbindung zum Transceiver.")
                            }
                        }

                        }
                    }

                    // Directly below the waterfall: band start on the left,
                    // downlink and uplink in the middle, band end on the right.
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            id: lowEdge
                            Layout.preferredWidth: 140
                            color: window.dim
                            text: waterfall.rows > 0 ? window.mhz(waterfall.lowHz) : ""
                        }
                        Label {
                            objectName: "txLine"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            color: window.dim
                            font.pixelSize: 12
                            // On a direct band the transmit frequency is the displayed one.
                            // Of the transmit frequency, not of the receive band: in split they differ.
                            readonly property bool direct: window.radio.txFrequencyHz < 1e10
                            // With an up-converter also what the Pluto itself transmits on.
                            readonly property real converterMhz: Number(window.radio.txConverterMhz || 0)
                            // In MHz with all six decimals in groups of three (requested by the author).
                            text: window.radio.txFrequencyHz > 0 && !window.receiveOnly
                                  ? "Downlink " + Theme.freq(window.radio.txFrequencyHz / 1e6, 6, true) + " MHz"
                                    + (direct ? "" : ", Uplink " + Theme.freq((window.radio.txFrequencyHz - 8089500000) / 1e6, 6, true) + " MHz")
                                    + (direct || converterMhz === 0 ? "" : ", Pluto "
                                       + Theme.freq((window.radio.txFrequencyHz - 8089500000) / 1e6 - converterMhz, 6, true) + " MHz")
                                    + (window.radio.transmit.allowed ? "" : "  ·  " + qsTr("Senden gesperrt"))
                                  : " "
                        }
                        Label {
                            Layout.preferredWidth: 140
                            horizontalAlignment: Text.AlignRight
                            color: window.dim
                            text: waterfall.rows > 0 ? window.mhz(waterfall.highHz) : ""
                        }
                    }
                    // Status area between the band scope and the large frequency display
                    // (K26, requested by the author, 21 Dec 2026; until 22 Dec 2026 below
                    // the frequency display, called „Statuszeile“): Settings > Darstellung
                    // > Statusbereich. 16 px gap above and below (4 spacing + 12).
                    StatusStrip {
                        objectName: "statusStrip"
                        Layout.fillWidth: true
                        Layout.topMargin: 12
                        Layout.bottomMargin: 12
                        visible: Theme.store.statusLine !== "off"
                        look: Theme.store.statusLine
                        rows: window.statusRows()
                        onClicked: key => window.statusClick(key)
                    }
                    // Large frequency display as central as possible; mode and edges on the
                    // left, ref. level and range on the right (moved here from the Waterfall
                    // tab), one below the other and flush with the edges of the bandscope
                    // (requested by the author, 22 Dec 2026; before side by side).
                    // If the row does not fit next to the sidebar (1280 px, on the Mac with the
                    // wider SF font), the frequency stands alone on top and the controls go
                    // below it on the left and right. Otherwise the row pushed the sidebar
                    // out of the window on the right.
                    GridLayout {
                        id: frequencyRow
                        objectName: "frequencyRow"
                        Layout.fillWidth: true
                        columnSpacing: 8
                        rowSpacing: 4
                        // Space of the left column only from fixed sizes (page minus
                        // sidebar minus 2 x 8 px margin of the Section): a calculation using
                        // its own width oscillated while the layout was rebuilt.
                        // The memory column is part of the page: its share (preferred width,
                        // line and two spacings) does not belong to the middle.
                        readonly property real room: page.width - 16
                                                     - (leftColumn.visible ? leftColumn.Layout.preferredWidth
                                                                                 + 2 * page.spacing + 1 : 0)
                                                     - (uiState.sidebar
                                                     ? 2 * page.spacing + 1 + rightColumn.Layout.preferredWidth
                                                       + rightColumn.Layout.rightMargin : 0)
                        readonly property bool narrow: scopeLeft.implicitWidth + frequencyDisplay.implicitWidth
                                                       + scopeRight.implicitWidth + 4 * columnSpacing > room
                        columns: narrow ? 3 : 5
                        readonly property var sc: window.radio.scope || ({})
                        readonly property bool fixed: window.scopeValue("scope_mode", "fixed") === "fixed"
                        // Width of the labels of Modus, Span and Kanten (edges): the longest, so
                        // the boxes stand in line. The same for Ref.-Pegel and Umfang.
                        readonly property int swapLabelWidth: Math.ceil(Math.max(swapMeasure.advanceWidth(qsTr("Modus")),
                                                                                 swapMeasure.advanceWidth(qsTr("Span")),
                                                                                 swapMeasure.advanceWidth(qsTr("Kanten")))) + 2
                        readonly property int scaleLabelWidth: Math.ceil(Math.max(swapMeasure.advanceWidth(qsTr("Ref.-Pegel")),
                                                                                  swapMeasure.advanceWidth(qsTr("Umfang")))) + 2
                        // Span and Kanten as wide as Modus.
                        readonly property int swapBoxWidth: scopeModeChoice.implicitWidth - swapLabelWidth - scopeModeChoice.spacing
                        FontMetrics { id: swapMeasure }
                        function has(key) { return window.radio.connected && sc[key] !== undefined }

                        ColumnLayout {
                            id: scopeLeft
                            objectName: "scopeLeft"
                            Layout.row: frequencyRow.narrow ? 1 : 0
                            Layout.column: 0
                            Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                            spacing: 4
                            // Mode and zoom in one list: FIX x2 to FIX x16 set FIX with
                            // that zoom, FIX alone sets zoom 1x. Only the steps the service
                            // offers (scope_zooms); the Zoom list in Bandscope shows the same.
                            CtlChoice {
                                id: scopeModeChoice
                                objectName: "scopeModeChoice"
                                label: qsTr("Modus")
                                labelWidth: frequencyRow.swapLabelWidth
                                boxWidth: 136
                                readonly property string zoom: window.scopeValue("scope_zoom", "1x")
                                options: [["center", "CENT (centre)"], ["fixed", "FIX (fixed edges)"]].concat(
                                    window.scopeValue("scope_zooms", ["1x"]).filter(z => z !== "1x")
                                        .map(z => ["fixed:" + z, "FIX x" + z.replace("x", "")]))
                                value: !frequencyRow.fixed ? "center" : (zoom === "1x" ? "fixed" : "fixed:" + zoom)
                                available: frequencyRow.has("scope_mode")
                                onChosen: v => {
                                    if (v === "center") {
                                        window.radio.setScope("scope_mode", "center")
                                        return
                                    }
                                    window.radio.setScope("scope_mode", "fixed")
                                    if (frequencyRow.has("scope_zoom"))
                                        window.radio.setScope("scope_zoom", v === "fixed" ? "1x" : v.slice(6))
                                }
                            }
                            CtlChoice {
                                objectName: "spanBox"
                                visible: !frequencyRow.fixed
                                label: qsTr("Span")
                                // Same width as "Kanten": otherwise FIX/CENT changed the
                                // width of the row and thus of the waterfall.
                                labelWidth: frequencyRow.swapLabelWidth
                                boxWidth: frequencyRow.swapBoxWidth
                                // Only what fits into the sampled window; the rig reports it
                                // depending on the sample rate.
                                options: {
                                    const all = [["s2_5", "±2.5 kHz"], ["s5", "±5 kHz"], ["s10", "±10 kHz"], ["s25", "±25 kHz"], ["s50", "±50 kHz"],
                                                 ["s100", "±100 kHz"], ["s250", "±250 kHz"], ["s500", "±500 kHz"],
                                                 ["s750", "±750 kHz"], ["s1000", "±1 MHz"]]
                                    const fitting = window.scopeValue("scope_spans", null)
                                    return fitting ? all.filter(o => fitting.indexOf(o[0]) >= 0) : all.slice(0, 8)
                                }
                                value: window.scopeValue("scope_span", "s100")
                                available: frequencyRow.has("scope_span")
                                onChosen: v => window.radio.setScope("scope_span", v)
                            }
                            CtlChoice {
                                objectName: "edgeBox"
                                visible: frequencyRow.fixed
                                label: qsTr("Kanten")
                                labelWidth: frequencyRow.swapLabelWidth
                                boxWidth: frequencyRow.swapBoxWidth
                                options: [1, 2, 3, 4, 5, 6, 7].map(n => ["edge" + n, "Edge " + n])
                                value: window.scopeValue("scope_edge", "edge1")
                                available: frequencyRow.has("scope_edge")
                                onChosen: v => window.radio.setScope("scope_edge", v)
                            }
                        }
                        Item {
                            Layout.row: frequencyRow.narrow ? 1 : 0
                            Layout.column: 1
                            Layout.fillWidth: true
                        }
                        // No On Air next to the frequency (saves space) - the PTT
                        // button turns red, the status bar shows On Air.
                        FrequencyDisplay {
                            id: frequencyDisplay
                            objectName: "frequency"
                            Layout.row: 0
                            Layout.column: frequencyRow.narrow ? 0 : 2
                            Layout.columnSpan: frequencyRow.narrow ? 3 : 1
                            Layout.alignment: Qt.AlignHCenter | Qt.AlignVCenter
                            // VFO name and role: window.frequencyView.
                            readonly property var view: window.frequencyView(window.radio.vfo || ({}),
                                                                             window.radio.transmit.onAir,
                                                                             window.radio.frequencyHz)
                            hz: view.hz
                            color: Theme.frequency
                            stepHz: window.radio.stepHz
                            lowestHz: (window.radio.activeRadio.lowest_mhz || 70) * 1e6
                            vfoLabel: view.vfoLabel
                            roleLabel: view.roleLabel
                            // digitStep comes first, so stepHz is the step of the digit.
                            onDigitTuned: function (newHz) {
                                if (!view.tunable)
                                    return
                                window.radio.turnTo(newHz)
                                window.radio.noteTuningStep(window.radio.stepHz)
                            }
                            onEntered: function (newHz) {
                                if (!view.tunable)
                                    return
                                window.radio.setFrequency(newHz)
                                window.radio.noteTuningStep(window.radio.stepHz)
                            }
                            onDigitStep: function (hz) {
                                uiState.step = Math.min(hz, 1000000000)
                                window.radio.stepHz = uiState.step
                            }
                        }
                        // Arrow keys on the large frequency display: left/right moves the
                        // underline (step times or divided by 10), up/down tunes by one step.
                        // Only when no field, slider, list or divider needs the keys -
                        // a button with focus does not interfere.
                        Shortcut {
                            sequences: ["Left"]
                            enabled: window.arrowsTune
                            onActivated: window.moveStep(10)
                        }
                        Shortcut {
                            sequences: ["Right"]
                            enabled: window.arrowsTune
                            onActivated: window.moveStep(0.1)
                        }
                        Shortcut {
                            sequences: ["Up"]
                            enabled: window.arrowsTune
                            onActivated: window.tuneSteps(1)
                        }
                        Shortcut {
                            sequences: ["Down"]
                            enabled: window.arrowsTune
                            onActivated: window.tuneSteps(-1)
                        }
                        Item {
                            visible: !frequencyRow.narrow
                            Layout.row: 0
                            Layout.column: 3
                            Layout.fillWidth: true
                        }
                        ColumnLayout {
                            id: scopeRight
                            objectName: "scopeRight"
                            Layout.row: frequencyRow.narrow ? 1 : 0
                            Layout.column: frequencyRow.narrow ? 2 : 4
                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                            spacing: 4
                            CtlSlider {
                                objectName: "scopeRefSlider"
                                uniform: true // as high as the lists on the left
                                label: qsTr("Ref.-Pegel")
                                // As wide as the longer word: on the Mac (SF) 58 px did not fit.
                                labelWidth: frequencyRow.scaleLabelWidth
                                sliderWidth: 70
                                valueWidth: 52
                                valueAlign: Text.AlignRight
                                from: -20; to: 40; stepSize: 0.5; decimals: 1; signed: true; unit: " dB"
                                value: window.scopeValue("scope_ref", 0)
                                available: frequencyRow.has("scope_ref")
                                onMoved: v => window.radio.setScope("scope_ref", v)
                            }
                            CtlSlider {
                                objectName: "scopeRangeSlider"
                                uniform: true // as high as the lists on the left
                                label: qsTr("Umfang")
                                labelWidth: frequencyRow.scaleLabelWidth
                                sliderWidth: 70
                                valueWidth: 52
                                valueAlign: Text.AlignRight
                                from: 20; to: 90; stepSize: 1; unit: " dB" // 1 dB: dragging the S9 line sets whole dB
                                value: window.scopeValue("scope_range", 60)
                                available: frequencyRow.has("scope_range")
                                onMoved: v => window.radio.setScope("scope_range", v)
                            }
                        }
                    }
                }

                // -- Detail -------------------------------------------------
                Section {
                    Layout.fillWidth: true
                    objectName: "detailSection"
                    visible: !window.layout2 && open
                    title: qsTr("Detail")
                    showHeader: false
                    showTitle: true
                    open: uiState.detail
                    onToggled: o => uiState.detail = o
                    DetailView {
                        Layout.fillWidth: true
                        radio: window.radio
                    }
                }

                // -- Tune ---------------------------------------------------
                Section {
                    objectName: "tuneSection"
                    Layout.fillWidth: true
                    title: qsTr("Tune")
                    visible: !window.layout2 && open && !window.web
                    showHeader: false
                    showTitle: true
                    open: uiState.tune
                    onToggled: o => uiState.tune = o
                    TunePanel {
                        Layout.fillWidth: true
                        tx: window.radio.transmit
                        radio: window.radio
                    }
                }

                // -- Audio --------------------------------------------------
                Section {
                    objectName: "audioSection"
                    visible: !window.layout2 && open && !window.receiveOnly
                    Layout.fillWidth: true
                    title: window.audioTitle
                    showHeader: false
                    showTitle: true
                    open: uiState.audioPanel
                    onToggled: o => uiState.audioPanel = o
                    AudioPanel {
                        Layout.fillWidth: true
                        tx: window.radio.transmit
                        dataMode: window.radio.dataAudio
                    }
                }

                // -- Memory keys -------------------------------------------
                Section {
                    Layout.fillWidth: true
                    title: qsTr("Memory")
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.memories
                    onToggled: o => uiState.memories = o
                    MemoryKeys {
                        Layout.fillWidth: true
                        radio: window.radio
                        store: memoryStore
                    }
                }

                // -- Voice-Keyer --------------------------------------------
                Section {
                    Layout.fillWidth: true
                    title: qsTr("Voice-Keyer")
                    visible: !window.layout2 && open && !window.receiveOnly
                    showHeader: false
                    showTitle: true
                    open: uiState.voiceKeyer
                    onToggled: o => uiState.voiceKeyer = o
                    VoiceKeyer {
                        Layout.fillWidth: true
                        tx: window.radio.transmit
                        dataMode: window.radio.dataAudio
                    }
                }

                // -- User-Btn (layout 1) -------------------------------------
                // Loaded only while open: its groups are copies of those in the columns.
                Section {
                    objectName: "userSection"
                    Layout.fillWidth: true
                    // "User-Btn" like the button (requested by the author, 18 Dec 2026; before "User").
                    title: "User-Btn"
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.userPanel
                    onToggled: o => uiState.userPanel = o
                    Loader {
                        Layout.fillWidth: true
                        active: !window.layout2 && uiState.userPanel
                        sourceComponent: userComp
                    }
                }

                // -- Recording (layout 1) ------------------------------------
                Section {
                    objectName: "recordingSection"
                    Layout.fillWidth: true
                    title: qsTr("Recording")
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.recordingPanel
                    onToggled: o => uiState.recordingPanel = o
                    RecordingPanel {
                        Layout.fillWidth: true
                        recorder: window.radio.recorder
                        iqRecorder: window.web ? null : window.radio.iqRecorder
                        receiveOnly: window.receiveOnly
                        receiverName: window.usbReceiver || window.web ? window.deviceName : ""
                        tx: window.radio.transmit
                    }
                }

                // -- Digital SSTV (layout 1) ---------------------------------
                Section {
                    objectName: "hamdrmSection"
                    Layout.fillWidth: true
                    title: "HamDRM"
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.hamdrmPanel
                    onToggled: o => uiState.hamdrmPanel = o
                    HamDrmPanel {
                        Layout.fillWidth: true
                        modem: window.radio.hamdrm
                        receiveOnly: window.receiveOnly
                        simplex: window.radio.hearsNoOwnSignal
                        pictureWindow: hamdrmWindow
                    }
                }

                // -- ALT-Modem (layout 1) ------------------------------------
                Section {
                    objectName: "altSection"
                    Layout.fillWidth: true
                    title: "ALT-Modem"
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.altPanel
                    onToggled: o => uiState.altPanel = o
                    AltModemPanel {
                        Layout.fillWidth: true
                        modem: window.radio.altModem
                        receiveOnly: window.receiveOnly
                        simplex: window.radio.hearsNoOwnSignal
                        pictureWindow: altWindow
                    }
                }

                // -- Transcription (layout 1) --------------------------------
                Section {
                    objectName: "transcriptionSection"
                    Layout.fillWidth: true
                    title: qsTr("Transkription")
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.transcriptionPanel
                    onToggled: o => uiState.transcriptionPanel = o
                    TranscriptionPanel {
                        Layout.fillWidth: true
                        transcriber: window.radio.transcriber
                        textWindow: transcriptionWindow
                    }
                }

                // -- CW Decoder (layout 1) -----------------------------------
                Section {
                    objectName: "cwSection"
                    Layout.fillWidth: true
                    title: "CW Decoder"
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.cwPanel
                    onToggled: o => uiState.cwPanel = o
                    CwPanel {
                        Layout.fillWidth: true
                        reader: window.radio.cwReader
                    }
                }

                // -- S-Plot -------------------------------------------
                Section {
                    Layout.fillWidth: true
                    title: qsTr("S-Plot")
                    visible: !window.layout2 && open
                    showHeader: false
                    showTitle: true
                    open: uiState.sMeter
                    onToggled: o => uiState.sMeter = o
                    SMeterPlot {
                        Layout.fillWidth: true
                        radio: window.radio
                    }
                }

                // -- Layout 1: the tabs as areas of their own ------------------
                Repeater {
                    model: window.layout1TabItems
                    delegate: AreaSection {
                        required property var modelData
                        objectName: "tab1_" + modelData.key
                        item: modelData
                        shownNow: !window.layout2 && !!uiState[modelData.key]
                    }
                }

                // -- Gerät bedienen (operate device) --------------------------
                // No button opens it any more (every tab has an area of its own);
                // it provides the list of tabs and serves the tests and manual
                // screenshots as a view of all tabs.
                Section {
                    objectName: "rigControlsSection"
                    visible: !window.layout2 && open
                    Layout.fillWidth: true
                    title: (rigControls.tabs.find(t => t.key === rigControls.shown) || { label: qsTr("Gerät bedienen") }).label
                    showHeader: false
                    showTitle: true
                    open: uiState.rigControls
                    onToggled: o => uiState.rigControls = o
                    RigControls {
                        id: rigControls
                        Layout.fillWidth: true
                        radio: window.radio
                        current: uiState.tab
                        showTabs: false
                        lastQo100Hz: window.lastQo100Hz
                        onTabChosen: key => uiState.tab = key
                        peakLabel: uiState.peakLabel
                        onPeakLabelChosen: v => uiState.peakLabel = v
                        maxHold: uiState.maxHold
                        onMaxHoldChosen: v => { uiState.maxHold = v; waterfall.clearHold() }
                        maxHoldSmoothed: uiState.maxHoldSmoothed
                        onMaxHoldSmoothedChosen: on => uiState.maxHoldSmoothed = on
                        unit: uiState.unit
                        onUnitChosen: u => uiState.unit = u
                        onDecodeRequested: beaconTextPopup.open()
                    }
                }

                // -- Layout 2, area 1: exactly one display, no scrolling ---------------
                ColumnLayout {
                    objectName: "area1"
                    visible: window.layout2
                    Layout.fillWidth: true
                    spacing: 0
                    AreaButtons {
                        objectName: "area1Buttons"
                        items: window.area1Items
                        prefix: "area1Button_"
                    }
                    Repeater {
                        model: window.area1Items
                        delegate: AreaSection {
                            required property var modelData
                            objectName: "area1_" + modelData.key
                            item: modelData
                            // One at a time: all as high as the largest, so that the area
                            // does not jump; one below the other: each its own height,
                            // with its title.
                            equalHeight: Theme.panelRow1Exclusive
                            shownNow: window.layout2 && window.area1Open.includes(modelData.key)
                        }
                    }
                }

                // -- Layout 2, area 2: the controls, scrolls by itself ----------------
                // The button bar is fixed above it and does not scroll.
                AreaButtons {
                    id: area2Buttons
                    objectName: "area2Buttons"
                    visible: window.layout2
                    Layout.topMargin: 6
                    items: window.area2Items
                    prefix: "area2Button_"
                    bottomLine: true
                }
                ScrollView {
                    id: area2
                    objectName: "area2"
                    visible: window.layout2
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    // 150 instead of 160: with the line below the buttons fixed, area 2 stuck
                    // out by 3 px on the Mac (taller font) at a window height of 1000 px.
                    // 140 since 22 Dec 2026: with mode/edges beside the frequency it stuck
                    // out by 1 px there again.
                    Layout.minimumHeight: 140
                    contentWidth: availableWidth
                    clip: true
                    rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width + 6 : 0
                    // The same wide bar as the main window.
                    ScrollBar.vertical: ScrollBar {
                        objectName: "area2Bar"
                        parent: area2
                        x: area2.width - width
                        y: area2.topPadding
                        height: area2.availableHeight
                        active: area2.ScrollBar.horizontal.active
                        // Like the main window: always visible on overflow.
                        policy: size < 1.0 ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                        Component.onCompleted: implicitWidth = 2 * implicitWidth
                    }
                    ColumnLayout {
                        id: area2Content
                        width: area2.availableWidth
                        spacing: 0
                        Repeater {
                            model: window.area2Items
                            delegate: AreaSection {
                                required property var modelData
                                objectName: "area2_" + modelData.key
                                item: modelData
                                shownNow: window.layout2 && !!uiState[modelData.key]
                            }
                        }
                    }
                }
            }
                // Room for the vertical line left of the sidebar (sidebarLine): it is
                // drawn over the visible area, not on the scrolling page.
                Item {
                    id: sidebarLineSlot
                    visible: uiState.sidebar
                    implicitWidth: 1
                }
                // Sidebar to the right of the whole page: instruments, band and
                // mode, VFO, RX/TX and the buttons for the areas. Top-aligned
                // with the spectrum, i.e. below the header row and the spot strip.
                ColumnLayout {
                    id: rightColumn
                    objectName: "sidebar"
                    readonly property var order: Theme.sidebarOrder.filter(key => window.groupComponent(key) !== null)
                    // Folded away with the button above the band scope: the page gets its width.
                    visible: uiState.sidebar
                    Layout.alignment: Qt.AlignTop
                    Layout.rightMargin: 16
                    // The heading "Instrumente" on the level of the first (lowest) row of
                    // the memory markers in the spot strip; the instruments themselves
                    // start at the top edge of the spectrum.
                    // With groups the header "Instrumente" is as high as a button and
                    // grows upwards by the difference, so the instruments keep their place.
                    Layout.topMargin: window.columnTop(order)
                    // Fixed: a column inherits "fills the width" from its children
                    // and otherwise took the space away from the waterfall.
                    Layout.fillWidth: false
                    Layout.preferredWidth: 250
                    Layout.maximumWidth: 250
                    spacing: 0
                    // The places of the right column (Settings > Darstellung > Bedienspalte >
                    // Reihenfolge rechte Spalte, each layout its own, requested by the
                    // author, 12 and 17 Dec 2026): one Loader per group shown, empty places
                    // left out. The gaps between them come from groupTop, so the default
                    // order looks as before.
                    Repeater {
                        model: rightColumn.order
                        delegate: Loader {
                            required property string modelData
                            required property int index
                            readonly property string key: modelData
                            readonly property bool first: index === 0
                            objectName: "rightPlace_" + key
                            Layout.fillWidth: true
                            Layout.topMargin: window.groupTop(rightColumn.order, key)
                            sourceComponent: window.groupComponent(key)
                        }
                    }
                }
            }
        }
        } // RowLayout: memory receive windows and page

        // -- Status bar ---------------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 26
            color: Theme.shadow
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 18
                // The radio in use far left (requested by the author, 31 Dec 2026); a click
                // opens its page. Then Connect/Disconnect and Settings. Connect opens the Pluto (or the network address) as set
                // in Settings > Radio, Disconnect closes it; the PTT drops with it.
                // Disabled while opening. As wide as the wider of the two words, so the
                // row does not move when the label changes.
                ToolButton {
                    id: radioButton
                    objectName: "statusRadio"
                    readonly property string name: window.radio.activeRadio.link === "synth" ? qsTr("Nachgebauter Transponder")
                                                   : window.radio.activeRadio.name || window.radio.activeRadio.suggested
                    Layout.maximumWidth: 200
                    font.pixelSize: 12
                    implicitHeight: 22
                    text: name
                    contentItem: Label {
                        text: radioButton.text
                        font: radioButton.font
                        elide: Text.ElideRight
                        verticalAlignment: Text.AlignVCenter
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Aktives Radio: %1").arg(name)
                    onClicked: { window.radio.refreshDevices(); settingsDialog.openTrx() }
                }
                ToolButton {
                    id: connectButton
                    objectName: "connectToggle"
                    font.pixelSize: 12
                    implicitHeight: 22
                    implicitWidth: Math.ceil(Math.max(connectMetrics.advanceWidth, disconnectMetrics.advanceWidth)) + leftPadding + rightPadding
                    enabled: !window.radio.busy
                    text: window.radio.connected ? "Disconnect" : "Connect"
                    onClicked: window.radio.connected ? window.radio.close() : window.radio.open()
                    TextMetrics { id: connectMetrics; font: connectButton.font; text: "Connect" }
                    TextMetrics { id: disconnectMetrics; font: connectButton.font; text: "Disconnect" }
                }
                ToolButton {
                    objectName: "settingsButton"
                    font.pixelSize: 12
                    implicitHeight: 22
                    text: "Settings"
                    onClicked: { window.radio.refreshDevices(); settingsDialog.open() }
                }
                // Readings after the buttons, buttons "Neue Version" and Exit on the
                // right: the readings get the room the buttons leave and are cut off at
                // its edge (the error is shortened first), so all buttons stay in view.
                Item {
                    objectName: "statusReadings"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    RowLayout {
                        anchors.fill: parent
                        spacing: 18
                        Rectangle {
                            implicitWidth: 10; implicitHeight: 10; radius: 5
                            color: window.radio.connected ? Theme.good : window.radio.busy ? Theme.warn : Theme.border
                        }
                        ToolButton {
                            objectName: "connectionButton"
                            font.pixelSize: 12
                            implicitHeight: 22
                            text: (window.radio.remoteAddress !== "" ? qsTr("Netz") + " " : "")
                                  + (window.web ? window.radio.activeRadio.address : window.radio.uri)
                                  + "  ·  " + (window.radio.connected ? qsTr("offen") : window.radio.busy ? qsTr("öffnet") : qsTr("zu"))
                                  + (window.radio.serviceVersion !== "" ? "  ·  " + qsTr("Dienst %1").arg(window.radio.serviceVersion) : "")
                            // The connection is set in Settings > Radio.
                            onClicked: { window.radio.refreshDevices(); settingsDialog.openTrx() }
                        }
                        Label {
                            objectName: "statusFrequency"
                            visible: window.radio.connected
                            color: Theme.text
                            font.pixelSize: 12
                            // In MHz with all six decimals (requested by the author, 21 Dec 2026).
                            text: Theme.freq(window.radio.frequencyHz / 1e6, 6) + " MHz  " + window.radio.mode
                        }
                        Label {
                            objectName: "onAir"
                            visible: window.radio.transmit.onAir
                            text: qsTr("On Air")
                            color: "white"
                            font.bold: true
                            font.pixelSize: 12
                            padding: 2
                            // Steady: any animation redraws the whole window at the full
                            // frame rate, just when transmitting needs the CPU.
                            background: Rectangle { color: Theme.bad; radius: 3 }
                        }
                        Label {
                            objectName: "streamText"
                            color: window.dim
                            font.pixelSize: 12
                            readonly property var s: window.radio.status
                            text: s.rate_hz === undefined ? ""
                                  : Theme.num((s.rate_hz / 1e6), 3) + " MS/s  ·  " + qsTr("verloren: DSP %1, Ton %2").arg(s.dsp_dropped).arg(s.audio_lost)
                                    + (s.audio_underruns !== undefined ? ", " + qsTr("Aussetzer %1").arg(s.audio_underruns) : "")
                        }
                        // If the sample rate does not arrive completely, the audio drops out
                        // and the beacon does not lock - this says why.
                        Label {
                            objectName: "linkWarning"
                            readonly property var link: window.radio.link
                            visible: !!link.slow
                            color: Theme.warnStrong
                            font.pixelSize: 12
                            text: visible ? window.linkText(link, false) : ""
                            HoverHandler { id: linkHover }
                            ToolTip.visible: linkHover.hovered
                            ToolTip.delay: 300
                            ToolTip.text: window.linkHint(link, false)
                        }
                        // The same for the transmit stream: if too few transmit samples reach
                        // the Pluto, the transmit signal breaks up and becomes wide.
                        Label {
                            objectName: "txLinkWarning"
                            readonly property var link: window.radio.link
                            visible: !!link.tx_slow && !window.receiveOnly
                            color: Theme.warnStrong
                            font.pixelSize: 12
                            text: visible ? window.linkText(link, true) : ""
                            HoverHandler { id: txLinkHover }
                            ToolTip.visible: txLinkHover.hovered
                            ToolTip.delay: 300
                            ToolTip.text: window.linkHint(link, true)
                        }
                        Label {
                            objectName: "beaconText"
                            visible: !window.web
                            color: window.radio.beacon.locked && window.radio.beacon.correction !== false ? Theme.good : window.dim
                            font.pixelSize: 12
                            text: window.beaconText(window.radio.beacon)
                        }
                        // The error takes only the room left over and is shortened with
                        // "…" there, so it never pushes the buttons aside; the
                        // whole text in the tooltip. Without a connection error, why the
                        // last transmission was refused (transmit.note), so that a PTT
                        // that stays grey is explained even with Transmit closed; it
                        // goes when transmitting works again.
                        Label {
                            id: errorLabel
                            objectName: "errorText"
                            color: Theme.warnStrong
                            font.pixelSize: 12
                            // A sound card plugged in or out shows for 8 s (Radio.deviceNotice).
                            text: window.radio.errorText !== "" ? window.radio.errorText
                                : window.deviceNoticeText(window.radio.deviceNotice) || window.radio.transmit.note
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 0
                            HoverHandler { id: errorHover }
                            ToolTip.visible: errorHover.hovered && errorLabel.truncated
                            ToolTip.delay: 300
                            ToolTip.text: errorLabel.text
                        }
                    }
                }
                // New version on GitHub: a click leads to "About", where it can be
                // downloaded.
                ToolButton {
                    objectName: "updateHint"
                    readonly property var u: window.radio.updates.state
                    visible: !!u.available
                    font.pixelSize: 12
                    font.bold: true
                    implicitHeight: 22
                    palette.buttonText: Theme.good
                    text: visible ? qsTr("Neue Version %1").arg(u.latest) : ""
                    HoverHandler { id: updateHover }
                    ToolTip.visible: updateHover.hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("Update verfügbar (Klick)")
                    onClicked: { window.radio.refreshDevices(); settingsDialog.openAbout() }
                }
                // Only in full screen: there the window has no close button.
                ToolButton {
                    objectName: "exitButton"
                    visible: Theme.fullScreen
                    font.pixelSize: 12
                    implicitHeight: 22
                    text: "Exit"
                    onClicked: window.askQuit()
                }
            }
        }
    }

    // Vertical line left of the sidebar, like the horizontal lines (1 px `border`).
    // 8 from the line to either column and 8 from the top edge of the window and
    // from the status bar, the distance of the horizontal lines from the left edge
    // (requested by the author, 12 Dec 2026). Fixed to the visible area, so it does
    // not scroll with the page.
    Rectangle {
        objectName: "sidebarLine"
        visible: uiState.sidebar
        x: lower.x + lower.leftPadding + page.x + sidebarLineSlot.x
        y: lower.y + lower.topPadding + 8
        width: 1
        height: Math.max(0, lower.availableHeight - 16)
        color: Theme.border
    }
}
