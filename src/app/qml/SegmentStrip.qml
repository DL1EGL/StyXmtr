// Which segments of a file have arrived: one box per segment from left to right, or
// from the bottom up when `vertical`, filled = received. With more segments than room one box stands for several and is
// filled once all of them are there. Used by the digital SSTV (HamDRM).
import QtQuick
import StyxMTR

Canvas {
    id: root
    // One character per segment, "1" = received
    property string segments: ""
    property bool vertical: false
    property color fillColor: Theme.good
    implicitWidth: 12
    implicitHeight: 12
    onSegmentsChanged: requestPaint()
    onFillColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections {
        target: Theme
        function onDarkChanged() { root.requestPaint() }
    }
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const n = segments.length
        if (n === 0)
            return
        const length = vertical ? height : width
        // A box is at least 2 px long, with a gap of 1 px from 4 px on.
        const boxes = Math.min(n, Math.max(1, Math.floor(length / 2)))
        const step = length / boxes
        const gap = step >= 4 ? 1 : 0
        for (let i = 0; i < boxes; ++i) {
            const from = Math.floor(i * n / boxes)
            const to = Math.max(from + 1, Math.floor((i + 1) * n / boxes))
            const whole = segments.substring(from, to).indexOf("0") < 0
            ctx.fillStyle = whole ? root.fillColor : Theme.border
            if (vertical)
                ctx.fillRect(0, height - (i + 1) * step + gap, width, step - gap)
            else
                ctx.fillRect(i * step, 0, step - gap, height)
        }
    }
}
