// The column at the left edge of the main window: under the header
// "Memory-Receiver" (▾/▸ like the groups of the right column) the eight memory
// receivers MR1 … MR8. They have their own storage and no link to the memory
// keys (requested by the author, 16 Dec 2026). Settings > Darstellung chooses how
// many are shown, MR1 up to MR8 (17 Dec 2026); the hidden ones rest on the rig
// and keep what they hold.
// One receiver from top to bottom: the button "MR1" over the whole width (a click
// switches the receiver on and off, a long press empties it), a line with
// frequency, mode, filter and S value, a small band scope (the IF ±3 kHz like the
// left half of the detail view, only while it is on; ref. level and range of the
// large band scope, its height a share of the window) and the row
// "VFO > MR | speaker | MR > VFO". VFO > MR stores the VFO in the receiver and switches
// it on; the speaker button holds its audio, in good while it is heard.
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
    // Layout of a receiver (Settings > Darstellung, 17 Dec 2026): "stacked" with MR1
    // over the whole width on top, "row" with MR1 first in the row of buttons.
    readonly property bool oneRow: Theme.store.memoryRxLayout === "row"
    // The first shownCount receivers are shown and may receive (Settings > Darstellung).
    readonly property int shownCount: Math.max(1, Math.min(count, Theme.store.memoryReceivers))
    onShownCountChanged: {
        if (hovered >= shownCount)
            hovered = -1
        if (held >= shownCount)
            held = -1
        sync()
    }
    // Ref. level and range of the large band scope (requested by the author, 18 Dec
    // 2026; before always 0 and 60, the defaults of the detail view). Main.qml binds
    // them to scope_ref and scope_range. Here they work on the receiver's own scale
    // as in the detail view: the noise floor at level 16 of 160, ref. level raises it.
    property real scopeRef: 0
    property real scopeRange: 60
    // The height the column may take in the visible page, without the groups above
    // and below it in the same column (Main.qml); 0 = not known.
    property real areaHeight: 0
    // Height of the small band scope of a receiver that is on: every receiver shown
    // gets the same share of areaHeight, the band scope takes what its buttons and
    // lines leave of it (requested by the author, 18 Dec 2026; before a fixed 90).
    // At least minTraceHeight; then the column scrolls with the page.
    readonly property real minTraceHeight: 40
    readonly property real receiverChrome: (oneRow ? 0 : buttonProbe.implicitHeight + 4) // MR1 on top
                                           + labelProbe.implicitHeight + 4 // frequency line
                                           + 4 // below the band scope
                                           + buttonProbe.implicitHeight // button row
                                           + 4 + 2 + 1 + 6 // line between the receivers
    readonly property real traceHeight: {
        if (areaHeight <= 0)
            return 90
        const free = areaHeight - headerHeight - 6 - shownCount * receiverChrome
        return Math.max(minTraceHeight, Math.floor(free / shownCount))
    }
    // Height of the header "Memory-Receiver", for placing the column (Main.qml).
    readonly property real headerHeight: receiversHeader.height
    // Per receiver {hz, mode, filter, filter_width, nr_mode, nr_level, on} or null.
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
    readonly property bool viewsWanted: shown && receiversOpen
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
    // modes the rig manages filter and NR itself.
    readonly property var rxKeys: ["filter", "filter_width", "nr_mode", "nr_level"]
    readonly property var dataModes: ["USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"]
    // VFO > MR: frequency, mode, filter and NR of the VFO into receiver index, which
    // is switched on.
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
    // Long press on "MR1": empty.
    function clear(index) {
        const list = receivers.slice()
        list[index] = null
        save(list)
    }
    // MR > VFO: frequency and mode, then filter and NR (not in the data modes).
    function recall(entry) {
        radio.setFrequency(entry.hz, true)
        if (entry.mode && entry.mode !== radio.mode)
            radio.setMode(entry.mode)
        if (dataModes.indexOf(entry.mode || radio.mode) >= 0)
            return
        for (const key of rxKeys) {
            if (entry[key] !== undefined && entry[key] !== null)
                radio.setRx(key, entry[key])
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
        case "out_of_range": return qsTr("Außerhalb des Empfangsbereichs")
        case "resting": return qsTr("Ruht beim Senden")
        case "unsupported": return qsTr("WFM gibt es im Memory-Receiver nicht")
        default: return qsTr("Wartet auf den Empfang …")
        }
    }
    // "10 489,750 MHz  USB  FIL 2 2700 Hz  S7": frequency, mode, filter, S value.
    function infoText(r, aux) {
        if (!r)
            return ""
        let text = Theme.num(r.hz / 1e6, 3) + " MHz  " + (r.mode || "")
        if (r.filter)
            text += "  FIL " + String(r.filter).slice(-1) + (r.filter_width ? " " + r.filter_width + " Hz" : "")
        const sm = r.on && aux ? aux.s_meter : null
        if (sm && sm.s !== undefined)
            text += "  " + (sm.plus_db > 0 ? "S9+" + sm.plus_db : "S" + Math.round(sm.s))
        return text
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
        Repeater {
            model: root.shownCount
            delegate: ColumnLayout {
                id: win
                required property int index
                readonly property var receiver: root.receivers[index]
                readonly property bool on: !!receiver && !!receiver.on
                readonly property var entry: (root.radio.auxSlots || [])[index]
                readonly property var view: entry && entry.view ? entry.view : ({})
                readonly property real dataSpan: view.if_span_hz || 3000
                readonly property real span: Math.min(dataSpan, root.ifViewHz)
                readonly property string note: root.stateText(entry)
                objectName: "memoryRxWindow"
                Layout.fillWidth: true
                spacing: 4
                onOnChanged: {
                    if (on)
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

                // "MR1" over the whole width: highlighted while the receiver is on.
                // In the layout "Eine Tastenreihe" it stands first in the row below.
                MrButton {
                    objectName: "memoryRxButton"
                    visible: !root.oneRow
                    column: root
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
                    text: root.infoText(win.receiver, win.entry)
                }
                Trace {
                    objectName: "memoryRxTrace"
                    visible: win.on
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.traceHeight
                    readonly property var floorDb: win.view.if_floor_db
                    points: floorDb !== undefined && floorDb !== null ? (win.view.if_points || "") : ""
                    dbBase: win.view.db_base !== undefined ? win.view.db_base : -130
                    dbStep: win.view.db_step !== undefined ? win.view.db_step : 0.5
                    // Ref. level and range of the large band scope, mapped as in the
                    // detail view: level = 16 + (dB - floor + ref) * 144 / range.
                    bottomDb: (floorDb !== undefined && floorDb !== null ? floorDb : -120) - root.scopeRef
                              - root.scopeRange * 16 / 144
                    rangeDb: root.scopeRange * 160 / 144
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
                        visible: root.oneRow
                        column: root
                        slot: win.index
                        receiver: win.receiver
                        Layout.preferredWidth: 3 * buttonRow.share
                    }
                    Button {
                        objectName: "memoryRxStore"
                        text: "VFO > MR"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        enabled: root.radio.connected
                        focusPolicy: Qt.NoFocus
                        onClicked: root.storeVfo(win.index)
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
                        readonly property bool heard: root.radio.auxListening === win.index
                        display: AbstractButton.IconOnly
                        Accessible.name: ToolTip.text
                        icon.source: "qrc:/icons/audio.png"
                        icon.width: 16
                        icon.height: 16
                        icon.color: heard ? Theme.good : palette.buttonText
                        // In one row two shares, otherwise a third of the row.
                        Layout.fillWidth: !root.oneRow
                        Layout.preferredWidth: root.oneRow ? 2 * buttonRow.share : 1
                        enabled: win.on
                        checkable: true
                        checked: root.held === win.index
                        highlighted: checked
                        focusPolicy: Qt.NoFocus
                        onClicked: root.held = checked ? win.index : -1
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: checked ? qsTr("Ton wieder freigeben") : qsTr("Ton dieses Empfängers halten")
                    }
                    Button {
                        objectName: "memoryRxRecall"
                        text: "MR > VFO"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        enabled: root.radio.connected && !!win.receiver
                        focusPolicy: Qt.NoFocus
                        // The VFO now is where the receiver was: the speaker goes back to
                        // the main receiver (requested by the author, 16 Dec 2026). The
                        // pointer still rests here; it plays the receiver again only after
                        // leaving and coming back.
                        onClicked: {
                            root.recall(win.receiver)
                            root.held = -1
                            root.hovered = -1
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
            }
        }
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
    // Only measure the height of a button (header, receiverChrome) and of a line.
    Button {
        id: buttonProbe
        visible: false
    }
    Label {
        id: labelProbe
        visible: false
        text: "MR"
    }
}
