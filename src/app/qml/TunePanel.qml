// Tuning with a carrier (its own Tune area, moved here from the Transmit tab).
// Three groups in one row, each with a heading above it like in the Audio area:
// the tuning power (Tune-PWR), the test signals (one button per signal in three
// columns) and the QO-100 TX offset calibration. One press on a signal
// transmits immediately, the second switches back to receive; another button
// changes the signal, only one ever transmits.
// After 90 s the rig switches off by itself (kTuneMaxS), the row shows the remaining time.
// The calibration column holds QTOC (QO-100 TX offset calibration: start or
// abort) and apply; applying starts the control run by itself. Its state stands
// next to it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property var tx
    property var radio
    readonly property var cal: radio ? radio.txCalibration : ({})
    readonly property bool calRunning: !!cal.running
    readonly property bool calApplicable: !!cal.ok && !cal.control && !cal.applied
    // Pressed QTOC without a callsign: ask for it in the state line.
    property bool askCallsign: false
    // On a receiver only QTOC-Decode is left, on any band.
    readonly property bool receiveOnly: !!radio && radio.receiveOnly
    // QTOC only takes the click with the beacon locked; otherwise it says so
    // in the state line until the beacon locks.
    readonly property bool beaconLocked: !!radio && !!radio.beacon.locked
    // Nor with the beacon correction switched off: the measurement would carry
    // the LNB drift.
    readonly property bool beaconCorrected: !!radio && radio.beaconCorrection !== false
    property bool beaconHint: false
    function startCalibration() {
        if (!beaconLocked || !beaconCorrected) {
            askCallsign = false
            beaconHint = true
            return
        }
        beaconHint = false
        if (!radio.txCallsign) {
            askCallsign = true
            return
        }
        askCallsign = false
        radio.startTxCalibration()
    }
    readonly property var s: tx ? tx.settings : ({})
    readonly property bool txUsable: !!tx && tx.available
    readonly property bool tuning: !!txValue("tx_tune", false)
    readonly property string signal: txValue("tx_tune_signal", "sine1000")
    // Like QTOC, a test signal listens 2 s on its channel first; if it is busy,
    // the reason stays under the signal buttons until the next press.
    readonly property bool listening: !!txValue("tx_tune_listening", false)
    readonly property string note: txValue("tx_tune_note", "") || ""
    spacing: 8

    function txValue(key, fallback) {
        const value = s[key]
        return value === undefined ? fallback : value
    }
    function hasTx(key) { return s[key] !== undefined }

    // All signal buttons share one fixed width from the longest label (at least
    // 96), like the combo boxes in the Bandscope section: they do not grow with
    // the window.
    readonly property var columns: [
        [
            { key: "sine1000", name: "tuneSineButton", label: "Sine" }
        ],
        [
            { key: "twotone", name: "tuneTwoToneButton", label: "Two-tone" },
            { key: "pulse", name: "tunePulseButton", label: "Pulsed tone" }
        ],
        [
            { key: "noise", name: "tuneNoiseButton", label: "Noise" },
            { key: "speech", name: "tuneSpeechButton", label: "Speech noise" }
        ]
    ]
    readonly property var calLabels: ["QTOC", "Apply offset"]
    readonly property real buttonWidth: Math.ceil(Math.max(96, ...[].concat(...columns).map(b => b.label)
        .concat(calLabels).map(label => buttonMetrics.advanceWidth(label) + 2 * 4 + 8)))

    function hz(value) { return (value > 0 ? "+" : "") + Theme.num(value, 1) + " Hz" }
    function calPhase(key) {
        switch (key) {
        case "beacon": return qsTr("Wartet auf die eingerastete Bake …")
        case "listen": return qsTr("Hört, ob die Frequenz frei ist …")
        case "transmit": return qsTr("Sendet das Messsignal …")
        case "echo": return qsTr("Wartet auf das Echo …")
        case "evaluate": return qsTr("Wertet aus …")
        default: return qsTr("Beginnt …")
        }
    }
    readonly property bool showBeaconHint: beaconHint && (!beaconLocked || !beaconCorrected) && !calRunning
    readonly property string calText: {
        if (showBeaconHint && !beaconCorrected) {
            return qsTr("QTOC braucht die Bakenkorrektur, sonst misst es die Drift des LNB mit. Schalte sie unter Einstellungen > TRX-Steuerung ein und drück dann noch einmal.")
        }
        if (showBeaconHint) {
            return qsTr("QTOC startet erst, wenn die Bake eingerastet ist. Warte, bis ihre Anzeige grün wird, und drück dann noch einmal.")
        }
        if (calRunning) {
            return (cal.control ? qsTr("Kontrolle: ") : "") + calPhase(cal.phase)
        }
        // Before a run: the measuring frame goes out with Tune-PWR, and too much of
        // it distorts the frame (requested by the author, 13 Dec 2026).
        if (!cal.done) {
            return qsTr("Vor QTOC die Tune-PWR stark zurücknehmen, sonst verzerrt das Messsignal.")
        }
        // The transmitter wandered during the frame (requested by the author,
        // 13 Dec 2026): what happened and what to do, in the user's language.
        if (!cal.ok && cal.drift_limit_hz > 0) {
            return qsTr("Sendefrequenz wanderte während der Messung (%1 Hz, erlaubt %2 Hz). Messwert verworfen, bitte QTOC wiederholen.")
                .arg(Theme.num(cal.spread_hz, 1)).arg(Theme.num(cal.drift_limit_hz, 1))
        }
        if (!cal.ok) {
            return String(cal.reason || "")
        }
        if (cal.control) {
            return qsTr("Kontrolle: Ablage %1, C/N0 %2 dBHz").arg(hz(cal.offset_hz)).arg(Theme.num(cal.cn0_db_hz, 0))
        }
        return qsTr("Ablage %1, C/N0 %2 dBHz. Vorgeschlagener TX-Offset: %3 Hz")
            .arg(hz(cal.offset_hz)).arg(Theme.num(cal.cn0_db_hz, 0)).arg(Math.round(cal.suggested_offset_hz))
    }
    // The state line beside QTOC in two lines of about the same length: the
    // space nearest the middle becomes a line break, a sentence end close to
    // it wins. Short texts stay on one line; a narrow window still wraps.
    function halfBreak(text) {
        if (text.length < 50 || text.indexOf("\n") >= 0)
            return text
        const middle = text.length / 2
        let best = null
        for (let i = 1; i < text.length - 1; ++i) {
            if (text[i] !== " ")
                continue
            // A sentence or clause end may lie a quarter further away.
            const sentence = ".:,".indexOf(text[i - 1]) >= 0
            const distance = Math.abs(i - middle) * (sentence ? 0.75 : 1.0)
            if (best === null || distance < best.distance)
                best = { at: i, distance: distance }
        }
        return best === null ? text : text.slice(0, best.at) + "\n" + text.slice(best.at + 1)
    }
    FontMetrics { id: buttonMetrics }

    // In dBm instead of percent: linear in dB between power_min_dbm (0 %) and
    // the maximum power (100 %), as in the rig.
    ColumnLayout {
        visible: !root.receiveOnly
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: false
        Layout.rightMargin: 12
        spacing: 6 // like the rows under the Audio headings
        Label {
            objectName: "tunePowerHeading"
            text: qsTr("Tuning-Leistung"); color: Theme.dim; font.bold: true
        }
        CtlSlider {
            objectName: "tunePowerSlider"
            label: qsTr("Tune-PWR")
            from: 0; to: 100; unit: "%"
            valueWidth: 84
            property var meter: root.tx ? root.tx.meter : undefined
            valueText: meter && meter.power_min_dbm !== undefined && meter.power_max_dbm !== undefined
                       ? (v => Theme.num(meter.power_min_dbm + (meter.power_max_dbm - meter.power_min_dbm) * v / 100, 1)
                                   + " dBm")
                       : null
            value: root.txValue("tx_tune_power", 50)
            available: root.txUsable && root.hasTx("tx_tune_power")
            onMoved: v => root.tx.setTx("tx_tune_power", Math.round(v))
        }
    }
    // Three columns: the sine tone, the two-tone and pulse signals, the noise
    // signals, each stacked vertically; the heading stands above the first. The
    // remaining tune time stands below the columns.
    ColumnLayout {
        visible: !root.receiveOnly
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: false
        spacing: 6
        Label {
            objectName: "tuneSignalsHeading"
            text: qsTr("Testsignale"); color: Theme.dim; font.bold: true
        }
        RowLayout {
            Layout.fillWidth: false
            spacing: 8
            Repeater {
                model: root.columns
                delegate: ColumnLayout {
                    id: column
                    required property var modelData
                    Layout.alignment: Qt.AlignTop
                    Layout.fillWidth: false
                    spacing: 4
                    Repeater {
                        model: column.modelData
                        delegate: Button {
                            required property var modelData
                            objectName: modelData.name
                            Layout.preferredWidth: root.buttonWidth
                            text: modelData.label
                            // Not checkable: a click would break the binding; the rig reports the state.
                            readonly property bool active: root.tuning && root.signal === modelData.key
                            highlighted: active
                            palette.buttonText: active ? Theme.bad : Theme.textSoft
                            enabled: root.txUsable && root.hasTx("tx_tune")
                            ToolTip.visible: hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Nach 2 s Frequenzprüfung senden (max. 90 s)")
                            onClicked: root.tx.toggleTuneSignal(modelData.key)
                        }
                    }
                }
            }
        }
        // The remaining time under the signal columns, level with QTOC-Decode; to the
        // right of the columns it pushed the calibration aside (requested by the
        // author, 11 Dec 2026).
        Label {
            objectName: "tuneLeftLabel"
            Layout.topMargin: -2 // 4 below the buttons, like QTOC-Decode
            Layout.preferredHeight: qtocDecodeBox.implicitHeight
            verticalAlignment: Text.AlignVCenter
            visible: root.tuning && !root.listening
            color: Theme.bad
            text: qsTr("noch %1 s").arg(Math.round(root.txValue("tx_tune_left_s", 0)))
        }
        // Under the signal columns and no wider than they are.
        Label {
            objectName: "tuneListenLabel"
            Layout.preferredWidth: root.columns.length * root.buttonWidth + (root.columns.length - 1) * 8
            Layout.maximumWidth: Layout.preferredWidth
            wrapMode: Text.WordWrap
            visible: root.listening || (!root.tuning && root.note !== "")
            color: Theme.warn
            text: root.listening ? qsTr("hört, ob die Frequenz frei ist …")
                                 : qsTr("Nicht gesendet: %1").arg(root.note)
        }
    }
    // The calibration with its state; the heading spans both, so it does not
    // widen the button column. Only on QO-100 (13 cm/3 cm), and while a run is
    // still going, so it can be aborted.
    readonly property bool qo100: !!radio && radio.band.band === "qo100"
    ColumnLayout {
        objectName: "txCalibrationGroup"
        visible: root.qo100 || root.calRunning || root.receiveOnly
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: true
        Layout.leftMargin: root.receiveOnly ? 0 : 12
        spacing: 6
        Label {
            objectName: "txCalibrationHeading"
            visible: !root.receiveOnly
            text: qsTr("QO-100 TX-Offset-Kalibration"); color: Theme.dim; font.bold: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: false
                spacing: 4
                Button {
                    id: calButton
                    objectName: "txCalibrateButton"
                    visible: !root.receiveOnly
                    Layout.preferredWidth: root.buttonWidth
                    text: root.calLabels[0]
                    highlighted: root.calRunning
                    palette.buttonText: root.calRunning ? Theme.bad : Theme.textSoft
                    enabled: root.calRunning || (root.txUsable && !root.tuning && !!root.radio)
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: root.calRunning
                                  ? qsTr("TX-Abgleich abbrechen")
                                  : qsTr("Misst die TX-Ablage über das Echo und schlägt einen Offset vor. Sendet ca. 4 s. Siehe Handbuch")
                    onClicked: root.calRunning ? root.radio.abortTxCalibration() : root.startCalibration()
                }
                Button {
                    objectName: "txCalibrateApplyButton"
                    visible: !root.receiveOnly
                    Layout.preferredWidth: root.buttonWidth
                    text: root.calLabels[1]
                    enabled: root.calApplicable && !root.calRunning
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Offset übernehmen und erneut prüfen")
                    onClicked: root.radio.applyTxCalibration()
                }
                // Main window: the text stays English, like the buttons.
                CheckBox {
                    id: qtocDecodeBox
                    objectName: "qtocDecodeBox"
                    text: "QTOC-Decode"
                    leftPadding: 0
                    checked: !!root.radio && root.radio.qtocDecode
                    enabled: !!root.radio
                    onToggled: root.radio.setQtocDecode(checked)
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Decodiert QTOC-Messsignale anderer Stationen, Rufzeichen 5 s über dem Bandscope")
                }
            }
            // The question for the callsign, inside the area like the delete
            // question of the color schemes: a line in warn, field and buttons.
            RowLayout {
                objectName: "txCalibrationCallsignRow"
                // Level with the QTOC button, not with the middle of the column.
                Layout.alignment: Qt.AlignTop
                Layout.minimumHeight: calButton.height
                Layout.fillWidth: true
                visible: root.askCallsign && !root.receiveOnly
                spacing: 8
                onVisibleChanged: if (visible) { askField.text = ""; askError.text = ""; askField.forceActiveFocus() }
                Label {
                    color: Theme.warn
                    text: qsTr("QTOC sendet dein Rufzeichen mit. Wie lautet es?")
                }
                TextField {
                    id: askField
                    objectName: "txCalibrationCallsignField"
                    implicitWidth: 150
                    font.capitalization: Font.AllUppercase
                    validator: RegularExpressionValidator { regularExpression: /^[A-Za-z0-9\/-]{0,10}$/ }
                    onAccepted: askStart.clicked()
                }
                Button {
                    id: askStart
                    objectName: "txCalibrationCallsignStart"
                    text: "Start"
                    enabled: askField.text.length >= 3
                    onClicked: {
                        askError.text = root.radio.setStationCallsign(askField.text)
                        if (askError.text === "")
                            root.startCalibration()
                    }
                }
                Button {
                    text: "Cancel"
                    onClicked: root.askCallsign = false
                }
                Label {
                    id: askError
                    Layout.fillWidth: true
                    visible: text !== ""
                    wrapMode: Text.WordWrap
                    color: Theme.warn
                }
                Item { Layout.fillWidth: true; visible: askError.text === "" }
            }
            Label {
                objectName: "txCalibrationStatus"
                // Centred on the QTOC button, not on the whole column; two lines are
                // taller than the button and stand out equally above and below it,
                // at most 3 up (half the gap to the heading), more lines go downwards.
                Layout.alignment: Qt.AlignTop
                Layout.minimumHeight: calButton.height
                Layout.topMargin: Math.max(-3, Math.min(0, Math.floor((calButton.height - implicitHeight) / 2)))
                verticalAlignment: Text.AlignVCenter
                Layout.fillWidth: true
                // Takes the free width even while empty, so the three groups
                // sit packed on the left from the start and do not move.
                visible: !root.askCallsign && !root.receiveOnly
                wrapMode: Text.WordWrap
                color: root.showBeaconHint ? Theme.warn
                     : root.calRunning || !root.cal.done ? Theme.dim
                     : !root.cal.ok ? Theme.warn
                     : root.cal.control && Math.abs(root.cal.offset_hz) > 5 ? Theme.warn
                     : root.cal.control ? Theme.good : Theme.text
                text: root.halfBreak(root.calText)
            }
        }
    }
    // Keeps the other groups on the left when the calibration is hidden.
    Item {
        Layout.fillWidth: true
        visible: !root.qo100 && !root.calRunning || root.receiveOnly
    }
}
