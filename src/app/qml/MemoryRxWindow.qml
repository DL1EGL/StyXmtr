// One memory receiver (MR1 … MR8) as the column shows it: the button "MR1"
// (on top or first in the row), a line with frequency, mode, filter and S value,
// the small band scope and the row "VFO > MR | speaker | MR > VFO". Taken out of
// MemoryRxColumn (18 Dec 2026) so that the area User-Btn can show a single
// receiver; storage, audio and the link to the rig stay with the column.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: win
    // The MemoryRxColumn that holds the receivers, their storage and the audio.
    required property var column
    required property int index
    // The height of the small band scope; the column shares it out.
    property real traceHeight: column.traceHeight
    readonly property var receiver: column.receivers[index]
    readonly property bool on: !!receiver && !!receiver.on
    readonly property var entry: (column.radio.auxSlots || [])[index]
    readonly property var view: entry && entry.view ? entry.view : ({})
    readonly property real dataSpan: view.if_span_hz || 3000
    readonly property real span: Math.min(dataSpan, column.ifViewHz)
    readonly property string note: column.stateText(entry)
    objectName: "memoryRxWindow"
    Layout.fillWidth: true
    spacing: 4
    onOnChanged: {
        if (on)
            return
        if (column.hovered === index)
            column.hovered = -1
        if (column.held === index)
            column.held = -1
    }
    HoverHandler {
        onHoveredChanged: {
            if (hovered)
                column.hovered = win.index
            else if (column.hovered === win.index)
                column.hovered = -1
        }
    }

    // "MR1" over the whole width: highlighted while the receiver is on.
    // In the layout "Eine Tastenreihe" it stands first in the row below.
    MrButton {
        objectName: "memoryRxButton"
        visible: !column.oneRow
        column: win.column
        slot: win.index
        receiver: win.receiver
        Layout.fillWidth: true
    }
    Label {
        objectName: "memoryRxInfo"
        visible: !!win.receiver
        Layout.fillWidth: true
        elide: Text.ElideRight
        color: win.on ? Theme.text : Theme.dim
        text: column.infoText(win.receiver, win.entry)
    }
    Trace {
        objectName: "memoryRxTrace"
        visible: win.on
        Layout.fillWidth: true
        Layout.preferredHeight: win.traceHeight
        readonly property var floorDb: win.view.if_floor_db
        points: floorDb !== undefined && floorDb !== null ? (win.view.if_points || "") : ""
        dbBase: win.view.db_base !== undefined ? win.view.db_base : -130
        dbStep: win.view.db_step !== undefined ? win.view.db_step : 0.5
        // Fixed ref. level and range, mapped as in the detail view:
        // level = 16 + (dB - floor + ref) * 144 / range.
        bottomDb: (floorDb !== undefined && floorDb !== null ? floorDb : -120) - column.scopeRef
                  - column.scopeRange * 16 / 144
        rangeDb: column.scopeRange * 160 / 144
        smoothing: Theme.smoothing; colors: Theme.scopeColors
        adaptRate: 0.06
        autoLevels: Theme.store.waterfallLevels !== "fixed"
        // Waterfall rows as the power average of 4 frames: calm noise like the
        // large band scope (one detail frame scatters by 5 to 6 dB).
        rowAverages: 4
        smoothKey: win.view.if_center_hz || 0
        frame: win.view.if_seq ?? -1
        marker: 0.5
        markerColor: "#ff503c"
        // In one binding, so that a receiver going away (fewer shown) never
        // reads a filter edge of an entry that is gone already.
        readonly property var pass: {
            const e = win.entry
            if (!e || e.filter_low === null || e.filter_low === undefined
                    || !(e.filter_high > e.filter_low))
                return [-1, -1]
            return [0.5 + e.filter_low / (2 * win.dataSpan), 0.5 + e.filter_high / (2 * win.dataSpan)]
        }
        passFrom: pass[0]
        passTo: pass[1]
        view: "all"
        spanHz: 0
        split: 0.38
        viewFrom: 0.5 - win.span / (2 * win.dataSpan)
        viewTo: 0.5 + win.span / (2 * win.dataSpan)

        Label {
            objectName: "memoryRxNote"
            anchors.centerIn: parent
            width: parent.width - 16
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            visible: text !== ""
            color: Theme.dim
            text: win.note
        }
    }
    // VFO > MR | speaker | MR > VFO, three of equal width like the pairs of the
    // sidebar (order requested by the author, 16 Dec 2026). In the layout
    // "Eine Tastenreihe" MR | VFO > MR | speaker | MR > VFO in shares 3 : 4 : 2 : 4,
    // the two with text the widest (requested by the author, 17 Dec 2026).
    RowLayout {
        id: buttonRow
        Layout.fillWidth: true
        spacing: 6
        // One share of the row in "Eine Tastenreihe": MR 3, VFO > MR 4, speaker 2,
        // MR > VFO 4 (Fusion's 80 px minimum of a Button would win otherwise).
        readonly property real share: (width - 3 * spacing) / 13
        MrButton {
            objectName: "memoryRxRowButton"
            visible: column.oneRow
            column: win.column
            slot: win.index
            receiver: win.receiver
            Layout.preferredWidth: 3 * buttonRow.share
        }
        Button {
            objectName: "memoryRxStore"
            text: "VFO > MR"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            enabled: column.radio.connected
            focusPolicy: Qt.NoFocus
            onClicked: column.storeVfo(win.index)
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("VFO in diesen Empfänger schreiben (Frequenz, Modus, Filter, NR)")
        }
        // Holds the audio of this receiver, a second press lets go; the button
        // on another receiver takes it over. Only the speaker, no text
        // (requested by the author, 16 Dec 2026; before "AF" beside it), in
        // good while this receiver is heard (DESIGN.md 3.10).
        Button {
            objectName: "memoryRxAf"
            readonly property bool heard: column.radio.auxListening === win.index
            display: AbstractButton.IconOnly
            Accessible.name: ToolTip.text
            icon.source: "qrc:/icons/audio.png"
            icon.width: 16
            icon.height: 16
            icon.color: heard ? Theme.good : palette.buttonText
            // In one row two shares, otherwise a third of the row.
            Layout.fillWidth: !column.oneRow
            Layout.preferredWidth: column.oneRow ? 2 * buttonRow.share : 1
            enabled: win.on
            checkable: true
            checked: column.held === win.index
            highlighted: checked
            focusPolicy: Qt.NoFocus
            onClicked: column.held = checked ? win.index : -1
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: checked ? qsTr("Ton wieder freigeben") : qsTr("Ton dieses Empfängers halten")
        }
        Button {
            objectName: "memoryRxRecall"
            text: "MR > VFO"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            enabled: column.radio.connected && !!win.receiver
            focusPolicy: Qt.NoFocus
            // The VFO now is where the receiver was: the speaker goes back to
            // the main receiver (requested by the author, 16 Dec 2026). The
            // pointer still rests here; it plays the receiver again only after
            // leaving and coming back.
            onClicked: {
                column.recall(win.receiver)
                column.held = -1
                column.hovered = -1
            }
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Empfänger auf den VFO übernehmen")
        }
    }
    // Between the receivers the line of the sections, 2 above and 6 below.
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 2
        Layout.bottomMargin: 6
        implicitHeight: 1
        color: Theme.border
    }
    // "MR1": a click switches the receiver on and off, a long press empties it;
    // highlighted while it is on. On top or first in the row (oneRow).
    component MrButton: Button {
        required property var column
        required property int slot
        required property var receiver
        text: "MR" + (slot + 1)
        checkable: true
        checked: !!receiver && !!receiver.on
        highlighted: checked
        enabled: !!receiver
        focusPolicy: Qt.NoFocus // arrow keys keep tuning
        // After a long press, releasing does not switch as well.
        property bool held: false
        onPressed: held = false
        onPressAndHold: {
            held = true
            column.clear(slot)
        }
        onClicked: {
            if (held) {
                held = false
                return
            }
            column.switchOn(slot, checked)
        }
        ToolTip.visible: hovered
        ToolTip.delay: 600
        ToolTip.text: qsTr("Klick: Empfänger an/aus. Lang: leeren")
    }
}
