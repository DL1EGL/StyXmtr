// History over time (S-Plot, MER, beacon level) as a Canvas. Drawing rules
// see STYLEGUIDE.md 5.4. samples = [{t: ms, v: value}, ...].
import QtQuick

Canvas {
    id: plot
    property var samples: []
    property int minutes: 5
    property color lineColor: Theme.meter
    property var label: v => v.toFixed(1)
    property real yMin: NaN
    property real yMax: NaN
    property real warnAt: NaN
    property bool scopeStyle: false
    property bool labelsInside: false
    // Function (lo, hi) -> [{v, text, anchor}], e.g. S units with S9 as anchor.
    property var ticks: null
    property real snapDb: 0
    property real minSpan: 0
    // Fixed "now" timestamp for reproducible images; 0 = Date.now().
    property double now: 0

    implicitHeight: 120
    onSamplesChanged: requestPaint()
    onMinutesChanged: requestPaint()
    onTicksChanged: requestPaint()
    onWidthChanged: requestPaint()
    Connections {
        target: Theme
        function onDarkChanged() { plot.requestPaint() }
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.fillStyle = Theme.window
        ctx.fillRect(0, 0, width, height)
        const now = plot.now > 0 ? plot.now : Date.now()
        const from = now - minutes * 60000
        const shown = samples.filter(s => s.t >= from && isFinite(s.v))
        const inside = labelsInside || !!ticks
        const left = inside ? 0.5 : 46, right = inside ? width - 0.5 : width - 6
        const top = inside ? 0.5 : 6, bottom = height - 18
        if (scopeStyle) {
            ctx.fillStyle = Theme.plotScopeArea
            ctx.fillRect(left, top, right - left, bottom - top)
        }
        ctx.strokeStyle = scopeStyle ? Theme.plotScopeFrame : Theme.border
        ctx.lineWidth = 1
        ctx.strokeRect(left, top, right - left, bottom - top)
        ctx.fillStyle = Theme.dim
        ctx.font = "11px sans-serif"
        const stamp = ms => new Date(ms).toISOString().substring(11, 16)
        ctx.fillText(stamp(from), left, height - 4)
        ctx.fillText(stamp((from + now) / 2), (left + right) / 2 - 14, height - 4)
        ctx.fillText(stamp(now), right - 32, height - 4)
        if (shown.length === 0) {
            ctx.fillText("–", (left + right) / 2, (top + bottom) / 2)
            return
        }
        let lo = isNaN(yMin) ? Math.min(...shown.map(s => s.v)) : yMin
        let hi = isNaN(yMax) ? Math.max(...shown.map(s => s.v)) : yMax
        if (!isNaN(warnAt)) {
            lo = Math.min(lo, warnAt)
            hi = Math.max(hi, warnAt)
        }
        if (hi - lo < 1e-6) {
            lo -= 1
            hi += 1
        }
        let pad = (hi - lo) * 0.08
        if (ticks && snapDb > 0) {
            lo = Math.floor((lo - snapDb / 2) / snapDb) * snapDb
            hi = Math.ceil((hi + snapDb / 2) / snapDb) * snapDb
            while (hi - lo < minSpan) {
                lo -= snapDb
                if (hi - lo < minSpan)
                    hi += snapDb
            }
            pad = 0
        }
        lo -= pad
        hi += pad
        const yOf = v => bottom - (v - lo) / (hi - lo) * (bottom - top)
        const xOf = t => left + (t - from) / (now - from) * (right - left)
        if (ticks) {
            const lines = ticks(lo, hi).filter(l => l.v >= lo && l.v <= hi)
                                       .sort((a, b) => (b.anchor ? 1 : 0) - (a.anchor ? 1 : 0))
            const used = []
            ctx.font = "10px sans-serif"
            for (const l of lines) {
                const y = Math.round(yOf(l.v)) + 0.5
                if (y < top + 6 || y > bottom - 3 || used.some(u => Math.abs(u - y) < 11))
                    continue
                used.push(y)
                ctx.strokeStyle = l.anchor ? Theme.plotAnchorLine : Theme.plotTickLine
                ctx.beginPath()
                ctx.moveTo(left + 30, y)
                ctx.lineTo(right, y)
                ctx.stroke()
                ctx.fillStyle = l.anchor ? Theme.anchor : Theme.plotTickText
                ctx.fillText(l.text, left + 2, y + 3.5)
            }
            ctx.font = "11px sans-serif"
            ctx.fillStyle = Theme.dim
        } else if (!labelsInside) {
            ctx.fillText(label(hi - pad), 2, top + 10)
            ctx.fillText(label(lo + pad), 2, bottom)
        }
        if (!isNaN(warnAt)) {
            ctx.strokeStyle = Theme.warn
            ctx.setLineDash([4, 4])
            ctx.beginPath()
            ctx.moveTo(left, yOf(warnAt))
            ctx.lineTo(right, yOf(warnAt))
            ctx.stroke()
            ctx.setLineDash([])
        }
        if (scopeStyle && shown.length > 1) {
            ctx.fillStyle = Theme.plotArea
            ctx.beginPath()
            ctx.moveTo(xOf(shown[0].t), bottom)
            shown.forEach(s => ctx.lineTo(xOf(s.t), yOf(s.v)))
            ctx.lineTo(xOf(shown[shown.length - 1].t), bottom)
            ctx.closePath()
            ctx.fill()
        }
        ctx.strokeStyle = scopeStyle ? Theme.plotCurve : lineColor
        ctx.lineWidth = scopeStyle ? 1 : 1.5
        ctx.beginPath()
        shown.forEach((s, i) => {
            if (i === 0)
                ctx.moveTo(xOf(s.t), yOf(s.v))
            else
                ctx.lineTo(xOf(s.t), yOf(s.v))
        })
        ctx.stroke()
        if (labelsInside && !ticks) {
            ctx.fillStyle = scopeStyle ? Theme.plotValueText : Theme.text
            ctx.fillText(label(hi - pad), left + 4, top + 12)
            ctx.fillText(label(lo + pad), left + 4, bottom - 4)
        }
    }
}
