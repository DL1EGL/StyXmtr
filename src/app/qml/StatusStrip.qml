// Status line below the large frequency display (requested by the author,
// 21 Dec 2026): the state of the receive, VFO, transmit, memory receiver and recording
// functions at a glance. Two looks, chosen under Settings >
// Darstellung: "list" (names in a row, what is off in `dim`) and "tiles" (each
// name in a small frame, the frame `accent` while on). A click on a tile works like
// the button of the function (since 22 Dec 2026), the list only shows. Groups are separated by
// " · " like the status bar. Rows of whole groups (since 22 Dec 2026); a row too long
// for the window wraps instead of cutting off.
import QtQuick
import QtQuick.Controls
import StyxMTR

Column {
    id: root
    // "list" or "tiles".
    property string look: "list"
    // Rows of groups of items {key, text, state, tip, can, widest}; state: "on", "off", "warn"
    // (something is muted), "rec" (recording), "tx" (transmitting) or "good"
    // (a decoder runs, a memory receiver holds the audio).
    // `can`: the tile takes a click. `widest`: the longest texts the item may show; it
    // always takes that much room, so a new value moves nothing (requested by the
    // author, 22 Dec 2026).
    property var rows: []
    signal clicked(string key)
    // The items by key, and which stand where: a list of keys per row, "" for the dot
    // between two groups. As a string, so that a new state keeps the tiles: rebuilt
    // under the pointer they would lose the click and the tooltip.
    readonly property var entries: {
        const out = {}
        for (const groups of rows || [])
            for (const items of groups)
                for (const item of items)
                    out[item.key] = item
        return out
    }
    readonly property string arrangement: JSON.stringify((rows || []).map(
        groups => groups.filter(items => items.length > 0)
                        .reduce((keys, items) => keys.concat(keys.length > 0 ? [""] : [], items.map(item => item.key)), [])))
    spacing: 4
    readonly property real rowHeight: look === "tiles" ? 18 : 16

    FontMetrics {
        id: metrics
        font.pixelSize: 11
    }
    // The widest digit: "1" may be narrower than "8", and a running time must not jitter.
    readonly property string wideDigit: "0123456789".split("").reduce(
        (a, b) => metrics.advanceWidth(b) > metrics.advanceWidth(a) ? b : a)
    function textWidth(item) {
        return Math.ceil(Math.max(...[item.text].concat(item.widest || [])
            .map(text => metrics.advanceWidth(String(text).replace(/[0-9]/g, wideDigit))))) + 1 // drawn, a text may reach 1 px past its advance
    }
    function textColor(state) {
        switch (state) {
        case "on": return Theme.text
        case "warn": return Theme.warn
        case "rec": return Theme.bad
        case "tx": return Theme.tx
        case "good": return Theme.good
        default: return look === "tiles" ? Theme.placeholder : Theme.dim
        }
    }
    function frameColor(state) {
        switch (state) {
        case "on": return Theme.accent
        case "warn": return Theme.warn
        case "rec": return Theme.bad
        case "tx": return Theme.tx
        case "good": return Theme.good
        default: return Theme.border
        }
    }

    Repeater {
        model: JSON.parse(root.arrangement)
        delegate: Flow {
            id: row
            required property var modelData
            required property int index
            objectName: "statusRow" + (index + 1)
            width: root.width
            spacing: root.look === "tiles" ? 4 : 10
            Repeater {
                model: row.modelData
                delegate: Item {
                    id: entry
                    required property string modelData
                    readonly property bool separator: modelData === ""
                    readonly property var item: root.entries[modelData] || ({ text: "·", state: "off", tip: "", can: false })
                    readonly property bool tile: root.look === "tiles" && !separator
                    readonly property bool clickable: tile && !!item.can
                    objectName: separator ? "" : "status_" + modelData
                    width: root.textWidth(item) + (tile ? 12 : 0)
                    height: root.rowHeight
                    Rectangle {
                        visible: entry.tile
                        anchors.fill: parent
                        radius: 3
                        color: "transparent"
                        border.width: 1
                        border.color: root.frameColor(entry.item.state)
                    }
                    Text {
                        id: label
                        // On the left, so the name keeps its place when a value follows it.
                        x: entry.tile ? 6 : 0
                        anchors.verticalCenter: parent.verticalCenter
                        text: entry.item.text
                        color: entry.separator ? Theme.dim : root.textColor(entry.item.state)
                        font.pixelSize: 11
                    }
                    HoverHandler {
                        id: hover
                        enabled: !entry.separator
                        cursorShape: entry.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
                    }
                    TapHandler {
                        enabled: entry.clickable
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        longPressThreshold: 0 // a slow click counts too
                        onTapped: root.clicked(entry.modelData)
                    }
                    ToolTip.visible: hover.hovered && ToolTip.text !== ""
                    ToolTip.delay: 600
                    ToolTip.text: entry.item.tip || ""
                }
            }
        }
    }
}
