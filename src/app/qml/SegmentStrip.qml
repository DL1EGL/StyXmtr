// Which segments of a file have arrived: one box per segment from left to right,
// filled = received. With more segments than room one box stands for several and is
// filled once all of them are there. Used by the digital SSTV (HamDRM).
import QtQuick
import StyxMTR

Canvas {
    id: root
    // One character per segment, "1" = received
    property string segments: ""
    implicitHeight: 12
    onSegmentsChanged: requestPaint()
    onWidthChanged: requestPaint()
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
        // A box is at least 2 px wide, with a gap of 1 px from 4 px on.
        const boxes = Math.min(n, Math.max(1, Math.floor(width / 2)))
        const step = width / boxes
        const gap = step >= 4 ? 1 : 0
        for (let i = 0; i < boxes; ++i) {
            const from = Math.floor(i * n / boxes)
            const to = Math.max(from + 1, Math.floor((i + 1) * n / boxes))
            const whole = segments.substring(from, to).indexOf("0") < 0
            ctx.fillStyle = whole ? Theme.good : Theme.border
            ctx.fillRect(i * step, 0, step - gap, height)
        }
    }
}
