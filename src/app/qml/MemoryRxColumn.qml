// The column at the left edge of the main window: under the header
// "Memory-Receiver" (▾/▸ like the groups of the right column) the eight memory
// receivers MR1 … MR8. They have their own storage and no link to the memory
// keys (requested by the author, 16 Dec 2026). Settings > Darstellung chooses how
// many are shown, MR1 up to MR8 (17 Dec 2026); the hidden ones rest on the rig
// and keep what they hold.
// One receiver from top to bottom: a small band scope (the IF ±3 kHz like the left
// half of the detail view, only while it is on) and the row
// "MR1 with its frequency | speaker | MR > VFO". A click on MR1 switches the receiver
// on and off, a long press stores the VFO in it and switches it on; the speaker
// button holds its audio, in good while it is heard.
// Each receiver listens through one of the rig's auxiliary receivers (aux_open,
// slot = MR number - 1). The column scrolls with the page.
// Audio: while the pointer rests on a receiver that is on, the speaker plays it
// instead of the main receiver (DESIGN.md 6.3, the one hover effect of our own).
// The speaker button holds it until it is pressed again there or on another receiver.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

ColumnLayout {
    id: root
    objectName: "memoryRxColumn"
    required property var radio
    readonly property int count: 8
    // The first shownCount receivers are shown and may receive (Settings > Darstellung).
    readonly property int shownCount: Math.max(1, Math.min(count, Theme.store.memoryReceivers))
    onShownCountChanged: {
        if (hovered >= shownCount)
            hovered = -1
        if (held >= shownCount)
            held = -1
        sync()
    }
    // Ref. level and range of all receivers, set under Settings > Darstellung >
    // Memory-Receiver (requested by the author, 20 Dec 2026; before fixed 0 and 60 dB,
    // following the large band scope was taken back on 18 Dec 2026). On the
    // receiver's own scale as in the detail view: the noise floor at level 16 of 160,
    // ref. level raises it.
    readonly property real scopeRef: Theme.store.memoryRxRef
    readonly property real scopeRange: Theme.store.memoryRxRange
    // Height of the small band scope of a receiver that is on: fixed 85 px, also in
    // the area User-Btn (requested by the author, 18 Dec 2026; for a while before a
    // share of the window's height, before that a fixed 90). The column scrolls with
    // the page when the receivers do not fit.
    readonly property real traceHeight: 85
    // Height of the header "Memory-Receiver", for placing the column (Main.qml).
    readonly property real headerHeight: receiversHeader.height
    // Per receiver {hz, mode, filter, filter_width, nr_mode, nr_level, squelch,
    // squelch_mode, squelch_on, on} or null.
    readonly property var receivers: {
        let list = []
        try {
            list = JSON.parse(store.receivers || "[]")
        } catch (e) {
            list = []
        }
        const out = []
        for (let i = 0; i < count; ++i)
            out.push(list[i] && list[i].hz ? list[i] : null)
        return out
    }
    readonly property int onCount: receivers.filter(r => !!r && r.on).length
    // Shown: the column that holds the receivers is unfolded (Main.qml sets it;
    // since 17 Dec 2026 they are a group of the places, left or right). Folded in,
    // left out or with the header closed: the receivers keep running, their views
    // are not fetched, the main receiver is heard.
    property bool shown: false
    // Storing a receiver asks for the column that holds it to unfold.
    signal showWanted()
    property alias receiversOpen: store.receiversOpen
    // Single receivers shown elsewhere (area User-Btn, Main.qml) count themselves here.
    property int extraViews: 0
    readonly property bool viewsWanted: (shown && receiversOpen) || extraViews > 0
    onViewsWantedChanged: {
        radio.setAuxViewsWanted(viewsWanted)
        if (!viewsWanted) {
            hovered = -1
            held = -1
        }
    }
    readonly property real ifViewHz: 3000 // ±3 kHz around the receiver's frequency
    // The receiver under the pointer and the one held by the speaker button, -1 = none.
    property int hovered: -1
    property int held: -1
    function audible(slot) {
        const entry = slot >= 0 ? (radio.auxSlots || [])[slot] : null
        return !!entry && entry.open && entry.audio && entry.state === "receiving"
    }
    // The pointer wins over the held receiver; one without audio (RADE, out of
    // range) leaves the main receiver audible.
    readonly property int listening: audible(hovered) ? hovered : audible(held) ? held : -1
    onListeningChanged: radio.setAuxListen(listening)
    spacing: 0

    Settings {
        id: store
        category: "ui/memoryRx"
        // JSON list of eight entries, see receivers.
        property string receivers: "[]"
        property bool receiversOpen: true
    }

    // What went to the rig per receiver (JSON of its entry), so that only a change
    // opens the slot again.
    property var sent: Array(count).fill(null)

    function save(list) {
        store.receivers = JSON.stringify(list)
    }
    // The receive settings a receiver takes along, recalled in this order: the
    // filter slot resets the width, so the width comes afterwards. In the data
    // modes the rig manages filter, NR and squelch itself.
    readonly property var rxKeys: ["filter", "filter_width", "nr_mode", "nr_level",
                                    "squelch", "squelch_mode", "squelch_on"]
    readonly property var dataModes: Choices.dataModes
    // Long press on "MR1", in the window, on MIDI and the console: frequency, mode,
    // filter, NR and squelch of the VFO into receiver index, which is switched on.
    function storeVfo(index) {
        const entry = { hz: radio.frequencyHz, mode: radio.mode, on: true }
        const rx = dataModes.indexOf(radio.mode) >= 0 ? {} : (radio.rx || {})
        for (const key of rxKeys) {
            if (rx[key] !== undefined)
                entry[key] = rx[key]
        }
        put(index, entry)
    }
    // Writes entry ({hz, mode, …, on}) into receiver index and shows the column.
    function put(index, entry) {
        const list = receivers.slice()
        list[index] = entry
        save(list)
        showWanted()
        receiversOpen = true
    }
    // Click on "MR1": on or off. An empty receiver has nothing to switch.
    function switchOn(index, on) {
        const list = receivers.slice()
        if (!list[index])
            return
        list[index] = Object.assign({}, list[index], { on: on })
        save(list)
    }
    // Preset for weak computers (Settings > Radio): every receiver off
    // as by a click on its button; frequency and settings stay stored.
    Connections {
        target: root.radio
        function onLowLoadPresetApplied() {
            if (root.receivers.some(r => !!r && r.on))
                root.save(root.receivers.map(r => r ? Object.assign({}, r, { on: false }) : null))
        }
    }
    // MR > VFO: frequency and mode, then filter, NR and squelch (not in the data modes).
    function recall(entry) {
        radio.setFrequency(entry.hz, true)
        if (entry.mode && entry.mode !== radio.mode)
            radio.setMode(entry.mode)
        else if (entry.mode)
            radio.keepMode()
        if (dataModes.indexOf(entry.mode || radio.mode) >= 0)
            return
        for (const key of rxKeys) {
            if (entry[key] !== undefined && entry[key] !== null)
                radio.setRx(key, entry[key])
        }
    }
    // MR > VFO by button: the VFO now is where the receiver was, so the speaker goes
    // back to the main receiver.
    function recallToVfo(index) {
        if (!receivers[index])
            return
        recall(receivers[index])
        held = -1
        hovered = -1
    }
    // From outside (the TCI port of a receiver): new values for a filled receiver, no
    // value removes the entry.
    function change(index, values) {
        if (!receivers[index])
            return
        const list = receivers.slice()
        const next = Object.assign({}, list[index], values)
        for (const key of Object.keys(next)) {
            if (next[key] === undefined || next[key] === null)
                delete next[key]
        }
        list[index] = next
        save(list)
    }
    // MIDI, the console and TCI: what the shown receivers hold, and their buttons.
    readonly property var reported: receivers.slice(0, shownCount).map(
        (r, i) => r ? Object.assign({}, r, { mode: r.mode || "", on: !!r.on, held: held === i }) : {})
    onReportedChanged: radio.setMemoryReceivers(reported)
    // Audio there: hold the audio of this receiver or let go, like the speaker button.
    // The column unfolds, because without its view nothing is held.
    function toggleAudio(index) {
        if (held === index) {
            held = -1
            return
        }
        if (!receivers[index] || !receivers[index].on)
            return
        if (!viewsWanted) {
            showWanted()
            receiversOpen = true
        }
        if (viewsWanted)
            held = index
    }
    Connections {
        target: root.radio
        function onMemoryReceiverChange(index, values) { root.change(index, values) }
        function onMemoryReceiverRequested(index, action) {
            if (root.radio.activeRadio.web)
                return // hidden there, so nothing of it changes unseen
            switch (action) {
            case "toggle": root.switchOn(index, !(root.receivers[index] && root.receivers[index].on)); break
            case "audio": root.toggleAudio(index); break
            case "store": root.storeVfo(index); break
            case "recall": root.recallToVfo(index); break
            }
        }
    }
    // Bring the rig in line with the receivers: open what is on, shown and new or
    // changed, close what is off, empty or hidden.
    function sync() {
        const next = sent.slice()
        for (let i = 0; i < count; ++i) {
            const r = receivers[i]
            const key = i < shownCount && r && r.on ? JSON.stringify(r) : null
            if (key === next[i])
                continue
            if (!radio.auxAvailable) {
                next[i] = null
                continue
            }
            if (key) {
                const memory = Object.assign({}, r)
                delete memory.on
                radio.auxOpen(i, memory)
            }
            else
                radio.auxClose(i)
            next[i] = key
        }
        sent = next
    }
    onReceiversChanged: sync()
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
        radio.setAuxViewsWanted(viewsWanted)
        sync()
    }

    function stateText(entry) {
        if (!radio.connected)
            return qsTr("Nicht verbunden")
        if (!radio.auxAvailable)
            return qsTr("Der Dienst kennt keine Memory-Receiver")
        switch (entry ? entry.state : "") {
        case "receiving": return ""
        case "out_of_range": return qsTr("VFO-Offset zu groß")
        case "resting": return qsTr("Ruht beim Senden")
        case "unsupported": return qsTr("WFM gibt es im Memory-Receiver nicht")
        default: return qsTr("Wartet auf den Empfang …")
        }
    }
    // The frequency on the button "MR1", as on the memory keys: "10.489,750".
    function mhz(hz) {
        return Theme.num(hz / 1e6, 3)
    }
    // For its tooltip: "10.489,750 MHz  USB  FIL 2 2700 Hz  NR 2  SQL Level 20 %".
    function infoText(r) {
        return mhz(r.hz) + " MHz  " + (r.mode || "")
               + (r.filter ? "  FIL " + String(r.filter).slice(-1) + (r.filter_width ? " " + r.filter_width + " Hz" : "") : "")
               + (r.nr_mode ? "  NR " + r.nr_mode : "") + Theme.squelchText(r)
    }

    // The group header of the right column (GroupToggle, K11a), 12 px bold `dim`, as
    // high as a button.
    GroupToggle {
        id: receiversHeader
        objectName: "memoryRxHeader"
        title: qsTr("Memory-Receiver")
        open: root.receiversOpen
        // GroupToggle flips open itself; storing a receiver opens it from here.
        Connections {
            target: root
            function onReceiversOpenChanged() {
                receiversHeader.open = root.receiversOpen
            }
        }
        buttonHeight: buttonProbe.implicitHeight
        focusPolicy: Qt.NoFocus // arrow keys keep tuning
        onOpenToggled: o => root.receiversOpen = o
    }

    // The receivers; they scroll with the page (Main.qml), no list of their own.
    ColumnLayout {
        id: rows
        objectName: "memoryRxWindows"
        visible: root.receiversOpen
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 0
        // All eight are built once and the ones beyond shownCount hidden (18 Dec 2026):
        // with the count as model the Repeater built every window again on a change,
        // and the layout kept the old height with all windows on top of each other.
        Repeater {
            model: root.count
            delegate: MemoryRxWindow {
                column: root
                visible: index < root.shownCount
            }
        }
    }
    // Only measure the height of a button (header).
    Button {
        id: buttonProbe
        visible: false
    }
}
