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
    // The stations of the StyXmtr-Reporter, newest first: {call, hz, mode, utc}. They
    // come last: the other labels stand where they would stand without them.
    property var stations: []
    // Stations this close share one label.
    readonly property real sameHz: 200
    // The tooltip for the stations of one label, asked for when it shows.
    property var stationsTip: list => list.map(s => s.call).join("\n")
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
    // The same at the left end for the button that folds the memory receivers
    // (Main.qml memoryRxToggle).
    property real leftReserve: 0
    property real leftReserveHeight: rowHeight
    // At least this high, so that the fold button stands whole even with one
    // row (requested by the author, 13 Dec 2026); the rows stay at the bottom,
    // above the waterfall, the extra room goes above them.
    property real minimumHeight: 0
    signal tune(real hz)
    signal markChosen(string key, real hz)
    signal stationChosen(var station)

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

    readonly property var entries: rankedEntries.concat(stationEntries)
    readonly property var rankedEntries: {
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
                                       tip: "M" + (index + 1) + "  " + Theme.num((slot.hz / 1e6), 3) + " MHz" })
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

    // The room of a row between the fold buttons.
    function rowLeft(row) { return bottomGap + row * rowHeight < leftReserveHeight ? leftReserve : 0 }
    function rowRight(row) { return width - (bottomGap + row * rowHeight < rightReserveHeight ? rightReserve : 0) }

    // The reporter stations in the gaps the other labels leave. Stations on one frequency
    // share a label, "DL1EGL +3". Without room a station joins the nearest station label
    // it would cover; where only other labels stand, it is left out (the window has it).
    readonly property var stationEntries: {
        const span = highHz - lowHz
        if (!(span > 0) || width <= 0 || rows <= 0)
            return []
        const inView = (stations || []).filter(s => s.hz >= lowHz && s.hz <= highHz)
        if (inView.length === 0)
            return []
        // taken[row]: the occupied [left, right] of the row.
        const taken = []
        for (let row = 0; row < rows; ++row)
            taken.push([])
        for (const e of rankedEntries) {
            const left = Math.max(rowLeft(e.row), Math.min(rowRight(e.row) - e.w, e.labelAt - e.w / 2))
            taken[e.row].push([left, left + e.w])
        }
        const fits = (row, left, w, own) => left >= rowLeft(row) && left + w <= rowRight(row)
            && taken[row].every(t => t === own || left >= t[1] + gap || left + w + gap <= t[0])
        const labelText = list => list[0].call + (list.length > 1 ? " +" + (list.length - 1) : "")

        // By frequency; the newest station of a group gives it its name and frequency.
        const groups = []
        for (const s of inView.map((s, order) => ({ s: s, order: order })).sort((a, b) => a.s.hz - b.s.hz)) {
            const last = groups[groups.length - 1]
            if (last && s.s.hz - last.low <= sameHz)
                last.members.push(s)
            else
                groups.push({ low: s.s.hz, members: [s] })
        }
        const placed = []
        for (const group of groups) {
            const list = group.members.sort((a, b) => a.order - b.order).map(m => m.s)
            const at = (list[0].hz - lowHz) / span * width
            const w = textWidth(labelText(list))
            let done = false
            for (let row = 0; row < rows && !done; ++row) {
                const left = Math.max(rowLeft(row), Math.min(rowRight(row) - w, at - w / 2))
                if (!fits(row, left, w, null))
                    continue
                const box = [left, left + w]
                taken[row].push(box)
                placed.push({ list: list, at: at, row: row, box: box })
                done = true
            }
            if (done)
                continue
            // The label keeps its left edge and grows to the right.
            const near = placed.filter(p => p.box[1] + gap > at - w / 2 && p.box[0] < at + w / 2 + gap)
                               .sort((a, b) => Math.abs(a.at - at) - Math.abs(b.at - at))
            for (const p of near) {
                const wider = textWidth(labelText(p.list.concat(list)))
                if (!fits(p.row, p.box[0], wider, p.box))
                    continue
                p.list = p.list.concat(list)
                p.box[1] = p.box[0] + wider
                break
            }
        }
        return placed.map(p => ({ key: "station|" + p.list[0].call, text: labelText(p.list), hz: p.list[0].hz,
                                  memory: false, mark: true, stations: p.list, at: p.at, w: p.box[1] - p.box[0],
                                  labelAt: (p.box[0] + p.box[1]) / 2, row: p.row, tip: "" }))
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
            objectName: modelData.memory ? "memoryLabel" : modelData.stations ? "stationLabel" : modelData.mark ? "markLabel" : "spotLabel"
            text: modelData.text
            color: modelData.memory ? Theme.accent : modelData.mark ? Theme.good : Theme.text
            font.pixelSize: 11
            font.bold: modelData.memory || !!modelData.mark
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (parent.modelData.stations)
                        root.stationChosen(parent.modelData.stations[0])
                    else if (parent.modelData.mark)
                        root.markChosen(parent.modelData.key.slice(5), parent.modelData.hz)
                    else
                        root.tune(parent.modelData.hz)
                }
                ToolTip.visible: containsMouse
                ToolTip.text: !parent.modelData.stations ? parent.modelData.tip
                              : containsMouse ? root.stationsTip(parent.modelData.stations) : ""
            }
        }
    }
}
