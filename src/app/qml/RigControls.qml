// "Gerät bedienen" (operate device) as in LogRunner's TRX window with a Pluto: tabs,
// sorted alphabetically by their label in the selected language, and to the
// right of every tab the "Instruments" column. Labels, order and sections
// follow LogRunner's pluto_controls.py.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

RowLayout {
    id: root
    objectName: "rigControls"
    required property var radio
    property string current: "audio"
    // Without a tab bar: the buttons in the sidebar then select the tabs.
    property bool showTabs: true
    // Minimum height of the pages, so that nothing jumps when switching tabs. In
    // layout 2 every tab stands on its own and is as high as its content.
    property real minPageHeight: 176
    property real lastQo100Hz: 10489750000
    signal tabChosen(string key)
    // What is shown next to a peak in the waterfall (LogRunner: peak display).
    property int peakLabel: 4
    signal peakLabelChosen(int value)
    // Max hold in the spectrum: hold time in ms, 0 off, -1 permanent (Waterfall.holdMs).
    property int maxHold: 0
    signal maxHoldChosen(int value)
    // Max hold from the smoothed curve (Waterfall.holdSmoothed).
    property bool maxHoldSmoothed: false
    signal maxHoldSmoothedChosen(bool on)
    // Unit of the level axis in the main waterfall (S, dBm, dBuV), only with a locked beacon.
    property string unit: "s"
    signal unitChosen(string value)
    // Band plan strip at the bottom edge of the main waterfall.
    signal decodeRequested()
    spacing: 16

    readonly property var tx: radio.transmit
    readonly property var s: tx ? tx.settings : ({})
    readonly property bool txUsable: tx && tx.available
    readonly property var v: radio.vfo || ({})
    readonly property var b: radio.band || ({})
    readonly property var bc: radio.beacon || ({})
    readonly property bool web: !!radio.activeRadio.web // without the beacon and the AGC
    readonly property var mm: radio.multimedia || ({})
    readonly property var health: (radio.status || ({})).health || ({})
    readonly property bool usable: radio.connected
    readonly property bool vfoUsable: usable && v.vfo !== undefined
    readonly property bool am_fm: radio.mode === "AM" || radio.mode === "FM" || radio.mode === "WFM"
    // Narrower controls for Receive and Transmit: four columns without wrapping.
    // At least 104 px, otherwise as wide as the longest label: on the Pi the
    // font is wider, and "Clip auf Huellkurve" was cut off there.
    FontMetrics { id: labelMetrics }
    readonly property int compactLabel: Math.max(104, Math.ceil(Math.max(...[
        qsTr("HF-Verstärkung"), qsTr("DSP-Verstärkung"), qsTr("Filter"), qsTr("Filterbreite"), qsTr("NR"), qsTr("NR-Level"),
        qsTr("Auto-Notch"), qsTr("Squelch"), qsTr("Kompressor"), qsTr("Kompression"),
        qsTr("Clipping"), qsTr("Clip auf Hüllkurve"), qsTr("TBW"), qsTr("Präsenz"), qsTr("Hochpass"), "CW WPM"
    ].map(t => labelMetrics.advanceWidth(t)))) + 2)
    readonly property int compactSlider: 92
    readonly property int compactValue: 52

    function rxValue(key, fallback) {
        const value = radio.rx[key]
        return value === undefined ? fallback : value
    }
    function scopeValue(key, fallback) {
        const value = radio.scope[key]
        return value === undefined ? fallback : value
    }
    function txValue(key, fallback) {
        const value = s[key]
        return value === undefined ? fallback : value
    }
    function hasRx(key) { return radio.rx[key] !== undefined }
    function hasScope(key) { return radio.scope[key] !== undefined }
    function hasTx(key) { return s[key] !== undefined }
    function beaconState(lock) {
        switch (lock) {
        case "gelockt": return qsTr("gerastet")
        case "verloren": return qsTr("verloren, gehalten")
        case "suchend": return qsTr("sucht")
        default: return lock || "–"
        }
    }
    function kHzText(hz) {
        return (hz >= 0 ? "+" : "") + Theme.num((hz / 1000), 1)
    }
    property var offsetSamples: []
    Settings {
        id: offsetStore
        category: "ui/beaconplot"
        property int minutes: 15
    }
    Timer {
        interval: 2000
        repeat: true
        // Only when locked: before that the offset is 0 and distorts the axis.
        running: !!root.bc.locked
        onTriggered: {
            const now = Date.now()
            const keep = root.offsetSamples.filter(s => s.t >= now - 3600000)
            keep.push({ t: now, v: root.bc.offset_hz })
            root.offsetSamples = keep
        }
    }

    function signedHz(hz, digits) {
        const value = Math.abs(hz) < 0.05 ? 0 : hz
        return (value >= 0 ? "+" : "") + Theme.num(value, digits) + " Hz"
    }

    // The tabs: key, label, visible. Sorted as in LogRunner.
    readonly property var tabs: {
        const list = [
            { key: "beacon", label: qsTr("Baken-Sync."), button: "Beacon sync", show: root.bc.lock !== undefined && !root.web },
            { key: "band", label: qsTr("Band"), button: "Band", show: true },
            { key: "rx", label: qsTr("Empfang"), button: "Receive", show: true },
            // Without RADE and RADE V2 in the Mode menu there is no FreeDV section either.
            { key: "freedv", label: qsTr("FreeDV"), button: "FreeDV",
              show: ["RADE", "RADE2"].some(m => root.radio.modes.indexOf(m) >= 0
                                              && (Theme.hiddenModes.indexOf(m) < 0 || root.radio.mode === m)) },
            // Only on QO-100, like Baken-Sync.: what the receiver has read ("frames" and
            // more) stays after leaving the band, so that alone kept the button on 2 m
            // (reported 12 Dec 2026). The rig sets "qo100" only on QO-100 with the device open.
            { key: "mmbeacon", label: qsTr("MM-Bake"), button: "MM beacon", show: root.mm.qo100 === true && !root.web },
            { key: "mode", label: qsTr("Mode"), button: "Mode", show: true },
            { key: "tx", label: qsTr("Senden"), button: "Transmit", show: !root.radio.receiveOnly },
            { key: "audio", label: qsTr("Ton"), button: "Audio", show: true },
            { key: "scope", label: qsTr("Bandscope"), button: "Bandscope", show: true }
        ]
        return list.filter(t => t.show).sort((a, c) => a.button.localeCompare(c.button, "en"))
    }
    // S9 reference: the beacon on QO-100, otherwise from 144 MHz the IARU definition (-93 dBm).
    readonly property bool levelReference: !!bc.locked || (!!b.direct && radio.frequencyHz >= 144e6)
    readonly property string shown: tabs.some(t => t.key === current) ? current : (tabs.length ? tabs[0].key : "")

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: 6

        TabBar {
            id: bar
            visible: root.showTabs
            Layout.fillWidth: true
            currentIndex: root.tabs.findIndex(t => t.key === root.shown)
            Repeater {
                model: root.tabs
                delegate: TabButton {
                    required property var modelData
                    text: modelData.button // the same in all languages
                    width: implicitWidth
                    leftPadding: 12
                    rightPadding: 12
                    onClicked: root.tabChosen(modelData.key)
                }
            }
        }

        Item {
            Layout.fillWidth: true
            clip: true
            objectName: "rigPages"
            Layout.minimumHeight: root.minPageHeight
            implicitHeight: Math.max(root.minPageHeight, pages.implicitHeight)

            ColumnLayout {
                id: pages
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: 0

                // -- Audio -----------------------------------------------------
                Flow {
                    visible: root.shown === "audio"
                    Layout.fillWidth: true
                    spacing: 28
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        CtlSlider {
                            uniform: true
                            label: qsTr("Lautstärke")
                            // 100 % in USB-D, LSB-D, CW-D and CW-R-D (the rig reports it).
                            from: 0; to: root.rxValue("af_gain_max", 200); unit: "%"
                            value: root.rxValue("af_gain", 100)
                            available: root.usable && root.hasRx("af_gain")
                            onMoved: v => root.radio.setRx("af_gain", Math.round(v))
                        }
                        CtlSlider {
                            uniform: true
                            label: qsTr("Squelch")
                            from: 0; to: 100; unit: "%"
                            value: root.rxValue("squelch", 0)
                            available: root.usable && root.hasRx("squelch")
                            onMoved: v => root.radio.setRx("squelch", Math.round(v))
                        }
                    }
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        CtlCheck {
                            objectName: "rigAfMute"
                            uniform: true
                            label: qsTr("AF Mute")
                            // Like the button in the sidebar: disabled in the data modes.
                            value: !root.radio.dataAudio && !!root.rxValue("af_mute", false)
                            available: root.usable && root.hasRx("af_mute") && !root.radio.dataAudio
                            opacity: root.radio.dataAudio ? 0.55 : 1.0
                            onToggled: on => root.radio.setRx("af_mute", on)
                        }
                    }
                }

                // -- Receive ---------------------------------------------------
                // Three columns without wrapping, of equal width: HW AGC and RF gain, DSP AGC and its gain,
                // filter and filter width, NR and NR level. Squelch and Auto-Notch are
                // only in the sidebar, the FM deviation under
                // Settings > Radio.
                RowLayout {
                    id: rxColumnsRow
                    objectName: "rxColumns"
                    // All columns as wide as the widest one,
                    // also where the font is wider (Pi).
                    readonly property real columnWidth: Math.max(0, ...Array.from(children, c => c.implicitWidth))
                    visible: root.shown === "rx"
                    spacing: 16
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: rxColumnsRow.columnWidth
                        CtlChoice {
                            uniform: true
                            objectName: "rxAgcChoice"
                            visible: !root.web
                            prefix: "HW AGC "
                            options: [["off", "Off"], ["slow", "Slow"], ["fast", "Fast"]]
                            value: root.rxValue("agc", "off")
                            available: root.usable && root.hasRx("agc")
                            onChosen: v => root.radio.setRx("agc", v)
                        }
                        CtlSlider {
                            uniform: true
                            label: qsTr("HF-Verstärkung")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: 0; to: 70; unit: "dB"
                            value: root.rxValue("rf_gain", 0)
                            available: root.usable && root.hasRx("rf_gain")
                            onMoved: v => root.radio.setRx("rf_gain", Math.round(v))
                        }
                        // The AGC of StyXmtr behind the channel filter (requested by the author,
                        // 1 Jan 2027): while it runs, the slider follows its gain and is
                        // disabled, as are both in the modes without a choice (FM, WFM, RADE).
                        Button {
                            id: dspAgcButton
                            objectName: "dspAgcButton"
                            readonly property bool on: root.rxValue("dsp_agc", "auto") !== "off"
                            visible: !root.web
                            implicitWidth: 150 // as the choice boxes above
                            Layout.preferredHeight: Theme.controlRow
                            text: on ? "DSP AGC Auto" : "DSP AGC Off"
                            enabled: root.usable && root.hasRx("dsp_agc") && !root.rxValue("dsp_agc_fixed", false)
                            // On: the blue frame of a selected button (K3), not checkable.
                            checked: on
                            highlighted: on
                            onClicked: root.radio.setRx("dsp_agc", on ? "off" : "auto")
                            HoverHandler { id: dspAgcHover }
                            ToolTip.visible: dspAgcHover.hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Auto: StyXmtr hält den Ton gleich laut. Off: Es gilt die feste Verstärkung darunter")
                        }
                        CtlSlider {
                            objectName: "dspGain"
                            uniform: true
                            visible: !root.web
                            label: qsTr("DSP-Verstärkung")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: -20; to: 60; unit: "dB"
                            // rx only changes when something is set, the status comes every second.
                            readonly property var now: (root.radio.status || ({})).dsp_gain
                            value: dspAgcButton.on && now !== undefined ? now : root.rxValue("dsp_gain", 0)
                            available: dspAgcButton.enabled && !dspAgcButton.on
                            onMoved: v => root.radio.setRx("dsp_gain", Math.round(v))
                        }
                    }
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: rxColumnsRow.columnWidth
                        CtlChoice {
                            uniform: true
                            objectName: "rxFilterChoice"
                            prefix: "Filter "
                            options: [["fil0", "FIL 0"], ["fil1", "FIL 1"], ["fil2", "FIL 2"], ["fil3", "FIL 3"]]
                            value: root.rxValue("filter", "fil2")
                            available: root.usable && root.hasRx("filter")
                            onChosen: v => root.radio.setRx("filter", v)
                        }
                        CtlSlider {
                            uniform: true
                            label: qsTr("Filterbreite")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: root.am_fm ? 2000 : 100
                            to: root.am_fm ? 20000 : 3500
                            stepSize: 50
                            unit: " Hz"
                            value: root.rxValue("filter_width", 2400)
                            available: root.usable && root.hasRx("filter_width")
                            onMoved: v => root.radio.setRx("filter_width", Math.round(v))
                        }
                    }
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: rxColumnsRow.columnWidth
                        CtlChoice {
                            uniform: true
                            objectName: "rxNrChoice"
                            prefix: "NR "
                            options: [["off", "Off"], ["omlsa", "OM-LSA"]]
                            value: root.rxValue("nr_mode", "off")
                            available: root.usable && root.hasRx("nr_mode")
                            onChosen: v => root.radio.setRx("nr_mode", v)
                        }
                        CtlSlider {
                            uniform: true
                            label: qsTr("NR-Level")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: 0; to: 100; unit: "%"
                            value: root.rxValue("nr_level", 50)
                            available: root.usable && root.hasRx("nr_level")
                            onMoved: v => root.radio.setRx("nr_level", Math.round(v))
                        }
                    }
                }

                // -- Transmit --------------------------------------------------
                // Columns without wrapping, closer together:
                // compressor/compression, clipping, TBW/presence/high-pass, CW WPM. RX-Mute and
                // Roger-Peep are under Audio (provided by StyXmtr).
                RowLayout {
                    objectName: "txColumns"
                    visible: root.shown === "tx"
                    spacing: 16
                    // In the data modes nothing here has an effect except CW WPM, as under
                    // Audio (DESIGN.md 6.6).
                    HoverHandler { id: columnsHover }
                    ToolTip.visible: root.radio.dataAudio && columnsHover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Datenmodi: ohne Wirkung, der Ton geht unbearbeitet hinaus")
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        enabled: !root.radio.dataAudio
                        opacity: root.radio.dataAudio ? 0.55 : 1.0
                        CtlCheck {
                            uniform: true
                            label: qsTr("Kompressor")
                            labelWidth: root.compactLabel
                            value: !!root.txValue("compressor", true)
                            available: root.txUsable && root.hasTx("compressor")
                            onToggled: on => root.tx.setTx("compressor", on)
                        }
                        // Compression below the compressor.
                        CtlSlider {
                            objectName: "compLevelSlider"
                            uniform: true
                            label: qsTr("Kompression")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: 1; to: 10
                            value: root.txValue("comp_level", 6)
                            available: root.txUsable && root.hasTx("comp_level")
                            onMoved: v => root.tx.setTx("comp_level", Math.round(v))
                        }
                    }
                    // Column 2: clipping, clip to envelope.
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        enabled: !root.radio.dataAudio
                        opacity: root.radio.dataAudio ? 0.55 : 1.0
                        CtlSlider {
                            uniform: true
                            label: qsTr("Clipping")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: 0; to: 10; unit: "dB"
                            value: root.txValue("tx_clip", 6)
                            available: root.txUsable && root.hasTx("tx_clip")
                            onMoved: v => root.tx.setTx("tx_clip", Math.round(v))
                        }
                        CtlCheck {
                            uniform: true
                            label: qsTr("Clip auf Hüllkurve")
                            labelWidth: root.compactLabel
                            value: !!root.txValue("tx_clip_envelope", true)
                            available: root.txUsable && root.hasTx("tx_clip_envelope")
                            onToggled: on => root.tx.setTx("tx_clip_envelope", on)
                        }
                    }
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        enabled: !root.radio.dataAudio
                        opacity: root.radio.dataAudio ? 0.55 : 1.0
                        CtlChoice {
                            uniform: true
                            objectName: "tbwChoice"
                            prefix: "TBW "
                            options: [["wide", "WIDE"], ["mid", "MID"], ["narrow", "NAR"]]
                            value: root.txValue("tbw", "wide")
                            available: root.txUsable && root.hasTx("tbw")
                            onChosen: v => root.tx.setTx("tbw", v)
                        }
                        CtlSlider {
                            uniform: true
                            label: qsTr("Präsenz")
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: -6; to: 10; stepSize: 0.5; decimals: 1; signed: true; unit: " dB"
                            value: root.txValue("tx_presence", 6)
                            available: root.txUsable && root.hasTx("tx_presence")
                            onMoved: v => root.tx.setTx("tx_presence", v)
                        }
                        CtlChoice {
                            uniform: true
                            objectName: "highpassChoice"
                            prefix: "High-pass "
                            options: [["0", "0 Hz (off)"], ["100", "100 Hz"], ["150", "150 Hz"],
                                      ["200", "200 Hz"], ["250", "250 Hz"], ["300", "300 Hz"]]
                            value: root.txValue("tx_highpass", "150")
                            available: root.txUsable && root.hasTx("tx_highpass")
                            onChosen: v => root.tx.setTx("tx_highpass", v)
                        }
                    }
                    // Column 4: speed of the CW key (also with FTDI), only when one is enabled.
                    // Applies immediately in the keyer, remembered in StyXmtr and in the ESP32.
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        visible: root.radio.cwKeyer.port !== "" || root.radio.cwPaddle.port !== ""
                        CtlSlider {
                            objectName: "cwWpmSlider"
                            uniform: true
                            label: "CW WPM"
                            labelWidth: root.compactLabel; sliderWidth: root.compactSlider; valueWidth: root.compactValue
                            from: 5; to: 60
                            value: root.radio.cwKeyer.wpm
                            onMoved: v => root.radio.cwKeyer.wpm = Math.round(v)
                        }
                    }
                }
                // Transmit hint below the columns instead of as a column of its own - this way
                // the row does not wrap even with the hint. Microphone, gain and VOX are in
                // the Audio area, the transmit button is PTT in the sidebar.
                Label {
                    id: transmitNote
                    objectName: "transmitNote"
                    visible: root.shown === "tx" && text !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: root.txUsable ? Theme.warn : Theme.dim
                    font.pixelSize: 12
                    text: root.tx && root.tx.micMissing !== ""
                          ? qsTr("Mikrofon „%1“ nicht gefunden. Senden ist gesperrt, bis es wieder da ist oder im Bereich Audio ein anderes gewählt ist.").arg(root.tx.micMissing)
                          : root.tx && root.tx.note !== "" ? root.tx.note
                          : (root.tx && !root.tx.allowed ? (root.radio.activeRadio.receiver ? qsTr("Senden gesperrt: Das Radio ist ein Empfänger.") : qsTr("Senden gesperrt - StyXmtr ohne --no-tx starten")) : "")
                }

                // -- Mode ------------------------------------------------------
                Flow {
                    visible: root.shown === "mode"
                    Layout.fillWidth: true
                    spacing: 28
                    Repeater {
                        model: [["LSB", "LSB-D", "USB", "USB-D"], ["AM", "FM", "WFM"], ["CW", "CW-R", "CW-D", "CW-R-D"]]
                        delegate: ColumnLayout {
                            spacing: 6 // like the buttons on the right
                            required property var modelData
                            Layout.alignment: Qt.AlignTop
                            Repeater {
                                model: parent.modelData.filter(m => root.radio.modes.indexOf(m) >= 0)
                                delegate: Button {
                                    required property string modelData
                                    text: modelData === "FM" ? "N-FM" : modelData
                                    implicitWidth: 96
                                    checkable: true
                                    checked: root.radio.mode === modelData
                                    highlighted: checked
                                    enabled: root.usable
                                    onClicked: root.radio.setMode(modelData)
                                }
                            }
                        }
                    }
                }

                // -- FreeDV ----------------------------------------------------
                // Three columns side by side: mode buttons, status with the hint
                // wrapped to its column, the received callsigns in the rest.
                RowLayout {
                    visible: root.shown === "freedv"
                    Layout.fillWidth: true
                    spacing: 28
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Repeater {
                            model: [["RADE", "RADE"], ["RADE2", "RADE V2"]]
                            delegate: Button {
                                required property var modelData
                                text: modelData[1]
                                implicitWidth: 96
                                checkable: true
                                checked: root.radio.mode === modelData[0]
                                highlighted: checked
                                enabled: root.usable
                                onClicked: root.radio.setMode(modelData[0])
                            }
                        }
                        // The catching aid of RADE V2; V1 does not say which way it is off.
                        Button {
                            objectName: "radeCatch"
                            text: "AFC"
                            implicitWidth: 96
                            checked: root.radio.radeCatch
                            highlighted: checked
                            enabled: root.usable && root.radio.mode === "RADE2"
                            onClicked: root.radio.radeCatch = !root.radio.radeCatch
                            HoverHandler { id: radeCatchHover }
                            ToolTip.visible: radeCatchHover.hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("RADE V2: Liegt das Signal zu weit daneben, springt der Empfang einmal um 60 Hz dorthin. Rastet nichts ein, geht es zurück. VFO und Sender bleiben stehen.")
                        }
                    }
                    ColumnLayout {
                        id: radeStatusColumn
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: 220
                        Layout.maximumWidth: 220
                        readonly property var r: root.radio.rade || ({})
                        RowLayout {
                            spacing: 6
                            Rectangle {
                                implicitWidth: 10; implicitHeight: 10; radius: 5
                                color: parent.parent.r.sync ? Theme.good : Theme.warn
                            }
                            Label {
                                objectName: "radeText"
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: Theme.text
                                readonly property var r: parent.parent.r
                                // V2 sees a signal more than 31 Hz off and says which way to
                                // tune (USB: audio too high means the VFO goes up).
                                text: (r.version === 2 ? "RADE V2" : "RADE") + "  "
                                      + (r.active !== true ? "–"
                                         : r.sync ? root.signedHz(r.freq_offset_hz, 1) + " · " + Theme.num(r.snr_db, 1) + " dB"
                                                    + (r.callsign ? " · " + r.callsign : "")
                                         : r.mistune > 0 ? qsTr("verstimmt, VFO höher")
                                         : r.mistune < 0 ? qsTr("verstimmt, VFO tiefer")
                                         : qsTr("sucht") + (r.callsign ? " · " + qsTr("zuletzt %1").arg(r.callsign) : ""))
                            }
                        }
                        Label {
                            objectName: "radeHint"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.dim
                            font.pixelSize: 12
                            text: qsTr("RADE ist digitale Sprache (FreeDV). Beide Seiten brauchen dieselbe Fassung, V1 oder V2.")
                        }
                    }
                    // The callsigns RADE V2 received, with time (UTC) and the station's
                    // dial frequency, newest at the bottom, like Transcription.
                    ColumnLayout {
                        objectName: "radeHeardBox"
                        spacing: 6
                        Layout.alignment: Qt.AlignTop
                        Layout.fillWidth: true
                        Layout.minimumWidth: 240
                        Layout.maximumWidth: 480
                        readonly property var lines: root.radio.radeHeard || []
                        RowLayout {
                            spacing: 10
                            Label { text: "UTC"; color: Theme.dim; Layout.preferredWidth: 40 }
                            Label { text: "kHz"; color: Theme.dim; Layout.preferredWidth: radeKhzMetrics.width; horizontalAlignment: Text.AlignRight }
                            Label { text: qsTr("Rufzeichen"); color: Theme.dim; Layout.fillWidth: true }
                            Button {
                                objectName: "radeHeardClear"
                                text: "Clear"
                                implicitWidth: 70
                                enabled: parent.parent.lines.length > 0
                                onClicked: root.radio.clearRadeHeard()
                            }
                        }
                        TextMetrics { id: radeKhzMetrics; font.family: Fonts.mono; text: "10.489.999,9" }
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 120
                            color: "transparent"
                            border.color: Theme.border
                            ListView {
                                id: radeHeardList
                                objectName: "radeHeardList"
                                anchors.fill: parent
                                anchors.margins: 6
                                clip: true
                                spacing: 2
                                model: parent.parent.lines
                                // Follows the newest line unless scrolled up by hand.
                                property bool follow: true
                                onMovementEnded: follow = atYEnd
                                onCountChanged: if (follow) Qt.callLater(positionViewAtEnd)
                                ScrollBar.vertical: ScrollBar {
                                    policy: radeHeardList.contentHeight > radeHeardList.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                                }
                                delegate: RowLayout {
                                    required property var modelData
                                    width: ListView.view.width - 12
                                    spacing: 10
                                    Label { text: modelData.utc || ""; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 40 }
                                    Label {
                                        text: Theme.num(modelData.frequencyHz / 1000, 1)
                                        color: Theme.text; font.family: Fonts.mono
                                        Layout.preferredWidth: radeKhzMetrics.width
                                        horizontalAlignment: Text.AlignRight
                                    }
                                    Label { text: modelData.callsign; color: Theme.text; font.bold: true; Layout.fillWidth: true }
                                }
                                Label {
                                    anchors.centerIn: parent
                                    visible: radeHeardList.count === 0
                                    color: Theme.dim
                                    text: qsTr("Noch kein Rufzeichen (nur RADE V2)")
                                }
                            }
                        }
                    }
                }

                // -- Band scope ------------------------------------------------
                // Three groups with headings like "Instruments": what applies to both,
                // only to the waterfall, only to the spectrum.
                Flow {
                    visible: root.shown === "scope"
                    Layout.fillWidth: true
                    spacing: 28
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Label { objectName: "scopeGroupBoth"; text: qsTr("Bandscope"); color: Theme.dim; font.bold: true }
                        CtlChoice {
                            uniform: true
                            objectName: "scopeWindowChoice"; prefix: "Window "
                            options: [["hann", "Hann"], ["blackman_harris", "Black.-Harris"],
                                      ["youssef_touil", "Youssef-Touil"], ["kaiser_bessel", "Kaiser-Bessel"]]
                            value: root.scopeValue("scope_window", "hann")
                            available: root.usable && root.hasScope("scope_window")
                            onChosen: v => root.radio.setScope("scope_window", v)
                        }
                        // Colour scheme for band scope, detail, AF, MM beacon and S-Plot.
                        // Applies to the screen, not to the rig: always selectable.
                        // The built-in schemes, then the own ones by name (scope_schemes.h).
                        // A choice whose scheme is gone shows StyXmtr Def#1, which then applies.
                        CtlChoice {
                            uniform: true
                            objectName: "scopeColorsChoice"; prefix: "Colors "
                            options: ScopeSchemes.builtins.map(b => [b.value, b.text]).concat(
                                ScopeSchemes.names.map(n => ["user:" + n, n]))
                            value: indexOfValue(Theme.store.scopeColors) >= 0 ? Theme.store.scopeColors : "def1"
                            onChosen: v => Theme.store.scopeColors = v
                        }
                    }
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Label { objectName: "scopeGroupWaterfall"; text: qsTr("Wasserfall"); color: Theme.dim; font.bold: true }
                        CtlChoice {
                            uniform: true
                            prefix: "Speed "
                            options: [["fast", "fast"], ["mid", "medium"], ["slow", "slow"]]
                            value: root.scopeValue("scope_speed", "mid")
                            available: root.usable && root.hasScope("scope_speed")
                            onChosen: v => root.radio.setScope("scope_speed", v)
                        }
                        // Colour map: by itself (noise in the lower part, signals bright)
                        // or exactly ref. level and range. Applies to the screen only:
                        // the large waterfall, Detail and AF.
                        CtlChoice {
                            uniform: true
                            objectName: "waterfallLevelsChoice"; prefix: "Levels "
                            options: [["auto", "Auto"], ["fixed", "Ref/Range"]]
                            value: Theme.store.waterfallLevels
                            onChosen: v => Theme.store.waterfallLevels = v
                            ToolTip.visible: levelsHover.hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Auto: Skala passt sich an, Rauschen bleibt dunkel, Signale hell. Ref/Range: wie das Spektrum. Auch für Detail und NF")
                            HoverHandler { id: levelsHover }
                        }
                    }
                    // Spectrum in three columns: Resolution and Smoothing, then Peak,
                    // Peak label and Unit, then Max hold with smoothed.
                    ColumnLayout {
                        spacing: 6 // like the buttons on the right
                        Layout.alignment: Qt.AlignTop
                        Label { objectName: "scopeGroupSpectrum"; text: qsTr("Spektrum"); color: Theme.dim; font.bold: true }
                        RowLayout {
                            spacing: 28 // as between the groups
                            ColumnLayout {
                                spacing: 6 // like the buttons on the right
                                Layout.alignment: Qt.AlignTop
                                CtlChoice {
                                    uniform: true
                                    objectName: "scopeResolutionChoice"; prefix: "Resolution "
                                    options: [["coarse", "coarse"], ["mid", "medium"], ["fine", "fine"],
                                              ["vfine", "very fine"]]
                                    value: root.scopeValue("scope_resolution", "mid")
                                    available: root.usable && root.hasScope("scope_resolution")
                                    onChosen: v => root.radio.setScope("scope_resolution", v)
                                }
                                // Curve smoothing. Applies to all spectra, including
                                // the detail view.
                                CtlChoice {
                                    uniform: true
                                    objectName: "smoothingChoice"
                                    prefix: "Smoothing "
                                    options: [["off", "Off"], ["low", "low"], ["mid", "medium"], ["high", "high"]]
                                    value: Theme.store.smoothing
                                    onChosen: v => Theme.store.smoothing = v
                                    ToolTip.visible: smoothingHover.hovered
                                    ToolTip.delay: 600
                                    ToolTip.text: qsTr("Gleitende Mittelung der Spektrumkurve: Rauschboden ruhig, Signale sofort sichtbar (nicht im Wasserfall, gilt für alle Spektren)")
                                    HoverHandler { id: smoothingHover }
                                }
                            }
                            ColumnLayout {
                                spacing: 6 // like the buttons on the right
                                Layout.alignment: Qt.AlignTop
                                CtlChoice {
                                    uniform: true
                                    prefix: "Peak "
                                    options: [["off", "Off"], ["3", "3"], ["5", "5"], ["7", "7"]]
                                    value: root.scopeValue("scope_peaks", "off")
                                    available: root.usable && root.hasScope("scope_peaks")
                                    onChosen: v => root.radio.setScope("scope_peaks", v)
                                }
                                CtlChoice {
                                    uniform: true
                                    prefix: "Peak label "
                                    options: [[0, "Symbol"], [1, "S"], [2, "dBm"], [3, "dBµV"], [4, "Frequency"]]
                                    value: root.peakLabel
                                    onChosen: v => root.peakLabelChosen(v)
                                }
                                CtlChoice {
                                    uniform: true
                                    objectName: "unitChoice"
                                    prefix: "Unit "
                                    options: [["s", "S"], ["dbm", "dBm"], ["dbuv", "dBµV"]]
                                    value: root.unit
                                    available: root.levelReference
                                    onChosen: v => root.unitChosen(v)
                                    ToolTip.visible: unitHover.hovered && !root.levelReference
                                    ToolTip.text: root.b.direct ? qsTr("S9 unter 144 MHz undefiniert")
                                                                : qsTr("Nur bei eingerasteter Bake (S9-Referenz)")
                                    HoverHandler { id: unitHover }
                                }
                            }
                            ColumnLayout {
                                spacing: 6 // like the buttons on the right
                                Layout.alignment: Qt.AlignTop
                                // Max hold as on the IC-7300. Selecting it again clears
                                // the line (CtlChoice also reports the same value).
                                CtlChoice {
                                    uniform: true
                                    objectName: "maxHoldChoice"
                                    prefix: "Max hold "
                                    options: [[0, "Off"], [3000, "3 s"], [10000, "10 s"], [30000, "30 s"], [-1, "Permanent"]]
                                    value: root.maxHold
                                    onChosen: v => root.maxHoldChosen(v)
                                    ToolTip.visible: maxHoldHover.hovered
                                    ToolTip.delay: 600
                                    ToolTip.text: qsTr("Peak Hold (erneut wählen = löschen)")
                                    HoverHandler { id: maxHoldHover }
                                }
                                // Below: whether max hold uses the smoothing of the spectrum.
                                // Off by default; disabled without max hold.
                                CtlCheck {
                                    uniform: true
                                    objectName: "maxHoldSmoothed"
                                    label: qsTr("Max Hold geglättet")
                                    value: root.maxHoldSmoothed
                                    available: root.maxHold !== 0
                                    onToggled: on => root.maxHoldSmoothedChosen(on)
                                    ToolTip.visible: smoothHover.hovered
                                    ToolTip.delay: 600
                                    ToolTip.text: qsTr("Max Hold folgt der Spektrumglättung, sonst ungeglättet")
                                    HoverHandler { id: smoothHover }
                                }
                            }
                        }
                    }
                }

                // -- Band ------------------------------------------------------
                ColumnLayout {
                    visible: root.shown === "band"
                    spacing: 6
                    Repeater {
                        model: Choices.bands(root.b, root.lastQo100Hz)
                        delegate: Button {
                            required property var modelData
                            text: modelData.label
                            implicitWidth: 120
                            checkable: true
                            checked: root.b.band === modelData.key
                            highlighted: checked
                            enabled: root.vfoUsable
                            onClicked: root.radio.setFrequency(modelData.start_hz)
                        }
                    }
                    Label {
                        visible: root.b.band === "general" || !!root.b.receive_only
                        color: Theme.dim
                        font.pixelSize: 12
                        text: root.b.receive_only && root.b.band !== "general" ? qsTr("Auf diesem Band nur Empfang.") : qsTr("Außerhalb der Bänder: nur Empfang.")
                    }
                }

                // -- Beacon synchronisation ------------------------------------
                // Use the width of the main waterfall: beacon waterfall and offset plot
                // grow with it, equally wide, the status list keeps its width.
                RowLayout {
                    visible: root.shown === "beacon"
                    Layout.fillWidth: true
                    spacing: 20

                    // Beacon waterfall: a click fixes the beacon, Auto releases it.
                    ColumnLayout {
                        id: beaconCol
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: 3
                        readonly property var bv: root.radio.beaconView || ({})
                        readonly property real low: bv.low_hz || 0
                        readonly property real high: bv.high_hz || 0
                        Label { id: beaconTitle; text: qsTr("Mittlere Bake"); color: Theme.dim }
                        // Waterfall and label band together, without spacing: 150 high
                        // like the offset plot next to it.
                        ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Trace {
                            objectName: "beaconTrace"
                            smoothing: Theme.smoothing; colors: Theme.scopeColors
                            Layout.fillWidth: true
                            // The offset plot keeps 18 of its 150 for the time axis.
                            implicitHeight: 150 - edgeBand.height
                            points: beaconCol.bv.points || ""
                            maxLevel: 160
                            marker: beaconCol.high > beaconCol.low ? (beaconCol.bv.beacon_hz - beaconCol.low) / (beaconCol.high - beaconCol.low) : -1
                            markerDashed: true
                            // Centre frequency in red like the VFO line in the main waterfall.
                            centerColor: "#ff503c"
                            split: 0.5 // spectrum and waterfall half each
                            MouseArea {
                                anchors.fill: parent
                                enabled: beaconCol.high > beaconCol.low
                                onClicked: function (mouse) {
                                    const col = beaconCol
                                    root.radio.pinBeacon(col.low + mouse.x / width * (col.high - col.low), col.bv.offset_hz || 0)
                                }
                            }
                        }
                        // Below the waterfall like the time axis of the offset plot: the
                        // lower edge on the left, the upper on the right, the hint in the
                        // middle, 11 px dim on the window background.
                        Item {
                            id: edgeBand
                            objectName: "beaconEdges"
                            Layout.fillWidth: true
                            implicitHeight: 18
                            readonly property var col: beaconCol
                            readonly property bool known: col.high > col.low
                            Label {
                                id: edgeLow
                                x: 0.5
                                y: parent.height - 4 - baselineOffset
                                color: Theme.dim
                                font.pixelSize: 11
                                text: edgeBand.known ? root.kHzText(edgeBand.col.low - edgeBand.col.bv.beacon_hz) + " kHz" : ""
                            }
                            Label {
                                objectName: "beaconHint"
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: parent.height - 4 - baselineOffset
                                width: Math.max(0, Math.min(implicitWidth, parent.width - 2 * Math.max(edgeLow.width, edgeHigh.width) - 12))
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                color: Theme.dim
                                font.pixelSize: 11
                                text: qsTr("Ein Klick auf die Bake legt sie fest, wenn die Suche danebenliegt.")
                            }
                            Label {
                                id: edgeHigh
                                anchors.right: parent.right
                                anchors.rightMargin: 0.5
                                y: parent.height - 4 - baselineOffset
                                color: Theme.dim
                                font.pixelSize: 11
                                text: edgeBand.known ? root.kHzText(edgeBand.col.high - edgeBand.col.bv.beacon_hz) + " kHz" : ""
                            }
                        }
                        }
                        RowLayout {
                            Label {
                                color: Theme.text
                                text: root.bc.pinned ? qsTr("Manuell") : qsTr("Auto")
                            }
                            Button {
                                text: "Auto"
                                enabled: !!root.bc.pinned
                                onClicked: root.radio.unpinBeacon()
                            }
                            Button {
                                objectName: "beaconTextButton"
                                text: "Decode"
                                enabled: root.radio.beaconText.frames_uncoded !== undefined
                                onClicked: root.decodeRequested()
                            }
                        }
                    }

                    // Offset over time.
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: 3
                        Label { text: qsTr("Versatz"); color: Theme.dim }
                        LinePlot {
                            Layout.fillWidth: true
                            implicitHeight: 150
                            objectName: "offsetPlot"
                            samples: root.offsetSamples
                            scopeStyle: true
                            // Like the S-Plot: trace and fill (gradient, solid, line) of
                            // the band scope's colour scheme (17 Dec 2026).
                            spectrumStyle: true
                            labelsInside: true // Y values inside the plot area
                            minutes: offsetStore.minutes
                            label: v => Theme.num(v, 1)
                        }
                        CtlChoice {
                            uniform: true
                            objectName: "offsetMinutes"
                            labelWidth: -1 // choice close to the label
                            label: qsTr("Zeitraum")
                            boxWidth: 100
                            options: [[5, "5 min"], [15, "15 min"], [60, "60 min"]]
                            value: offsetStore.minutes
                            onChosen: v => offsetStore.minutes = v
                        }
                    }

                    ColumnLayout {
                    objectName: "beaconState"
                    Layout.alignment: Qt.AlignTop
                    // Top-aligned with the beacon waterfall, not with its heading.
                    Layout.topMargin: beaconTitle.implicitHeight + 3
                    Layout.fillWidth: false
                    spacing: 6
                    GridLayout {
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 3
                        Label {
                            text: qsTr("Zustand")
                            color: Theme.dim
                            // As wide as the longest label, even when fine tracking
                            // or quality are still missing.
                            Layout.preferredWidth: Math.max(implicitWidth, stateMetrics.advanceWidth(qsTr("Feinnachführung")),
                                                            stateMetrics.advanceWidth(qsTr("Trägerabstand"))) + 2
                        }
                        RowLayout {
                            // Fixed width for the longest entry: otherwise the column
                            // changes its width with the content, and the waterfall and
                            // offset plot next to it jump.
                            FontMetrics { id: stateMetrics }
                            Layout.preferredWidth: 16 + Math.max(
                                stateMetrics.advanceWidth(qsTr("verloren, gehalten") + "  ·  " + qsTr("festgelegt")),
                                stateMetrics.advanceWidth(qsTr("gerastet") + "  ·  " + qsTr("festgelegt")),
                                stateMetrics.advanceWidth("−9999,9 Hz/min"),
                                stateMetrics.advanceWidth("−99999,9 Hz  ·  " + qsTr("Korrektur aus")),
                                stateMetrics.advanceWidth(qsTr("eingerastet")),
                                stateMetrics.advanceWidth(qsTr("Korrektur deaktiviert") + "  ·  " + qsTr("festgelegt")))
                            objectName: "beaconStateValue"
                            spacing: 6
                            Rectangle {
                                implicitWidth: 10; implicitHeight: 10; radius: 5
                                color: root.bc.correction === false ? Theme.dim : root.bc.locked ? Theme.good : Theme.warn
                            }
                            Label {
                                objectName: "beaconStateText"
                                color: Theme.text
                                text: (root.bc.correction === false ? qsTr("Korrektur deaktiviert") : root.beaconState(root.bc.lock))
                                      + (root.bc.pinned ? "  ·  " + qsTr("festgelegt") : "")
                            }
                            Item { Layout.fillWidth: true } // dot and text stay together on the left
                        }
                        Label { text: qsTr("Versatz"); color: Theme.dim }
                        // Beacon correction off: measured, but not applied.
                        Label {
                            objectName: "beaconOffsetValue"
                            color: Theme.text
                            text: root.bc.offset_hz === undefined ? "–"
                                  : root.signedHz(root.bc.offset_hz, 1)
                                    + (root.bc.correction === false ? "  ·  " + qsTr("Korrektur aus") : "")
                        }
                        Label { text: qsTr("Drift"); color: Theme.dim }
                        Label {
                            color: Theme.text
                            text: root.bc.drift_hz_s === undefined ? "–"
                                  : Theme.num((root.bc.drift_hz_s * 60), 1) + " Hz/min"
                        }
                        Label { text: qsTr("Trägerabstand"); color: Theme.dim }
                        Label { color: Theme.text; text: root.bc.snr_db == null ? "–" : Theme.num(root.bc.snr_db, 1) + " dB" }
                        Label { text: qsTr("Güte"); visible: root.bc.confidence !== undefined; color: Theme.dim }
                        Label {
                            visible: root.bc.confidence !== undefined
                            color: Theme.text
                            text: Theme.num((root.bc.confidence || 0), 2)
                        }
                        Label { text: qsTr("Feinnachführung"); visible: root.bc.pll_locked !== undefined; color: Theme.dim }
                        Label {
                            visible: root.bc.pll_locked !== undefined
                            color: Theme.text
                            text: root.bc.pll_locked ? qsTr("eingerastet") : qsTr("wartet")
                        }
                        Label { text: qsTr("Messungen"); color: Theme.dim }
                        Label { color: Theme.text; text: root.bc.measurements === undefined ? "–" : String(root.bc.measurements) }
                    }
                    }
                }

                // -- MM beacon: after PlutoTRX/LogRunner (MmBeaconPanel.qml) ---------
                MmBeaconPanel {
                    objectName: "mmBeaconPanel"
                    visible: root.shown === "mmbeacon"
                    Layout.fillWidth: true
                    radio: root.radio
                }
            }
        }
    }
}
