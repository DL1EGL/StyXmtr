// A history over time like LogRunner's BeaconPlot and SMeterPlot:
// samples is a list of {t: ms since 1970, v: value}; the last `minutes`
// minutes are shown, the Y axis follows the values.
import QtQuick
import StyxMTR

Canvas {
    id: plot
    property var samples: []
    property int minutes: 5
    property color lineColor: Theme.meter
    // Label of a Y value.
    property var label: v => Theme.num(v, 1)
    // Fixed limits; NaN = from the values.
    property real yMin: NaN
    property real yMax: NaN
    // A dashed warning line (e.g. 11 dB for the MER); NaN = none.
    property real warnAt: NaN
    // Like the large spectrum: dark plot area, light blue line with fill
    // below it - colours from WaterfallItem.
    property bool scopeStyle: false
    // With scopeStyle: drawn like the spectrum of the band scope in the chosen
    // colour scheme (WaterfallItem::paintSpectrum, paintCurveFill): its background,
    // its trace colour, and below the trace the scheme's fill: a gradient from 70 %
    // at the noise floor to 22 % at the bottom edge, solid at 45 %, or none
    // (line only) (S-Plot; the fill since 17 Dec 2026).
    property bool spectrumStyle: false
    // Y labels inside the plot area (beacon sync offset): the area then spans
    // the full width.
    property bool labelsInside: false
    // A level scale as in the large waterfall (S-meter plot):
    // function (lo, hi) -> [{v, text, anchor}]. Labels inside on the left, from
    // each value a line to the right edge; the anchor line (S9) in gold.
    // When set it replaces the two edge values and counts as labelsInside.
    property var ticks: null
    // With a scale: the Y axis rounded to whole `snapDb`, at least `minSpan` high.
    property real snapDb: 0
    property real minSpan: 0

    implicitHeight: 120
    onSamplesChanged: requestPaint()
    onMinutesChanged: requestPaint()
    onTicksChanged: requestPaint()
    onWidthChanged: requestPaint()
    Connections {
        target: Theme
        function onDarkChanged() { plot.requestPaint() }
    }
    Connections {
        target: Theme
        function onScopeColorsChanged() { plot.requestPaint() }
    }
    Connections {
        target: ScopeSchemes
        function onChanged() { plot.requestPaint() }
        function onPreviewChanged() { plot.requestPaint() }
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.fillStyle = Theme.window
        ctx.fillRect(0, 0, width, height)
        const now = Date.now()
        const from = now - minutes * 60000
        const shown = samples.filter(s => s.t >= from && isFinite(s.v))
        const inside = labelsInside || !!ticks
        const left = inside ? 0.5 : 46, right = inside ? width - 0.5 : width - 6
        const top = inside ? 0.5 : 6, bottom = height - 18
        if (scopeStyle) {
            ctx.fillStyle = spectrumStyle ? "rgb(6, 10, 26)" : "rgb(10, 14, 26)"
            ctx.fillRect(left, top, right - left, bottom - top)
        }
        ctx.strokeStyle = scopeStyle ? "rgb(40, 50, 70)" : Theme.border
        ctx.lineWidth = 1
        ctx.strokeRect(left, top, right - left, bottom - top)
        ctx.fillStyle = Theme.dim
        ctx.font = "11px sans-serif"
        // Time axis: UTC at the ends and in the middle.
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
            // On whole levels, with one level of headroom, at least minSpan high.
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
            // As in WaterfallItem::paintLevels: S9 always, others only with one line height of clearance.
            const lines = ticks(lo, hi).filter(l => l.v >= lo && l.v <= hi)
                                       .sort((a, b) => (b.anchor ? 1 : 0) - (a.anchor ? 1 : 0))
            const used = []
            ctx.font = "10px sans-serif"
            for (const l of lines) {
                const y = Math.round(yOf(l.v)) + 0.5
                if (y < top + 6 || y > bottom - 3 || used.some(u => Math.abs(u - y) < 11))
                    continue
                used.push(y)
                ctx.strokeStyle = l.anchor ? "rgba(255, 200, 87, 0.59)" : "rgba(255, 255, 255, 0.16)"
                ctx.beginPath()
                ctx.moveTo(left + 30, y)
                ctx.lineTo(right, y)
                ctx.stroke()
                ctx.fillStyle = l.anchor ? "rgb(255, 200, 87)" : "rgb(170, 180, 200)"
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
        // Trace and fill of the colour scheme (scope_colors.cpp, scope_schemes.cpp).
        const scheme = Theme.scopeColors
        const curve = ScopeSchemes.curve(scheme)
        const fill = ScopeSchemes.fill(scheme)
        if (scopeStyle && spectrumStyle && shown.length > 1 && fill !== "line") {
            if (fill === "solid") {
                // Between the two ends of the gradient, as in paintCurveFill.
                ctx.fillStyle = Qt.rgba(curve.r, curve.g, curve.b, 0.45)
            } else {
                // Noise floor as in the spectrum: the median of the trace, 6 px above it.
                const ys = shown.map(s => yOf(s.v)).sort((a, b) => a - b)
                const floorY = Math.min(bottom, Math.max(top, ys[Math.floor(ys.length / 2)] - 6))
                const shade = ctx.createLinearGradient(0, floorY, 0, Math.max(bottom, floorY + 1))
                shade.addColorStop(0, Qt.rgba(curve.r, curve.g, curve.b, 0.70))
                shade.addColorStop(1, Qt.rgba(curve.r, curve.g, curve.b, 0.22))
                ctx.fillStyle = shade
            }
            ctx.beginPath()
            ctx.moveTo(xOf(shown[0].t), bottom)
            shown.forEach(s => ctx.lineTo(xOf(s.t), yOf(s.v)))
            ctx.lineTo(xOf(shown[shown.length - 1].t), bottom)
            ctx.closePath()
            ctx.fill()
        } else if (scopeStyle && !spectrumStyle && shown.length > 1) {
            ctx.fillStyle = ScopeSchemes.plotArea(scheme)
            ctx.beginPath()
            ctx.moveTo(xOf(shown[0].t), bottom)
            shown.forEach(s => ctx.lineTo(xOf(s.t), yOf(s.v)))
            ctx.lineTo(xOf(shown[shown.length - 1].t), bottom)
            ctx.closePath()
            ctx.fill()
        }
        ctx.strokeStyle = !scopeStyle ? lineColor : spectrumStyle ? curve : ScopeSchemes.plotCurve(scheme)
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
            // Last, so that the curve does not cover them: top and bottom, inside on the left.
            ctx.fillStyle = scopeStyle ? "rgb(200, 210, 225)" : Theme.text
            ctx.fillText(label(hi - pad), left + 4, top + 12)
            ctx.fillText(label(lo + pad), left + 4, bottom - 4)
        }
    }
}
