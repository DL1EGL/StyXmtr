// The bar of every level display: the instruments (Meter.qml) and the VU meter
// in Audio. Settings > Darstellung chooses for all of them at once:
//   meterStyle   "fine": boxes of 4 px with a 1 px gap, the same in every bar;
//                "continuous": the colour zones dimmed as background without
//                any division, a single line runs with the reading;
//                "band": the same background, bright from 0 up to the reading
//                (requested by the author, 13 Dec 2026).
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
    readonly property bool band: Theme.store.meterStyle === "band"
    // Without division: continuous and band count pixels and share the background.
    readonly property bool undivided: continuous || band
    readonly property string inertiaMode: inertia ? Theme.store.meterInertia : "off"
    readonly property real length: vertical ? height : width
    // Counting unit: a box, or a pixel when continuous. Fine: every bar has the
    // same division, a box of 4 px and a 1 px gap, whatever its scale steps
    // (12, 15 or 20 gave 6, 5 and 4 px and looked different); as many as fit,
    // the rest (less than one pitch) stays empty at the end.
    readonly property int pitch: 5
    readonly property int boxes: undivided ? Math.max(1, Math.round(length))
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
        model: root.undivided ? 0 : root.boxes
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
    // The zones dimmed as background, without division; on them a single line of
    // 2 px runs with the reading, in the colour of its zone.
    Repeater {
        model: root.undivided ? root.segments : 0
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
    // -- Band ------------------------------------------------------------------
    // Over the dimmed zones each zone bright from its start up to the reading,
    // without gaps, so the bar fills from 0 like a ribbon.
    Repeater {
        model: root.band ? root.segments : 0
        delegate: Rectangle {
            required property int index
            readonly property real from: root.zoneFrom(index)
            readonly property real size: Math.max(0, Math.min(root.zoneFrom(index + 1), root.litCount) - from)
            objectName: "meterFill"
            visible: size > 0 && root.shown >= 0
            x: root.pieceX(from); y: root.pieceY(from, size)
            width: root.pieceW(size); height: root.pieceH(size)
            color: root.zoneColor(index)
        }
    }
    function zoneAt(px) { return Math.min(segments - 1, Math.floor(px * segments / Math.max(1, length))) }
    Rectangle {
        id: level
        objectName: "meterLine"
        readonly property real from: Math.max(0, Math.min(root.length, root.litCount) - 2)
        visible: root.continuous && root.shown >= 0
        x: root.pieceX(from); y: root.pieceY(from, 2)
        width: root.pieceW(2); height: root.pieceH(2)
        color: root.zoneColor(root.zoneAt(from))
    }
    // Peak hold: a thinner, half-bright line, so that it is not taken for the reading.
    Rectangle {
        objectName: "meterPeakLine"
        readonly property real from: Math.max(0, Math.min(root.length, peak.held) - 1)
        visible: root.undivided && root.peakHold && peak.held > root.litCount
        x: root.pieceX(from); y: root.pieceY(from, 1)
        width: root.pieceW(1); height: root.pieceH(1)
        color: root.zoneColor(root.zoneAt(from))
        opacity: 0.6
    }
}
