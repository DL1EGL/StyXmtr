// The Audio area as a mixing desk: on top, in one row, the headings Microphone,
// Equalizer, VOX as well as RX-Mute, Roger-Peep and CW-ID, below them the
// buttons, then vertical faders - VU meter next to the gain, Low Cut and eleven
// bands as in LogRunner's audio assignment, the three VOX faders, mute depth and
// the levels of Roger and CW ID.
// The presets sit below the equalizer.
// VOX to the right of the equalizer, RX-Mute and Roger-Peep to the right of the VOX:
// both are provided by StyXmtr, not by the Pluto - that is why they are here and
// not under Transmit.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property var tx
    // USB-D, LSB-D, CW-D, CW-R-D: the audio of the data program goes out unprocessed, so
    // nothing here has an effect but the VU meter. Disabled and dimmed (DESIGN.md 6.6).
    property bool dataMode: false
    readonly property real shade: dataMode ? 0.55 : 1.0
    HoverHandler { id: panelHover }
    ToolTip.visible: dataMode && panelHover.hovered
    ToolTip.delay: 600
    ToolTip.text: qsTr("Datenmodi: ohne Wirkung, der Ton geht unbearbeitet hinaus")
    readonly property bool txUsable: !!tx && tx.available
    readonly property var txSettings: tx ? tx.settings : ({})
    function txValue(key, fallback) {
        const value = txSettings[key]
        return value === undefined ? fallback : value
    }
    function hasTx(key) { return txSettings[key] !== undefined }
    // "off", "quindar" (button Roger beep) or "cw_id" (button CW ID).
    readonly property var peep: txSettings.roger_peep
    spacing: 0

    // VU as in LogRunner (meterScale.audioSegments): 15 segments of 3 dB from -45
    // to 0 dBFS, green up to -18, orange up to -6, red above.
    readonly property int vuSegments: 15
    readonly property real vuFloorDb: -45
    // Height of the vertical faders: as high as the VU meter (15 x 9 px).
    readonly property int stripHeight: vuSegments * 9 - 1
    readonly property int valueRowHeight: 14 // value row above VU and faders
    function bandText(hz) { return hz >= 1000 ? Theme.num((hz / 1000), hz % 1000 ? 2 : 0).replace(/0$/, "") + "k" : String(hz) }

    // A vertical fader as on a mixing desk: value on top, name below.
    // Double-click resets to the default (reset).
    component Strip: ColumnLayout {
        id: strip
        property string valueText
        property string name
        property string sliderName
        property real from: 0
        property real to: 100
        property real stepSize: 1
        property real value: 0
        property bool active: true
        property string tip
        signal moved(real value)
        signal reset()
        spacing: 1
        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredHeight: root.valueRowHeight // same height as above the VU
            verticalAlignment: Text.AlignBottom
            font.pixelSize: 10
            color: Theme.dim
            text: strip.valueText
        }
        Slider {
            objectName: strip.sliderName
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 30
            implicitHeight: root.stripHeight
            orientation: Qt.Vertical
            from: strip.from
            to: strip.to
            stepSize: strip.stepSize
            snapMode: Slider.SnapAlways
            wheelEnabled: true // mouse wheel: one step per notch
            enabled: strip.active
            value: strip.value
            onMoved: strip.moved(value)
            ToolTip.visible: hovered && strip.tip !== ""
            ToolTip.delay: 600
            ToolTip.text: strip.tip
            TapHandler { onDoubleTapped: strip.reset() }
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            font.pixelSize: 10
            color: Theme.text
            text: strip.name
        }
    }

    GridLayout {
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: false // otherwise the preset buttons would stretch across the full width
        columns: 4
        columnSpacing: 28 // between the groups, as in the Bandscope section
        rowSpacing: 6

        // -- Row 1: headings ---------------------------------------------------
        Label { text: qsTr("Mikrofon"); color: Theme.dim; font.bold: true }
        Label { text: qsTr("Equalizer, ±12 dB"); color: Theme.dim; font.bold: true }
        Label { text: "VOX"; color: Theme.dim; font.bold: true }
        // One heading each, left-aligned above its button (previously
        // "RX-Mute und Roger-Peep" as one heading).
        RowLayout {
            objectName: "muteRogerHeadings"
            Layout.alignment: Qt.AlignLeft
            Layout.fillWidth: false
            spacing: 6 // like the button row
            Label {
                objectName: "rxMuteHeading"
                Layout.preferredWidth: rxMuteButton.width
                Layout.minimumWidth: rxMuteButton.width
                Layout.maximumWidth: rxMuteButton.width
                wrapMode: Text.WordWrap // wider system font (Pi): wrap instead of overflowing
                text: qsTr("RX-Mute"); color: Theme.dim; font.bold: true
            }
            Label {
                objectName: "rogerPeepHeading"
                Layout.preferredWidth: rogerPeepButton.width
                Layout.minimumWidth: rogerPeepButton.width
                Layout.maximumWidth: rogerPeepButton.width
                wrapMode: Text.WordWrap // wider system font (Pi): wrap instead of overflowing
                text: qsTr("Roger-Peep"); color: Theme.dim; font.bold: true
            }
            Label {
                objectName: "cwIdHeading"
                Layout.preferredWidth: cwIdButton.width
                Layout.minimumWidth: cwIdButton.width
                Layout.maximumWidth: cwIdButton.width
                wrapMode: Text.WordWrap // wider system font (Pi): wrap instead of overflowing
                text: qsTr("CW-ID"); color: Theme.dim; font.bold: true
            }
        }

        // -- Row 2: buttons ----------------------------------------------------
        Button {
            objectName: "micBoostButton"
            enabled: !root.dataMode
            opacity: root.shade
            text: "+20 dB"
            checkable: true
            checked: root.tx ? root.tx.micBoost : false
            highlighted: checked
            onClicked: root.tx.micBoost = checked
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("+20 dB Mic-Boost (vor EQ)")
        }
        // EQ on/off and the presets to its right.
        // The row is as wide as the faders below it: Monitor ends on the right
        // flush with 3,15k, the preset selection fills the rest.
        RowLayout {
            objectName: "eqButtonRow"
            enabled: !root.dataMode
            opacity: root.shade
            Layout.fillWidth: true
            spacing: 6
            Button {
                objectName: "eqButton"
                text: "EQ"
                checkable: true
                checked: root.tx ? root.tx.eqOn : false
                highlighted: checked
                onClicked: root.tx.eqOn = checked
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("EQ ein/aus, Mikro → Sender")
            }
            // Presets as in LogRunner's desk: recall, save under a name,
            // delete; "Flat" is built in.
            ComboBox {
                id: presetBox
                objectName: "eqPresetBox"
                // Release the focus after choosing, so that the arrow keys tune again
                // (same as CtlChoice).
                popup.onClosed: focus = false
                Layout.fillWidth: true
                implicitWidth: 150
                model: root.tx ? root.tx.eqPresets : []
                displayText: currentIndex >= 0 ? currentText : "– Preset –"
                // The preset currently in effect (remembered across restarts); after a
                // manual change back to "– Preset –".
                currentIndex: root.tx ? model.indexOf(root.tx.eqPreset) : -1
                onActivated: index => {
                    root.tx.loadEqPreset(model[index])
                    presetName.text = model[index]
                // The selection sets currentIndex itself and would break the binding.
                    currentIndex = Qt.binding(() => root.tx ? model.indexOf(root.tx.eqPreset) : -1)
                }
            }
            // Monitor to the right of the presets: listen to the microphone with EQ on
            // the speaker and adjust it without transmitting.
            Button {
                objectName: "micMonitorButton"
                text: "Monitor"
                checkable: true
                checked: root.tx ? root.tx.micMonitor : false
                highlighted: checked
                onClicked: root.tx.micMonitor = checked
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Mikro mithören (nach NR, EQ, Gain), ohne zu senden. Kopfhörer nötig, sonst Rückkopplung")
            }
        }

        // VOX on/off like EQ; switches together with the button in the sidebar,
        // both are bound to tx.vox. As wide as threshold, delay and anti-VOX below it,
        // so that they are seen to belong together.
        Button {
            objectName: "voxPanelButton"
            Layout.fillWidth: true
            text: "VOX"
            checkable: true
            checked: root.tx ? root.tx.vox : false
            highlighted: checked
            enabled: !!root.tx && root.tx.available && !root.dataMode
            opacity: root.shade
            onClicked: root.tx.vox = checked
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("VOX an/aus (wie Seitenleiste)")
        }
        // RX-Mute and Roger-Peep on/off like VOX and EQ.
        RowLayout {
            objectName: "muteRogerButtons"
            enabled: !root.dataMode
            opacity: root.shade
            Layout.alignment: Qt.AlignLeft
            Layout.fillWidth: false
            spacing: 6
            Button {
                id: rxMuteButton
                objectName: "rxMuteButton"
                text: "RX Mute"
                checkable: true
                checked: !!root.txValue("tx_rx_mute", false)
                highlighted: checked
                enabled: root.txUsable && root.hasTx("tx_rx_mute")
                onClicked: root.tx.setTx("tx_rx_mute", checked)
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("RX beim Senden leiser (Ducking)")
            }
            Button {
                id: rogerPeepButton
                objectName: "rogerPeepButton"
                text: "Roger beep"
                // Quindar; the CW ID has its own button (since 19 Dec 2026), only
                // one of them at a time.
                readonly property bool on: root.peep === "quindar"
                checkable: true
                checked: on
                highlighted: on
                // No Roger-Peep with VOX.
                enabled: root.txUsable && root.hasTx("roger_peep") && !root.tx.vox
                onClicked: root.tx.setTx("roger_peep", on ? "off" : "quindar")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: root.tx && root.tx.vox ? qsTr("Kein Roger-Peep mit VOX")
                                                     : qsTr("Roger-Peep an/aus (Ton nach Loslassen der PTT, USB/LSB)")
            }
            // CW ID (requested by the author, 19 Dec 2026): the own callsign in
            // Morse at 650 Hz and the WPM of the CW key after releasing the PTT.
            Button {
                id: cwIdButton
                objectName: "cwIdButton"
                text: "CW ID"
                readonly property bool on: root.peep === "cw_id"
                readonly property bool hasCallsign: String(root.txValue("cw_id_text", "")) !== ""
                checkable: true
                checked: on
                highlighted: on
                enabled: root.txUsable && root.hasTx("cw_id_text") && !root.tx.vox && (hasCallsign || on)
                onClicked: root.tx.setTx("roger_peep", on ? "off" : "cw_id")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: root.tx && root.tx.vox ? qsTr("Keine CW-ID mit VOX")
                              : !hasCallsign ? qsTr("Keine CW-ID ohne Rufzeichen (Einstellungen > TRX-Steuerung)")
                              : qsTr("CW-ID an/aus (eigenes Rufzeichen in Morse nach Loslassen der PTT, USB/LSB)")
            }
        }

        // -- Row 3: vertical faders --------------------------------------------
        // Microphone: VU meter and the gain next to it.
        RowLayout {
            Layout.alignment: Qt.AlignTop
            spacing: 8
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                spacing: 1
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredHeight: root.valueRowHeight
                    verticalAlignment: Text.AlignBottom
                    color: Theme.dim
                    font.pixelSize: 10
                    text: root.tx && root.tx.micLevelDbfs > -120 ? Theme.num(root.tx.micLevelDbfs, 0) : "–"
                }
                // As in OBS (LogRunner): whole scale dimmed, deflection bright, the
                // highest recent deflection stays bright for 20 s (PeakHold). Boxes or
                // continuous and the inertia as for the instruments (MeterBar).
                MeterBar {
                    id: vu
                    objectName: "micVu"
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: 14
                    implicitHeight: root.stripHeight
                    vertical: true
                    readonly property real db: root.tx ? root.tx.micLevelDbfs : -120
                    segments: root.vuSegments
                    fraction: Math.max(0, Math.min(1, (db - root.vuFloorDb) / -root.vuFloorDb))
                    // Upper edge of step i (from the bottom): red above -6, yellow above -18 dBFS.
                    colorAt: function (step) {
                        const edgeDb = root.vuFloorDb + (step + 1) * (-root.vuFloorDb / root.vuSegments)
                        return edgeDb > -6 ? Theme.bad : edgeDb > -18 ? Theme.warn : Theme.good
                    }
                }
                Label { Layout.alignment: Qt.AlignHCenter; font.pixelSize: 10; color: Theme.text; text: "dBFS" }
            }
            Strip {
                enabled: !root.dataMode
                opacity: root.shade
                Layout.alignment: Qt.AlignTop
                sliderName: "micGainSlider"
                name: qsTr("Verstärkung")
                valueText: (root.tx ? Theme.num(root.tx.micGainDb, 0) : "0") + " dB"
                from: -20; to: 30; stepSize: 1
                value: root.tx ? root.tx.micGainDb : 0
                onMoved: v => root.tx.micGainDb = v
                onReset: root.tx.micGainDb = 0
            }
        }
        // Equalizer: Low Cut (50 Hz means off) and eleven bands.
        RowLayout {
            objectName: "micEq"
            Layout.alignment: Qt.AlignTop
            enabled: !root.dataMode
            opacity: root.tx && root.tx.eqOn && !root.dataMode ? 1.0 : 0.55
            spacing: 2
            Strip {
                sliderName: "eqLowCut"
                name: "Low"
                valueText: root.tx && root.tx.eqLowCut > 50 ? String(root.tx.eqLowCut) : qsTr("aus")
                from: 50; to: 300; stepSize: 10
                value: root.tx ? root.tx.eqLowCut : 50
                onMoved: v => root.tx.eqLowCut = Math.round(v)
                onReset: root.tx.eqLowCut = 50
            }
            // Vertical line between Low Cut and the bands as in LogRunner:
            // Low is not a band but a high-pass filter.
            Rectangle {
                objectName: "eqLowCutDivider"
                Layout.fillHeight: true
                Layout.leftMargin: 2
                Layout.rightMargin: 2
                implicitWidth: 1
                color: Theme.border
            }
            Repeater {
                model: root.tx ? root.tx.eqBands : []
                delegate: Strip {
                    required property int index
                    required property var modelData
                    readonly property real gain: root.tx ? Number(root.tx.eqGains[index]) : 0
                    sliderName: "eqBand" + index
                    name: root.bandText(modelData)
                    valueText: (gain > 0 ? "+" : "") + Theme.num(gain, gain % 1 ? 1 : 0)
                    from: -12; to: 12; stepSize: 0.5
                    value: gain
                    onMoved: v => root.tx.setEqGain(index, v)
                    onReset: root.tx.setEqGain(index, 0) // double-click: back to 0 dB
                }
            }
        }

        // VOX: threshold, delay, anti-VOX.
        RowLayout {
            objectName: "voxStrips"
            enabled: !root.dataMode
            opacity: root.shade
            Layout.alignment: Qt.AlignTop
            spacing: 8
            Strip {
                sliderName: "voxThreshold"
                name: qsTr("Schwelle")
                valueText: (root.tx ? Theme.num(root.tx.voxThresholdDbfs, 0) : "-35") + " dBFS"
                from: -70; to: 0; stepSize: 1
                value: root.tx ? root.tx.voxThresholdDbfs : -35
                active: root.txUsable
                tip: qsTr("VOX-Schwelle")
                onMoved: v => root.tx.voxThresholdDbfs = v
                onReset: root.tx.voxThresholdDbfs = -35
            }
            Strip {
                sliderName: "voxDelaySlider"
                name: qsTr("Delay")
                valueText: Theme.num((root.tx ? root.tx.voxDelayS : 0.6), 1) + " s"
                from: 0; to: 2; stepSize: 0.1
                value: root.tx ? root.tx.voxDelayS : 0.6
                active: root.txUsable
                tip: qsTr("PTT-Nachlauf nach letztem Laut")
                onMoved: v => root.tx.voxDelayS = v
                onReset: root.tx.voxDelayS = 0.6
            }
            Strip {
                sliderName: "antiVoxBox"
                name: "Anti-VOX"
                valueText: root.tx && root.tx.antiVoxLevel > 0 ? root.tx.antiVoxLevel + " %" : qsTr("aus")
                from: 0; to: 100; stepSize: 1
                value: root.tx ? root.tx.antiVoxLevel : 10
                active: root.txUsable
                tip: qsTr("Je höher, desto lauter muss das Mikro gegenüber dem Empfang sein (0 = aus)")
                onMoved: v => root.tx.antiVoxLevel = Math.round(v)
                onReset: root.tx.antiVoxLevel = 10
            }
        }
        // Mute depth and Roger-Peep level, each fader centred below its button
        // (otherwise "Pegel" would seem to belong to RX-Mute). Spacing and widths
        // as in the button row above.
        RowLayout {
            objectName: "muteRogerStrips"
            enabled: !root.dataMode
            opacity: root.shade
            Layout.alignment: Qt.AlignTop | Qt.AlignLeft
            spacing: 6
            Strip {
                Layout.preferredWidth: rxMuteButton.width
                Layout.minimumWidth: rxMuteButton.width
                sliderName: "rxMuteDepth"
                name: qsTr("Mute-Tiefe")
                valueText: Math.round(root.txValue("tx_rx_mute_depth", 100)) + " %"
                from: 0; to: 100; stepSize: 1
                value: root.txValue("tx_rx_mute_depth", 100)
                active: root.txUsable && root.hasTx("tx_rx_mute_depth")
                tip: qsTr("RX-Dämpfung beim Senden: 0 % = keine, 100 % = stumm")
                onMoved: v => root.tx.setTx("tx_rx_mute_depth", Math.round(v))
                onReset: root.tx.setTx("tx_rx_mute_depth", 100)
            }
            Strip {
                Layout.preferredWidth: rogerPeepButton.width
                Layout.minimumWidth: rogerPeepButton.width
                sliderName: "rogerLevel"
                name: qsTr("Peep-Pegel")
                // -10 dB as in the rig (dsp::kRogerLevelDefaultDb).
                valueText: Math.round(root.txValue("roger_level", -10)) + " dB"
                from: -60; to: 0; stepSize: 1
                value: root.txValue("roger_level", -10)
                active: root.txUsable && root.hasTx("roger_level")
                tip: qsTr("Roger-Peep-Lautstärke")
                onMoved: v => root.tx.setTx("roger_level", Math.round(v))
                onReset: root.tx.setTx("roger_level", -10)
            }
            Strip {
                Layout.preferredWidth: cwIdButton.width
                Layout.minimumWidth: cwIdButton.width
                sliderName: "cwIdLevel"
                name: qsTr("ID-Pegel")
                valueText: Math.round(root.txValue("cw_id_level", -10)) + " dB"
                from: -60; to: 0; stepSize: 1
                value: root.txValue("cw_id_level", -10)
                active: root.txUsable && root.hasTx("cw_id_level")
                tip: qsTr("CW-ID-Lautstärke")
                onMoved: v => root.tx.setTx("cw_id_level", Math.round(v))
                onReset: root.tx.setTx("cw_id_level", -10)
            }
        }

        // -- Row 4: Mic NR below level and gain, presets below the equalizer
        // Mic NR: removes background noise such as keyboard clatter, so that the
        // VOX no longer triggers on it.
        Button {
            objectName: "micNrButton"
            enabled: !root.dataMode
            opacity: root.shade
            Layout.alignment: Qt.AlignTop | Qt.AlignLeft
            text: "Mic NR"
            checkable: true
            checked: root.tx ? root.tx.micNr : false
            highlighted: checked
            onClicked: {
                root.tx.micNr = checked
                // If it did not work (ONNX Runtime missing), the button shows off again.
                checked = Qt.binding(() => root.tx ? root.tx.micNr : false)
            }
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: root.tx && root.tx.micNrNote !== ""
                          ? qsTr("Mic NR geht nicht: %1").arg(root.tx.micNrNote)
                          : qsTr("Mic NR: Störgeräusche entfernen (+32 ms Verzögerung)")
        }
        // Name, Save and Delete in one row below the equalizer.
        // Like the row above: Delete ends on the right flush with 3,15k, the
        // name field fills the rest.
        RowLayout {
            objectName: "eqPresetRow"
            enabled: !root.dataMode
            opacity: root.shade
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: true
            spacing: 6
            TextField {
                id: presetName
                objectName: "eqPresetName"
                Layout.fillWidth: true
                implicitWidth: 150
                placeholderText: qsTr("Name des Presets")
                onAccepted: saveButton.clicked()
            }
            Button {
                id: saveButton
                objectName: "eqPresetSave"
                text: "Save"
                // "Flat" is built in and cannot be overwritten.
                enabled: presetName.text.trim() !== "" && presetName.text.trim().toLowerCase() !== "flat"
                onClicked: {
                    const name = presetName.text.trim()
                    if (root.tx.saveEqPreset(name))
                        presetBox.currentIndex = root.tx.eqPresets.indexOf(name)
                }
            }
            Button {
                objectName: "eqPresetDelete"
                text: "Delete"
                enabled: presetBox.currentIndex > 0 // 0 is "Flat", built in
                onClicked: {
                    root.tx.deleteEqPreset(presetBox.currentText)
                    presetBox.currentIndex = -1
                }
            }
        }
    }
    Item { Layout.fillWidth: true }
}
