// Tuning with a carrier (its own Tune area, moved here from the Transmit tab).
// One row: Tune-PWR, then one button per signal, arranged in three columns. One
// press transmits immediately, the second switches back to receive; another
// button changes the signal, only one ever transmits.
// After 90 s the rig switches off by itself (kTuneMaxS), the row shows the remaining time.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property var tx
    readonly property var s: tx ? tx.settings : ({})
    readonly property bool txUsable: !!tx && tx.available
    readonly property bool tuning: !!txValue("tx_tune", false)
    readonly property string signal: txValue("tx_tune_signal", "sine1000")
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
            { key: "sine1000", name: "tuneSineButton", label: "Sine" },
            { key: "sine50", name: "tuneSine50Button", label: "Sine 50%" },
            { key: "sine25", name: "tuneSine25Button", label: "Sine 25%" }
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
    readonly property real buttonWidth: Math.ceil(Math.max(96, ...[].concat(...columns).map(
        b => buttonMetrics.advanceWidth(b.label) + 2 * 4 + 8)))
    FontMetrics { id: buttonMetrics }

    // In dBm instead of percent: linear in dB between power_min_dbm (0 %) and
    // the maximum power (100 %), as in the rig.
    CtlSlider {
        objectName: "tunePowerSlider"
        Layout.alignment: Qt.AlignVCenter
        Layout.rightMargin: 12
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
    // Three columns: the sine tones, the two-tone and pulse signals, the noise
    // signals, each stacked vertically.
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
                    ToolTip.text: qsTr("Sendet sofort, der zweite Druck schaltet auf Empfang (höchstens 90 s)")
                    onClicked: root.tx.toggleTuneSignal(modelData.key)
                }
            }
        }
    }
    Label {
        objectName: "tuneLeftLabel"
        Layout.alignment: Qt.AlignVCenter
        Layout.leftMargin: 8
        visible: root.tuning
        color: Theme.bad
        text: qsTr("noch %1 s").arg(Math.round(root.txValue("tx_tune_left_s", 0)))
    }
    Item { Layout.fillWidth: true }
}
