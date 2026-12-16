// The memory receive windows: a column at the left edge of the main window with
// up to eight windows, each 150 px high (less when that many do not fit). A window listens on the
// frequency and mode of a memory key through one of the rig's auxiliary receivers
// (aux_open) and shows the IF around it like the left half of the detail view.
// A right click on a memory key or a memory tag opens or closes it; when eight are
// open, the one opened first makes room. A click on the title takes the memory
// over into the VFO.
// Audio: while the pointer rests on a window, the speaker plays it instead of
// the main receiver (DESIGN.md 6.3, the one hover effect of our own). A click on
// the spectrum holds it until the next click there or on another window; that
// works with the mouse and with a finger alike.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import QtCore
import StyxMTR

ColumnLayout {
    id: root
    objectName: "memoryRxColumn"
    required property var radio
    // The memory keys as MemoryKeys stores them: per key {hz, mode, ...} or null.
    required property var memories
    readonly property int count: 8
    // Height of one window; when the open ones do not fit, they share the column.
    readonly property real windowHeight: 150
    readonly property int openCount: assigned.filter(a => !!a).length
    // Which memory key each window shows (index or -1), and when it was opened.
    readonly property var assigned: {
        let list = []
        try {
            list = JSON.parse(store.slots || "[]")
        } catch (e) {
            list = []
        }
        const out = []
        for (let i = 0; i < count; ++i)
            out.push(list[i] && list[i].memory >= 0 ? list[i] : null)
        return out
    }
    readonly property bool anyOpen: assigned.some(a => !!a)
    // Folded in with the button at the left above the band scope (Main.qml
    // memoryRxToggle): the receivers keep running, their views are not fetched,
    // the main receiver is heard.
    property alias shown: store.shown
    onShownChanged: {
        radio.setAuxViewsWanted(shown)
        if (!shown) {
            hovered = -1
            held = -1
        }
    }
    readonly property real ifViewHz: 3000 // ±3 kHz around the memory frequency
    // The window under the pointer and the one held by a click, -1 = none.
    property int hovered: -1
    property int held: -1
    function audible(slot) {
        const entry = slot >= 0 ? (radio.auxSlots || [])[slot] : null
        return !!entry && entry.open && entry.audio && entry.state === "receiving"
    }
    // The pointer wins over the held window; a window without audio (RADE, out of
    // range) leaves the main receiver audible.
    readonly property int listening: audible(hovered) ? hovered : audible(held) ? held : -1
    onListeningChanged: radio.setAuxListen(listening)
    spacing: 0

    Settings {
        id: store
        category: "ui/memoryRx"
        // JSON list of eight entries: {memory, opened} or null.
        property string slots: "[]"
        property bool shown: true
    }

    // What went to the rig per window (JSON of the memory key), so that a change
    // of the memory key opens the slot again and nothing else does.
    property var sent: Array(count).fill(null)

    function save(list) {
        store.slots = JSON.stringify(list)
    }
    function slotOf(memoryIndex) {
        return assigned.findIndex(a => !!a && a.memory === memoryIndex)
    }
    // Right click on a memory key or tag: open, or close if it is open already.
    function toggle(memoryIndex) {
        const list = assigned.slice()
        const open = slotOf(memoryIndex)
        if (open >= 0) {
            list[open] = null
            save(list)
            return
        }
        if (!memories[memoryIndex])
            return // an empty key has nothing to listen to
        let free = list.findIndex(a => !a)
        if (free < 0) {
            // All eight open: the window opened first makes room.
            free = 0
            for (let i = 1; i < count; ++i) {
                if (list[i].opened < list[free].opened)
                    free = i
            }
        }
        const stamp = Math.max(0, ...list.filter(a => !!a).map(a => a.opened || 0)) + 1
        list[free] = { memory: memoryIndex, opened: stamp }
        save(list)
        shown = true // a new window is meant to be seen
    }
    function close(slot) {
        const list = assigned.slice()
        list[slot] = null
        save(list)
    }
    // Bring the rig in line with the windows: open what is new or changed, close
    // what went away. A cleared memory key closes its window.
    function sync() {
        const next = sent.slice()
        const list = assigned.slice()
        let pruned = false
        for (let i = 0; i < count; ++i) {
            const a = list[i]
            const memory = a ? memories[a.memory] : null
            if (a && !memory) {
                list[i] = null
                pruned = true
            }
            const key = memory ? JSON.stringify(memory) : null
            if (key === next[i])
                continue
            if (!radio.auxAvailable) {
                next[i] = null
                continue
            }
            if (key)
                radio.auxOpen(i, memory)
            else
                radio.auxClose(i)
            next[i] = key
        }
        sent = next
        if (pruned)
            save(list)
    }
    onAssignedChanged: sync()
    onMemoriesChanged: sync()
    Connections {
        target: root.radio
        // A new connection is a new rig: everything goes to it again.
        function onConnectedChanged() {
            root.sent = Array(root.count).fill(null)
            root.sync()
        }
    }
    Component.onCompleted: {
        radio.setAuxIfView(ifViewHz)
        radio.setAuxViewsWanted(shown)
        sync()
    }

    // The same as a click on the memory key: frequency and mode, then filter and
    // NR (not in the data modes, where the rig manages them).
    readonly property var rxKeys: ["filter", "filter_width", "nr_mode", "nr_level"]
    readonly property var dataModes: ["USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"]
    function recall(memory) {
        radio.setFrequency(memory.hz, true)
        if (memory.mode && memory.mode !== radio.mode)
            radio.setMode(memory.mode)
        if (dataModes.indexOf(memory.mode || radio.mode) >= 0)
            return
        for (const key of rxKeys) {
            if (memory[key] !== undefined && memory[key] !== null)
                radio.setRx(key, memory[key])
        }
    }

    function stateText(entry) {
        if (!radio.connected)
            return qsTr("Nicht verbunden")
        if (!radio.auxAvailable)
            return qsTr("Der Dienst kennt keine Memory-Fenster")
        switch (entry ? entry.state : "") {
        case "receiving": return ""
        case "out_of_range": return qsTr("Außerhalb des Empfangsbereichs")
        case "resting": return qsTr("Ruht beim Senden")
        case "unsupported": return qsTr("WFM gibt es im Memory-Fenster nicht")
        default: return qsTr("Wartet auf den Empfang …")
        }
    }

    Repeater {
        model: root.count
        delegate: ColumnLayout {
            id: win
            required property int index
            readonly property var assignment: root.assigned[index]
            readonly property var memory: assignment ? root.memories[assignment.memory] : null
            readonly property var entry: (root.radio.auxSlots || [])[index]
            readonly property var view: entry && entry.view ? entry.view : ({})
            readonly property real dataSpan: view.if_span_hz || 3000
            readonly property real span: Math.min(dataSpan, root.ifViewHz)
            readonly property string note: root.stateText(entry)
            objectName: "memoryRxWindow"
            visible: !!memory
            onVisibleChanged: {
                if (visible)
                    return
                if (root.hovered === index)
                    root.hovered = -1
                if (root.held === index)
                    root.held = -1
            }
            HoverHandler {
                onHoveredChanged: {
                    if (hovered)
                        root.hovered = win.index
                    else if (root.hovered === win.index)
                        root.hovered = -1
                }
            }
            // 150 px, or an equal share of the column when the open ones do not fit.
            Layout.preferredHeight: Math.min(root.windowHeight, root.height / Math.max(1, root.openCount))
            Layout.maximumHeight: Layout.preferredHeight
            Layout.fillWidth: true
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                // The window the speaker plays now: the audio section icon, 16 px, in good
                // (DESIGN.md 3.10), first in the row. The other windows keep the place empty,
                // so the title does not move when the audio goes to another window.
                IconImage {
                    objectName: "memoryRxHeard"
                    opacity: root.radio.auxListening === win.index ? 1 : 0
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    sourceSize: Qt.size(16, 16)
                    source: "qrc:/icons/audio.png"
                    color: Theme.good
                }
                Label {
                    objectName: "memoryRxTitle"
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    font.bold: true
                    text: win.memory ? "M" + (win.assignment.memory + 1) + "  " + Theme.num(win.memory.hz / 1e6, 3)
                                       + " MHz  " + (win.memory.mode || "") : ""
                    MouseArea {
                        anchors.fill: parent
                        enabled: root.radio.connected
                        hoverEnabled: true
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: root.recall(win.memory)
                        ToolTip.visible: enabled && containsMouse
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Klick: Speicher → VFO")
                    }
                }
                Label {
                    // The S-meter of the slot, read like the main one ("S7", "S9+10"); only
                    // with an S9 line (locked beacon or a direct band from 144 MHz).
                    objectName: "memoryRxSMeter"
                    color: Theme.dim
                    readonly property var sm: win.entry ? win.entry.s_meter : null
                    visible: !!sm && sm.s !== undefined
                    text: !visible ? "" : sm.plus_db > 0 ? "S9+" + sm.plus_db : "S" + Math.round(sm.s)
                }
                ToolButton {
                    objectName: "memoryRxClose"
                    text: "×"
                    implicitHeight: 22
                    focusPolicy: Qt.NoFocus // arrow keys keep tuning
                    onClicked: root.close(win.index)
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Memory-Fenster schließen")
                }
            }
            Trace {
                objectName: "memoryRxTrace"
                // A click or a tap holds the audio of this window, a second one lets go.
                TapHandler {
                    onTapped: root.held = root.held === win.index ? -1 : win.index
                }
                HoverHandler {
                    id: traceHover
                }
                ToolTip.visible: traceHover.hovered
                ToolTip.delay: 800
                ToolTip.text: root.held === win.index ? qsTr("Klick gibt den Ton wieder frei")
                                                      : qsTr("Klick hält den Ton dieses Fensters")
                Layout.fillWidth: true
                Layout.fillHeight: true
                readonly property var floorDb: win.view.if_floor_db
                points: floorDb !== undefined && floorDb !== null ? (win.view.if_points || "") : ""
                dbBase: win.view.db_base !== undefined ? win.view.db_base : -130
                dbStep: win.view.db_step !== undefined ? win.view.db_step : 0.5
                // As in the detail view with its defaults (range 60, ref. level 0).
                bottomDb: (floorDb !== undefined && floorDb !== null ? floorDb : -120) - 60 * 16 / 144
                rangeDb: 60 * 160 / 144
                smoothing: Theme.smoothing; colors: Theme.scopeColors
                adaptRate: 0.06
                autoLevels: Theme.store.waterfallLevels !== "fixed"
                smoothKey: win.view.if_center_hz || 0
                frame: win.view.if_seq ?? -1
                marker: 0.5
                markerColor: "#ff503c"
                readonly property bool hasFilter: !!win.entry && win.entry.filter_low !== null
                                                  && win.entry.filter_low !== undefined
                                                  && win.entry.filter_high > win.entry.filter_low
                passFrom: hasFilter ? 0.5 + win.entry.filter_low / (2 * win.dataSpan) : -1
                passTo: hasFilter ? 0.5 + win.entry.filter_high / (2 * win.dataSpan) : -1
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
            // Between the windows the line of the sections, 6 above and below.
            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 2
                Layout.bottomMargin: 6
                implicitHeight: 1
                color: Theme.border
            }
        }
    }
    Item {
        Layout.fillHeight: true
    }
}
