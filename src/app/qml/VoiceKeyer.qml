// The Voice-Keyer as in LogRunner: memories in columns of two each, one
// button to transmit and one to record, Repeat and Pause on the right.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

GridLayout {
    id: root
    objectName: "voiceKeyer"
    required property var tx
    readonly property var k: tx ? tx.keyer : ({})
    readonly property bool usable: tx && tx.available
    // Does not transmit in the data modes; what is running can still be stopped.
    property bool dataMode: false
    enabled: !dataMode || !!k.playing || !!k.recording
    opacity: enabled ? 1.0 : 0.55
    // Same as between the memory columns (Repeat and Pause closer to
    // M7/M8).
    columnSpacing: 12
    rowSpacing: 6
    // If fewer than 200 px remain for the hint next to memories and options, it
    // goes below (1280 px on the Mac: otherwise one word per line).
    readonly property bool narrow: slotGrid.implicitWidth + keyerOptions.implicitWidth + 2 * columnSpacing + 200 > width
    columns: narrow ? 2 : 3

    function slotText(slot) {
        if (k.recording === slot.slot)
            return ("M%1 · recording %2 s").arg(slot.slot).arg(Theme.num((k.recorded_s || 0), 0))
        if (k.playing === slot.slot)
            return k.phase === "pause" ? ("M%1 · pause %2 s").arg(slot.slot).arg(Math.ceil(k.pause_left_s || 0))
                                       : ("M%1 · transmitting").arg(slot.slot)
        return slot.filled ? ("M%1 · %2 s").arg(slot.slot).arg(Theme.num(slot.seconds, 1))
                           : ("M%1 · empty").arg(slot.slot)
    }

    GridLayout {
        id: slotGrid
        Layout.row: 0
        Layout.column: 0
        Layout.alignment: Qt.AlignTop
        rows: 2
        flow: GridLayout.TopToBottom
        columnSpacing: 12
        rowSpacing: 6 // like the buttons on the right
        Repeater {
            id: slotRows
            model: root.k.slots || []
            delegate: RowLayout {
                required property var modelData
                spacing: 2
                Button {
                    implicitWidth: 120
                    text: root.slotText(modelData)
                    highlighted: root.k.playing === modelData.slot
                    enabled: (modelData.filled && root.usable) || root.k.playing === modelData.slot
                    onClicked: root.tx.keyerPlay(modelData.slot)
                }
                Button {
                    text: "●"
                    implicitWidth: 30
                    checkable: true
                    checked: root.k.recording === modelData.slot
                    palette.buttonText: checked ? Theme.bad : Theme.textSoft
                    onClicked: root.tx.keyerRecord(modelData.slot)
                }
            }
        }
    }
    // The height of a memory key: Repeat and Pause sit in the same rows as
    // M1 and M2, field, +/- and label centred.
    readonly property real rowHeight: slotRows.count > 0 && slotRows.itemAt(0) ? slotRows.itemAt(0).implicitHeight : 24
    ColumnLayout {
        id: keyerOptions
        objectName: "keyerOptions"
        Layout.row: 0
        Layout.column: 1
        Layout.alignment: Qt.AlignTop
        spacing: 6 // like the rowSpacing of the memories
        // Labels only as wide as the longer one (with 128 px the check box
        // ended up far away from "Wiederholen"). Check box and field aligned.
        readonly property int labelWidth: Math.ceil(Math.max(repeatBox.labelImplicitWidth, pauseLabel.implicitWidth))
        CtlCheck {
            id: repeatBox
            objectName: "keyerRepeat"
            Layout.preferredHeight: root.rowHeight
            labelWidth: keyerOptions.labelWidth
            label: qsTr("Wiederholen")
            value: !!root.k.repeat
            onToggled: on => root.tx.keyerOptions(on, pauseBox.value)
        }
        RowLayout {
            objectName: "keyerPauseRow"
            Layout.preferredHeight: root.rowHeight
            spacing: 6
            Label {
                id: pauseLabel
                objectName: "keyerPauseLabel"
                text: qsTr("Pause")
                color: Theme.dim
                Layout.preferredWidth: keyerOptions.labelWidth // like the label of Repeat
                Layout.alignment: Qt.AlignVCenter
            }
            SpinBox {
                id: pauseBox
                objectName: "keyerPause"
                Layout.alignment: Qt.AlignVCenter
                implicitHeight: root.rowHeight
                from: 1; to: 120
                value: root.k.pause_s || 5
                onValueModified: root.tx.keyerOptions(repeatBox.checked, value)
            }
            Label { text: qsTr("s"); color: Theme.dim; Layout.alignment: Qt.AlignVCenter }
        }
    }
    // Top-aligned with the M1 row.
    Label {
        objectName: "keyerNote"
        Layout.row: root.narrow ? 1 : 0
        Layout.column: root.narrow ? 0 : 2
        Layout.columnSpan: root.narrow ? 2 : 1
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        wrapMode: Text.WordWrap
        color: Theme.dim
        font.pixelSize: 12
        text: root.dataMode ? qsTr("In USB-D, LSB-D, CW-D und CW-R-D sendet der Voice-Keyer nicht.")
            : root.k.note || qsTr("Klick sendet sofort, ● nimmt auf (höchstens 30 s). Ein zweiter Klick bricht ab.")
    }
}
