// Status line below the large frequency display (requested by the author,
// 21 Dec 2026): the state of the receive, VFO, transmit, memory receiver and recording
// functions at a glance, display only. Two looks, chosen under Settings >
// Darstellung: "list" (names in a row, what is off in `dim`) and "tiles" (each
// name in a small frame, the frame `accent` while on). Groups are separated by
// " · " like the status bar. Rows of whole groups (since 22 Dec 2026); a row too long
// for the window wraps instead of cutting off.
import QtQuick
import QtQuick.Controls
import StyxMTR

Column {
    id: root
    // "list" or "tiles".
    property string look: "list"
    // Rows of groups of items {key, text, state, tip}; state: "on", "off", "warn"
    // (something is muted), "rec" (recording), "tx" (transmitting) or "good"
    // (a decoder runs, a memory receiver holds the audio).
    property var rows: []
    spacing: 4
    readonly property real rowHeight: look === "tiles" ? 18 : 16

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
        model: root.rows || []
        delegate: Flow {
            id: row
            required property var modelData
            required property int index
            objectName: "statusRow" + (index + 1)
            width: root.width
            spacing: root.look === "tiles" ? 4 : 10
            Repeater {
                // Flattened: an item per entry, a separator before every group but the first.
                model: {
                    const out = []
                    const groups = row.modelData || []
                    for (let g = 0; g < groups.length; ++g) {
                        const items = groups[g] || []
                        if (items.length === 0)
                            continue
                        if (out.length > 0)
                            out.push({ key: "sep" + g, text: "·", state: "sep", tip: "" })
                        for (const item of items)
                            out.push(item)
                    }
                    return out
                }
                delegate: Item {
                    id: entry
                    required property var modelData
                    readonly property bool separator: modelData.state === "sep"
                    readonly property bool tile: root.look === "tiles" && !separator
                    objectName: separator ? "" : "status_" + modelData.key
                    width: label.implicitWidth + (tile ? 12 : 0)
                    height: root.rowHeight
                    Rectangle {
                        visible: entry.tile
                        anchors.fill: parent
                        radius: 3
                        color: "transparent"
                        border.width: 1
                        border.color: root.frameColor(entry.modelData.state)
                    }
                    Text {
                        id: label
                        anchors.centerIn: parent
                        text: entry.modelData.text
                        color: entry.separator ? Theme.dim : root.textColor(entry.modelData.state)
                        font.pixelSize: 11
                    }
                    HoverHandler { id: hover; enabled: !entry.separator && entry.modelData.tip !== "" }
                    ToolTip.visible: hover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: entry.modelData.tip || ""
                }
            }
        }
    }
}
