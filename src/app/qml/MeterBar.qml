// The bar of every level display: the instruments (Meter.qml) and the VU meter
// in Audio. Settings > Darstellung chooses for all of them at once:
//   meterStyle   "fine": about twice as many boxes as scale steps, all of the
//                same whole-pixel width with a 1 px gap;
//                "continuous": the colour zones without gaps, the deflection to
//                the pixel, thin scale marks at the step edges.
//   meterInertia "off": every reading as it comes; "mid": rises at once, falls
//                in about 300 ms; "strong": rises in about 100 ms, falls in
//                about 1.5 s. Peak hold always follows the raw reading.
// As in OBS (LogRunner): the whole scale stays visible dimmed, the deflection
// runs bright over it.
import QtQuick
import StyxMTR

Item {
    id: root
    // Share 0..1; below 0 means: no value.
    property real fraction: -1
    // Scale steps (colour zones): 15 for S-meter and VU, otherwise 12.
    property int segments: 12
    // Colour per scale step (index 0..segments-1); null = barColor everywhere.
    property var colorAt: null
    property color barColor: Theme.meter
    // Vertical bars fill from the bottom (VU in Audio).
    property bool vertical: false
    property bool peakHold: true
    // Without inertia regardless of the setting (PTT timer, temperatures).
    property bool inertia: true

    readonly property bool continuous: Theme.store.meterStyle === "continuous"
    readonly property string inertiaMode: inertia ? Theme.store.meterInertia : "off"
    readonly property real length: vertical ? height : width
    // Counting unit: a box, or a pixel when continuous. Fine: a box with its gap
    // takes a whole number of pixels near the length of half a scale step, so
    // every box is equally wide (alternating 5 and 6 px looked uneven); as many
    // as fit, the rest (less than one pitch) stays empty at the end.
    readonly property int pitch: Math.max(3, Math.round((length + 1) / (segments * 2)))
    readonly property int boxes: continuous ? Math.max(1, Math.round(length))
                                            : Math.max(segments, Math.floor((length + 1) / pitch))
    property real smoothed: 0
    readonly property real shown: fraction < 0 ? -1 : (inertiaMode === "off" ? fraction : smoothed)
    function countOf(share) { return share >= 0 ? Math.min(boxes, Math.floor(share * boxes + 1e-9)) : 0 }
    readonly property int litCount: countOf(shown)
    function zoneColor(step) { return colorAt ? colorAt(step) : barColor }

    PeakHold { id: peak; objectName: "peakHold"; count: root.countOf(root.fraction) }

    // Ballistics: exponential towards the reading, time constants per direction
    // (a third of the times above: after them 95 % of the way is done).
    property double lastTick: 0
    onFractionChanged: {
        if (fraction < 0)
            smoothed = 0
        else if (inertiaMode !== "strong" && (inertiaMode === "off" || fraction > smoothed))
            smoothed = fraction
    }
    Timer {
        interval: 33
        repeat: true
        running: root.inertiaMode !== "off" && root.fraction >= 0 && Math.abs(root.smoothed - root.fraction) > 0.0005
        onRunningChanged: root.lastTick = Date.now()
        onTriggered: {
            const now = Date.now()
            const dt = Math.max(0.001, (now - root.lastTick) / 1000)
            root.lastTick = now
            const up = root.fraction > root.smoothed
            const tau = up ? (root.inertiaMode === "strong" ? 0.033 : 0) : (root.inertiaMode === "strong" ? 0.5 : 0.1)
            const next = tau <= 0 ? root.fraction : root.smoothed + (root.fraction - root.smoothed) * (1 - Math.exp(-dt / tau))
            root.smoothed = Math.abs(next - root.fraction) <= 0.0005 ? root.fraction : next
        }
    }

    // A piece along the bar: from `from` with `size` pixels, from the left or the bottom.
    function pieceX(from) { return vertical ? 0 : from }
    function pieceY(from, size) { return vertical ? height - from - size : 0 }
    function pieceW(size) { return vertical ? width : size }
    function pieceH(size) { return vertical ? size : height }
    function zoneFrom(step) { return Math.round(step * length / segments) }

    // -- Boxes ("fine") --------------------------------------------------------
    // On whole pixels, all equally wide, so that every 1 px gap stays visible.
    Repeater {
        model: root.continuous ? 0 : root.boxes
        delegate: Rectangle {
            required property int index
            readonly property bool lit: index < root.litCount || (root.peakHold && index === peak.held - 1)
            readonly property real from: index * root.pitch
            readonly property real size: root.pitch - 1
            x: root.pieceX(from); y: root.pieceY(from, size)
            width: root.pieceW(size); height: root.pieceH(size)
            color: root.zoneColor(Math.floor(index * root.segments / root.boxes))
            opacity: lit ? 1 : 0.25
        }
    }

    // -- Continuous ------------------------------------------------------------
    // The zones dimmed, above them the same zones bright up to the deflection.
    Repeater {
        model: root.continuous ? root.segments : 0
        delegate: Rectangle {
            required property int index
            readonly property real from: root.zoneFrom(index)
            readonly property real size: root.zoneFrom(index + 1) - from
            x: root.pieceX(from); y: root.pieceY(from, size)
            width: root.pieceW(size); height: root.pieceH(size)
            color: root.zoneColor(index)
            opacity: 0.25
        }
    }
    Item {
        id: fill
        objectName: "meterFill"
        visible: root.continuous
        clip: true
        x: 0
        y: root.vertical ? root.height - height : 0
        width: root.vertical ? root.width : root.litCount
        height: root.vertical ? root.litCount : root.height
        Repeater {
            model: root.continuous ? root.segments : 0
            delegate: Rectangle {
                required property int index
                readonly property real from: root.zoneFrom(index)
                readonly property real size: root.zoneFrom(index + 1) - from
                // In bar coordinates; the clip grows from the start of the bar.
                x: root.pieceX(from)
                y: root.pieceY(from, size) - fill.y
                width: root.pieceW(size); height: root.pieceH(size)
                color: root.zoneColor(index)
            }
        }
    }
    // Scale marks at the step edges.
    Repeater {
        model: root.continuous ? root.segments - 1 : 0
        delegate: Rectangle {
            required property int index
            readonly property real from: root.zoneFrom(index + 1)
            x: root.pieceX(from); y: root.pieceY(from, 1)
            width: root.pieceW(1); height: root.pieceH(1)
            color: Theme.window
        }
    }
    // Peak hold: a bright 2 px mark.
    Rectangle {
        readonly property real from: Math.max(0, Math.min(root.length, peak.held) - 2)
        visible: root.continuous && root.peakHold && peak.held > 0
        x: root.pieceX(from); y: root.pieceY(from, 2)
        width: root.pieceW(2); height: root.pieceH(2)
        color: root.zoneColor(Math.min(root.segments - 1, Math.floor(from * root.segments / Math.max(1, root.length))))
    }
}
