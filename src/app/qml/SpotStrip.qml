// The strip above the waterfall like LogRunner's spot strip: DX spots
// (here from the multimedia beacon) and the assigned memory keys at their
// frequency. From left to right every label goes into the lowest row that
// has room; only when all rows are taken does it move to the side. This way
// every station stays above its own frequency.
import QtQuick
import QtQuick.Controls
import StyxMTR

Item {
    id: root
    objectName: "spotStrip"
    property var spots: []      // {dx, freq_khz, time, spotter, comment}
    property var memories: []   // {hz} or null per key
    // Fixed marks such as the FreeDV calling frequency: {key, text, hz, tip}.
    property var marks: []
    property real lowHz: 0
    property real highHz: 0
    property int rows: 2
    readonly property int rowHeight: 15
    // Gap between two labels in a row. The actual label width is used: a flat
    // 64 px used to be assumed, and short marks like M1 and M2 moved into a
    // second row although there was room.
    readonly property real gap: 6
    // Half a font height of spacing to the waterfall.
    readonly property int bottomGap: 6
    // Kept free at the right end of the rows the button that folds the right
    // column covers (Main.qml sidebarToggle): width, and height from the bottom.
    property real rightReserve: 0
    property real rightReserveHeight: rowHeight
    // The same at the left end for the button that folds the memory receive
    // windows (Main.qml memoryRxToggle).
    property real leftReserve: 0
    property real leftReserveHeight: rowHeight
    // At least this high, so that the fold button stands whole even with one
    // row (requested by the author, 13 Dec 2026); the rows stay at the bottom,
    // above the waterfall, the extra room goes above them.
    property real minimumHeight: 0
    signal tune(real hz)
    signal markChosen(string key, real hz)
    // Right click on a memory tag: index of the memory key.
    signal memoryReceive(int index)

    implicitHeight: Math.max(rows * rowHeight + bottomGap, minimumHeight)

    // FontMetrics only computes (TextMetrics would have written inside the binding: loop).
    FontMetrics {
        id: measure
        font.pixelSize: 11
        font.bold: true
    }
    function textWidth(text) {
        return Math.ceil(measure.advanceWidth(text))
    }

    readonly property var entries: {
        const span = highHz - lowHz
        if (!(span > 0) || width <= 0)
            return []
        const seen = new Map()
        for (const spot of spots || []) {
            if (spot.freq_khz === null || spot.freq_khz === undefined)
                continue
            const hz = spot.freq_khz * 1000
            if (hz < lowHz || hz > highHz)
                continue
            const key = spot.dx + "|" + spot.freq_khz.toFixed(1) // key, not displayed
            if (!seen.has(key))
                seen.set(key, { key: key, text: spot.dx, hz: hz, memory: false,
                                tip: spot.dx + "  " + Theme.num(spot.freq_khz, 1) + " kHz  " + (spot.time || "")
                                     + "  de " + (spot.spotter || "") + (spot.comment ? "  " + spot.comment : "") })
        }
        (memories || []).forEach((slot, index) => {
            if (!slot || !slot.hz || slot.hz < lowHz || slot.hz > highHz)
                return
            seen.set("mem|" + index, { key: "mem|" + index, text: "M" + (index + 1), hz: slot.hz, memory: true,
                                       tip: "M" + (index + 1) + "  " + Theme.num((slot.hz / 1e6), 3) + " MHz\n"
                                            + qsTr("Rechtsklick: Memory-Fenster öffnen oder schließen") })
        })
        for (const mark of marks || []) {
            if (mark.hz >= lowHz && mark.hz <= highHz)
                seen.set("mark|" + mark.key, { key: "mark|" + mark.key, text: mark.text, hz: mark.hz,
                                               memory: false, mark: true, tip: mark.tip })
        }
        const list = [...seen.values()].map(e => Object.assign(e, { at: (e.hz - lowHz) / span * width,
                                                                    w: textWidth(e.text) }))
        list.sort((a, b) => a.at - b.at)
        // ends[row]: right edge of the last label in this row.
        const ends = []
        for (const e of list) {
            const left = e.at - e.w / 2
            let row = ends.findIndex(end => left >= end + gap)
            if (row < 0 && ends.length < rows)
                row = ends.push(-Infinity) - 1
            if (row < 0) {
                // All rows taken: into the one that frees up first, shifted a bit to the side.
                row = ends.indexOf(Math.min(...ends))
                e.labelAt = ends[row] + gap + e.w / 2
            } else {
                e.labelAt = e.at
            }
            e.row = row
            ends[row] = e.labelAt + e.w / 2
        }
        return list
    }

    Repeater {
        model: root.entries
        delegate: Label {
            required property var modelData
            x: Math.max(y + root.rowHeight > root.height - root.leftReserveHeight ? root.leftReserve : 0,
                        Math.min(root.width - width - (y + root.rowHeight > root.height - root.rightReserveHeight ? root.rightReserve : 0),
                                 modelData.labelAt - width / 2))
            // The lowest row fills first.
            y: root.height - root.bottomGap - (modelData.row + 1) * root.rowHeight
            objectName: modelData.memory ? "memoryLabel" : modelData.mark ? "markLabel" : "spotLabel"
            text: modelData.text
            color: modelData.memory ? Theme.accent : modelData.mark ? Theme.good : Theme.text
            font.pixelSize: 11
            font.bold: modelData.memory || !!modelData.mark
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                // The right button only on a memory tag: it opens or closes the memory receive window.
                acceptedButtons: parent.modelData.memory ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton
                onClicked: function (mouse) {
                    if (mouse.button === Qt.RightButton)
                        root.memoryReceive(Number(parent.modelData.key.slice(4)))
                    else if (parent.modelData.mark)
                        root.markChosen(parent.modelData.key.slice(5), parent.modelData.hz)
                    else
                        root.tune(parent.modelData.hz)
                }
                ToolTip.visible: containsMouse
                ToolTip.text: parent.modelData.tip
            }
        }
    }
}
