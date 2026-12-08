// The Audio area as a mixing desk: on top, in one row, the headings Microphone,
// Equalizer, VOX as well as RX-Mute and Roger-Peep, below them the buttons, then
// vertical faders - VU meter next to the gain, Low Cut and eleven bands as in
// LogRunner's audio assignment, the three VOX faders, mute depth and Roger level.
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
    readonly property bool txUsable: !!tx && tx.available
    readonly property var txSettings: tx ? tx.settings : ({})
    function txValue(key, fallback) {
        const value = txSettings[key]
        return value === undefined ? fallback : value
    }
    function hasTx(key) { return txSettings[key] !== undefined }
    // The most recently chosen kind of Roger-Peep, otherwise Quindar (like the button
    // in the sidebar).
    property string lastPeep: "quindar"
    readonly property var peep: txSettings.roger_peep
    onPeepChanged: if (peep !== undefined && peep !== "off") lastPeep = peep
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
        columnSpacing: 40 // spacing between the groups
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
        }

        // -- Row 2: buttons ----------------------------------------------------
        Button {
            objectName: "micBoostButton"
            text: "+20 dB"
            checkable: true
            checked: root.tx ? root.tx.micBoost : false
            highlighted: checked
            onClicked: root.tx.micBoost = checked
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Mikrofonverstärkung +20 dB, vor EQ und Verstärkung, für leise Mikrofone")
        }
        // EQ on/off and the presets to its right.
        // The row is as wide as the faders below it: Monitor ends on the right
        // flush with 3,15k, the preset selection fills the rest.
        RowLayout {
            objectName: "eqButtonRow"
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
                ToolTip.text: qsTr("Equalizer an/aus, zwischen Mikrofon und Sender")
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
                ToolTip.text: qsTr("Das Mikrofon nach Mic NR, Equalizer und Verstärkung am Audioausgang mithören, ohne zu senden. Mit Kopfhörer, sonst koppelt der Lautsprecher zurück")
            }
        }

        // VOX on/off like EQ; switches together with the button in the sidebar,
        // both are bound to tx.vox.
        Button {
            objectName: "voxPanelButton"
            Layout.alignment: Qt.AlignLeft
            text: "VOX"
            checkable: true
            checked: root.tx ? root.tx.vox : false
            highlighted: checked
            enabled: !!root.tx && root.tx.available
            onClicked: root.tx.vox = checked
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("VOX an/aus: bei Sprache selbst senden. Schaltet gemeinsam mit dem VOX-Knopf in der Seitenleiste")
        }
        // RX-Mute and Roger-Peep on/off like VOX and EQ.
        RowLayout {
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
                ToolTip.text: qsTr("Empfang beim Senden leiser stellen")
            }
            Button {
                id: rogerPeepButton
                objectName: "rogerPeepButton"
                text: "Roger beep"
                readonly property bool on: root.peep !== undefined && root.peep !== "off"
                checkable: true
                checked: on
                highlighted: on
                // No Roger-Peep with VOX.
                enabled: root.txUsable && root.hasTx("roger_peep") && !root.tx.vox
                onClicked: root.tx.setTx("roger_peep", on ? "off" : root.lastPeep)
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: root.tx && root.tx.vox ? qsTr("Mit VOX gibt es keinen Roger-Peep")
                                                     : qsTr("Roger-Peep an/aus: ein kurzer Ton nach dem Loslassen der PTT (USB und LSB)")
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
                Column {
                    id: vu
                    objectName: "micVu"
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 1
                    readonly property real db: root.tx ? root.tx.micLevelDbfs : -120
                    // As in OBS (LogRunner): whole scale dimmed, deflection bright,
                    // the highest recently lit segment stays bright for 20 s (PeakHold).
                    readonly property int litCount: Math.max(0, Math.min(root.vuSegments,
                        Math.floor((db - root.vuFloorDb) / (-root.vuFloorDb / root.vuSegments) + 1e-9)))
                    PeakHold { id: vuPeak; count: vu.litCount }
                    Repeater {
                        model: root.vuSegments
                        delegate: Rectangle {
                            required property int index
                            // The loudest segment at the top.
                            readonly property int fromBottom: root.vuSegments - 1 - index
                            readonly property real edgeDb: root.vuFloorDb + (fromBottom + 1) * (-root.vuFloorDb / root.vuSegments)
                            readonly property bool hot: edgeDb > -6
                            readonly property bool warm: !hot && edgeDb > -18
                            width: 14
                            height: 8
                            radius: 1
                            color: hot ? Theme.bad : warm ? Theme.warn : Theme.good
                            opacity: fromBottom < vu.litCount || fromBottom === vuPeak.held - 1 ? 1 : 0.25
                        }
                    }
                }
                Label { Layout.alignment: Qt.AlignHCenter; font.pixelSize: 10; color: Theme.text; text: "dBFS" }
            }
            Strip {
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
            opacity: root.tx && root.tx.eqOn ? 1.0 : 0.55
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
            Layout.alignment: Qt.AlignTop
            spacing: 8
            Strip {
                sliderName: "voxThreshold"
                name: qsTr("Schwelle")
                valueText: (root.tx ? Theme.num(root.tx.voxThresholdDbfs, 0) : "-35") + " dBFS"
                from: -70; to: 0; stepSize: 1
                value: root.tx ? root.tx.voxThresholdDbfs : -35
                active: root.txUsable
                tip: qsTr("Ab diesem Pegel schaltet die VOX auf Senden")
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
                tip: qsTr("So lange hält die PTT nach dem letzten Laut")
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
                tip: qsTr("Der Lautsprecher als Vergleich: Die Gegenstation im Mikrofon tastet nicht. Je höher, desto deutlicher muss das Mikrofon den Empfang überstimmen. 0 = aus.")
                onMoved: v => root.tx.antiVoxLevel = Math.round(v)
                onReset: root.tx.antiVoxLevel = 10
            }
        }
        // Mute depth and Roger-Peep level, each fader centred below its button
        // (otherwise "Pegel" would seem to belong to RX-Mute). Spacing and widths
        // as in the button row above.
        RowLayout {
            objectName: "muteRogerStrips"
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
                tip: qsTr("RX-Mute beim Senden: 100 % = stumm, 0 % = unverändert")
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
                tip: qsTr("Lautstärke des Roger-Peeps")
                onMoved: v => root.tx.setTx("roger_level", Math.round(v))
                onReset: root.tx.setTx("roger_level", -10)
            }
        }

        // -- Row 4: Mic NR below level and gain, presets below the equalizer
        // Mic NR: removes background noise such as keyboard clatter, so that the
        // VOX no longer triggers on it.
        Button {
            objectName: "micNrButton"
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
                          : qsTr("Störgeräusche am Mikrofon wegrechnen (Tastatur, Lüfter, Raum), vor Pegel und VOX. Verzögert das Mikrofon um 32 ms")
        }
        // Name, Save and Delete in one row below the equalizer.
        // Like the row above: Delete ends on the right flush with 3,15k, the
        // name field fills the rest.
        RowLayout {
            objectName: "eqPresetRow"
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
