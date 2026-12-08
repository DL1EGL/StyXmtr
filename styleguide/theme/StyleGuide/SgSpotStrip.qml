// Spot strip above the spectrum: `rows` rows of 15 px plus 6 px at the bottom.
// Callsigns 11 px Theme.text, memories "M1".. 11 px bold Theme.accent.
// Placement: sorted by frequency; each entry goes into the first row whose
// last text ends at least 6 px to the left; otherwise a new row (up to rows),
// otherwise into the row with the smallest right end, placed next to it (shifted).
// Row 0 is at the bottom.
import QtQuick
import QtQuick.Controls

Item {
    id: root
    property var spots: []      // {dx, hz}
    property var memories: []   // {hz} or null per button
    property real lowHz: 0
    property real highHz: 0
    property int rows: 2
    readonly property int rowHeight: Theme.spotRowHeight
    readonly property real gap: 6
    readonly property int bottomGap: 6
    signal tune(real hz)

    implicitHeight: rows * rowHeight + bottomGap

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
        const list = []
        for (const spot of spots || [])
            if (spot.hz >= lowHz && spot.hz <= highHz)
                list.push({ text: spot.dx, hz: spot.hz, memory: false })
        ;(memories || []).forEach((slot, index) => {
            if (slot && slot.hz >= lowHz && slot.hz <= highHz)
                list.push({ text: "M" + (index + 1), hz: slot.hz, memory: true })
        })
        for (const e of list) {
            e.at = (e.hz - lowHz) / span * width
            e.w = textWidth(e.text)
        }
        list.sort((a, b) => a.at - b.at)
        const ends = []
        for (const e of list) {
            const left = e.at - e.w / 2
            let row = ends.findIndex(end => left >= end + gap)
            if (row < 0 && ends.length < rows)
                row = ends.push(-Infinity) - 1
            if (row < 0) {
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
            x: Math.max(0, Math.min(root.width - width, modelData.labelAt - width / 2))
            y: (root.rows - 1 - modelData.row) * root.rowHeight
            text: modelData.text
            color: modelData.memory ? Theme.accent : Theme.text
            font.pixelSize: 11
            font.bold: modelData.memory
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.tune(parent.modelData.hz)
            }
        }
    }
}
