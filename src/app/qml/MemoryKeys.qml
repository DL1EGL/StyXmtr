// The memory keys: Set and Clr on the left, + and − to their right, then the
// keys M1 … Mn, which start at the height of Set. An assigned key shows the
// frequency to the right of its name. A click tunes there; with Set pressed it
// stores frequency and mode. A long press on any key also stores them, even
// without Set (like M1-M8 in the Logitech plugin). 8 to 50 keys (before 10 to 50).
// Filter (slot and width) and NR (kind and strength) are stored as well;
// recalling restores them after the mode. A right click on an assigned key opens
// or closes its memory receive window (MemoryRxColumn).
// vertical: the arrangement of the column at the left edge (MemoryRxColumn):
// Set, Clr, +, − in one row above, the keys below one per row, scrolling when
// they do not fit.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

GridLayout {
    id: root
    objectName: "memoryKeys"
    required property var radio
    property bool vertical: false
    // Set, Clr, +, − plus three keys: less than that the column does not give it.
    // The height of a button here, for the headers of the memory column.
    readonly property real buttonHeight: setButton.implicitHeight
    readonly property real minimumHeight: buttons.implicitHeight + rowSpacing + 3 * (setButton.implicitHeight + 6)
    // The storage belongs to the window: slots (JSON list of {hz, mode} or null) and count.
    required property var store
    readonly property var slots: {
        try {
            return JSON.parse(store.slots || "[]")
        } catch (e) {
            return []
        }
    }
    property bool armed: false
    // Clr short press: the next memory key pressed is cleared.
    property bool clearArmed: false
    // Right click on an assigned key: the window decides (MemoryRxColumn.toggle).
    signal receiveWindowRequested(int index)
    columns: vertical ? 1 : 2
    columnSpacing: 10
    rowSpacing: 6

    function save(list) {
        store.slots = JSON.stringify(list)
    }
    // The receive settings a memory key takes along - recalled in this order:
    // the filter slot resets the width, so the width comes afterwards.
    readonly property var rxKeys: ["filter", "filter_width", "nr_mode", "nr_level"]
    // In the data modes the rig manages filter and NR itself (DATA_MEMO): there a
    // key neither stores nor restores them (a RADE key with 400 Hz from CW
    // kept RADE from ever locking).
    readonly property var dataModes: ["USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"]
    // Store frequency, mode, filter and NR in key index (Set or long press).
    function storeAt(index) {
        const list = slots.slice()
        while (list.length <= index)
            list.push(null)
        const entry = { hz: radio.frequencyHz, mode: radio.mode }
        const rx = dataModes.indexOf(radio.mode) >= 0 ? {} : (radio.rx || {})
        for (const key of rxKeys) {
            if (rx[key] !== undefined)
                entry[key] = rx[key]
        }
        list[index] = entry
        save(list)
        armed = false
        clearArmed = false
    }
    // Clear only key index (Clr, then the key).
    function clearAt(index) {
        const list = slots.slice()
        if (index < list.length)
            list[index] = null
        while (list.length > 0 && !list[list.length - 1])
            list.pop()
        save(list)
        clearArmed = false
    }
    // Recall: first frequency and mode, then filter and NR. Older keys without
    // this data leave filter and NR as they are.
    function recall(slot) {
        radio.setFrequency(slot.hz, true) // jump: a zoomed bandscope follows
        if (slot.mode && slot.mode !== radio.mode)
            radio.setMode(slot.mode)
        if (dataModes.indexOf(slot.mode || radio.mode) >= 0)
            return
        for (const key of rxKeys) {
            if (slot[key] !== undefined && slot[key] !== null)
                radio.setRx(key, slot[key])
        }
    }
    function mhz(hz) {
        return Theme.num((hz / 1e6), 3)
    }

    GridLayout {
        id: buttons
        Layout.alignment: Qt.AlignTop
        // Beside the keys Set | + over Clr | −; in the column Set, Clr, +, − in one row,
        // four of equal width over the width of the column, spacing 6 like the buttons
        // under the windows.
        Layout.fillWidth: root.vertical
        columns: root.vertical ? 4 : 2
        columnSpacing: root.vertical ? 6 : 4
        rowSpacing: 6 // like the buttons on the right
        Button {
            id: setButton
            objectName: "memorySet"
            text: "Set"
            checkable: true
            checked: root.armed
            highlighted: checked
            implicitWidth: 52
            Layout.row: 0
            Layout.column: 0
            Layout.fillWidth: root.vertical
            Layout.preferredWidth: root.vertical ? 1 : -1
            onClicked: {
                root.armed = checked
                if (checked)
                    root.clearArmed = false
            }
        }
        Button {
            text: "+"
            implicitWidth: 36
            Layout.row: 0
            Layout.column: root.vertical ? 2 : 1
            Layout.fillWidth: root.vertical
            Layout.preferredWidth: root.vertical ? 1 : -1
            enabled: root.store.count < 50
            onClicked: root.store.count = Math.min(50, root.store.count + 1)
        }
        // Clr short: clear the next memory key; Clr long: clear all
        // (previously a click cleared all).
        Button {
            objectName: "memoryClear"
            text: "Clr"
            implicitWidth: 52
            Layout.row: root.vertical ? 0 : 1
            Layout.column: root.vertical ? 1 : 0
            Layout.fillWidth: root.vertical
            Layout.preferredWidth: root.vertical ? 1 : -1
            checkable: true
            checked: root.clearArmed
            highlighted: checked
            property bool held: false
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Kurz + Speichertaste: einzeln löschen. Lang: alle löschen")
            onPressed: held = false
            onPressAndHold: {
                held = true
                root.save([])
                root.armed = false
                root.clearArmed = false
            }
            onClicked: {
                if (held) {
                    held = false
                    root.clearArmed = false
                    return
                }
                root.clearArmed = checked
                if (checked)
                    root.armed = false
            }
        }
        Button {
            objectName: "memoryMinus"
            text: "−"
            implicitWidth: 36
            Layout.row: root.vertical ? 0 : 1
            Layout.column: root.vertical ? 3 : 1
            Layout.fillWidth: root.vertical
            Layout.preferredWidth: root.vertical ? 1 : -1
            enabled: root.store.count > 8
            onClicked: root.store.count = Math.max(8, root.store.count - 1)
        }
    }
    // Scrolls only in the column; beside the keys the page scrolls.
    Flickable {
        objectName: "memoryKeyList"
        Layout.fillWidth: true
        Layout.fillHeight: root.vertical
        Layout.preferredHeight: root.vertical ? -1 : flow.implicitHeight
        Layout.alignment: Qt.AlignTop
        interactive: root.vertical
        clip: root.vertical
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: flow.implicitHeight
        ScrollBar.vertical: ScrollBar {
            id: listBar
            policy: root.vertical && flow.implicitHeight > parent.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        }
        Flow {
            id: flow
            // The scroll bar beside the keys, not over them.
            width: parent.width - (listBar.policy === ScrollBar.AlwaysOn ? listBar.width + 4 : 0)
            spacing: 6
            Repeater {
                model: root.store.count
                delegate: Button {
                    required property int index
                    readonly property var slot: root.slots[index]
                    // After a long press, releasing does not tune as well.
                    property bool held: false
                    objectName: "memoryKey"
                    text: "M" + (index + 1) + (slot ? "  " + root.mhz(slot.hz) : "")
                    implicitWidth: slot ? implicitContentWidth + leftPadding + rightPadding : 52
                    width: root.vertical ? flow.width : implicitWidth
                    highlighted: !!slot
                    // Usable even when empty: a long press stores frequency and mode.
                    enabled: root.radio.connected
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: (slot ? root.mhz(slot.hz) + " MHz  " + slot.mode
                                          + (slot.filter ? "  " + slot.filter.toUpperCase() + " " + slot.filter_width + " Hz" : "")
                                          + (slot.nr_mode ? "  NR " + slot.nr_mode : "") + "\n" : "")
                                  + qsTr("Lang drücken = speichern (Frequenz, Modus, Filter, NR)")
                                  + (slot ? "\n" + qsTr("Rechtsklick: Memory öffnen/schließen") : "")
                    onPressed: held = false
                    onPressAndHold: {
                        held = true
                        root.storeAt(index)
                    }
                    // A Button only takes the left button: the right one gets an area of its own.
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.RightButton
                        enabled: !!parent.slot
                        onClicked: root.receiveWindowRequested(parent.index)
                    }
                    onClicked: {
                        if (held) {
                            held = false
                        } else if (root.clearArmed) {
                            root.clearAt(index)
                        } else if (root.armed) {
                            root.storeAt(index)
                        } else if (slot) {
                            root.recall(slot)
                        }
                    }
                }
            }
        }
    }
}
