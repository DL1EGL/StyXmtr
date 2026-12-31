// Fine tuning view in the band scope: tuned with a step of 100 Hz or less (wheel,
// arrow keys, frequency display, MIDI, console), the IF around the VFO appears in
// the top left corner, the mirror image of the instruments box at the right,
// spectrum above and waterfall below, from the same data as the detail view. It
// goes away by itself 10 s after the last tuning step. The section is the filter:
// from the VFO over FIL0 … FIL3, in USB and LSB the carrier at the edge.
import QtQuick
import QtQuick.Controls
import StyxMTR

Rectangle {
    id: root
    objectName: "fineTuneView"
    required property var radio
    // As high as the instruments box; the split between spectrum and waterfall from Settings > Darstellung > Feinansicht.
    property real boxHeight: 0
    // How long it stays after the last tuning step.
    property int hideMs: 10000
    property bool active: false
    readonly property bool usable: radio.connected && radio.mode !== "WFM"
    // The section in Hz from the carrier: from the VFO frequency over the filter set
    // (FIL0 … FIL3), i.e. from the VFO to the far edge of the filter, in USB above
    // it, in LSB below it; a filter on both sides (CW, AM, FM) from edge to edge
    // (requested by the author, 18 Dec 2026). Without a filter from the rig the
    // sections per mode from before: USB 250 Hz below to 1750 Hz above, LSB the
    // mirror image, CW ±0.25 kHz, AM and FM ±3.25 kHz, the others ±1.5 kHz.
    readonly property var rx: radio.rx
    readonly property bool hasFilter: !!rx && rx.filter_low !== undefined && rx.filter_high !== undefined
                                      && rx.filter_high > rx.filter_low
    readonly property var section: {
        if (hasFilter)
            return [Math.min(0, rx.filter_low), Math.max(0, rx.filter_high)]
        const mode = radio.mode || ""
        if (mode === "USB" || mode === "USB-D")
            return [-250, 1750]
        if (mode === "LSB" || mode === "LSB-D")
            return [-1750, 250]
        if (mode.startsWith("CW"))
            return [-250, 250]
        if (mode === "AM" || mode === "FM" || mode === "NFM")
            return [-3250, 3250]
        return [-1500, 1500]
    }
    // Half width the service delivers around the VFO: enough for the wider side.
    readonly property real wantedHz: Math.max(-section[0], section[1])
    readonly property var detail: radio.detailView || ({})
    // What arrives (an open detail view keeps its own span) and the part shown, in Hz
    // from the carrier.
    readonly property real dataSpan: detail.if_span_hz || wantedHz
    readonly property real lowHz: Math.max(section[0], -dataSpan)
    readonly property real highHz: Math.min(section[1], dataSpan)

    // Level with the instruments box: right of the level scale, below the frequency numbers.
    x: 34
    y: 18
    width: 240
    height: Math.round(boxHeight)
    z: 2
    // Can be switched off under Settings > Darstellung (requested by the author, 19 Dec 2026).
    property bool allowed: true
    // Shown by a slider under Settings > Darstellung > Feinansicht, also while
    // switched off there, until it goes away by itself.
    property bool previewing: false
    visible: (allowed || previewing) && active && usable && height > 20
    color: Theme.onScope.pane
    border.color: Theme.onScope.border
    radius: 2

    // Called on every tuning step of 100 Hz or less (Radio::fineTuning).
    function touch() {
        if (!usable)
            return
        active = true
        hideTimer.restart()
    }
    // A slider under Settings > Darstellung > Feinansicht moved: show the view with
    // the new values, gone 10 s after the last change like after tuning.
    function preview() {
        if (!usable)
            return
        previewing = true
        touch()
    }
    onActiveChanged: if (!active) previewing = false
    onVisibleChanged: radio.setFineView(visible ? wantedHz : 0)
    onWantedHzChanged: if (visible) radio.setFineView(wantedHz)
    onUsableChanged: if (!usable) active = false
    Component.onDestruction: radio.setFineView(0)

    Timer {
        id: hideTimer
        interval: root.hideMs
        // Not while the pointer rests on it.
        onTriggered: tuneArea.containsMouse ? restart() : (root.active = false)
    }

    // Ref. level, range and split from Settings > Darstellung > Feinansicht
    // (requested by the author, 20 Dec 2026; before fixed 0 dB, 60 dB and half and
    // half), whatever the detail view is set to.
    readonly property real scopeRef: Theme.store.fineTuneRef
    readonly property real scopeRange: Theme.store.fineTuneRange

    // Guide lines: where the signal has to lie so that its decoder catches it. Only of
    // what is in use (requested by the author, 31 Dec 2026): in RADE and RADE2 of that
    // mode, in USB-D and LSB-D (mirrored) of HamDRM and ALT-Modem while their panel is open.
    property bool hamdrmOpen: false
    property bool altOpen: false
    readonly property bool lsb: radio.mode === "LSB-D"
    readonly property var guideKeys: {
        if (radio.mode === "RADE")
            return ["rade1"]
        if (radio.mode === "RADE2")
            return ["rade2"]
        if (lsb || radio.mode === "USB-D")
            return (hamdrmOpen ? ["hamdrm"] : []).concat(altOpen ? ["alt"] : [])
        return []
    }
    readonly property var guides: radio.digitalGuides.filter(g => guideKeys.indexOf(g.key) >= 0)

    Trace {
        id: trace
        objectName: "fineTuneTrace"
        anchors.fill: parent
        anchors.margins: 1
        readonly property var floorDb: root.detail.if_floor_db
        points: floorDb !== undefined && floorDb !== null ? (root.detail.if_points || "") : ""
        dbBase: root.detail.db_base !== undefined ? root.detail.db_base : -130
        dbStep: root.detail.db_step !== undefined ? root.detail.db_step : 0.5
        bottomDb: (floorDb !== undefined && floorDb !== null ? floorDb : -120) - root.scopeRef - root.scopeRange * 16 / 144
        rangeDb: root.scopeRange * 160 / 144
        smoothing: Theme.smoothing; colors: Theme.scopeColors
        adaptRate: 0.06
        autoLevels: Theme.store.waterfallLevels !== "fixed"
        smoothKey: root.detail.if_center_hz || 0
        frame: root.detail.if_seq ?? -1
        view: "all"
        split: Theme.store.fineTuneSplit
        // VFO line red, the filter dashed red with a light area, as in the detail view.
        marker: 0.5
        markerColor: "#ff503c"
        passFrom: root.hasFilter ? 0.5 + root.rx.filter_low / (2 * root.dataSpan) : -1
        passTo: root.hasFilter ? 0.5 + root.rx.filter_high / (2 * root.dataSpan) : -1
        guides: root.guides.map(g => {
            const at = hz => 0.5 + (root.lsb ? -hz : hz) / (2 * root.dataSpan)
            return { low: at(g.lowHz), high: at(g.highHz), reach: g.reachHz / (2 * root.dataSpan),
                     color: "#ff8cf0" }
        })
        spanHz: 0
        viewFrom: 0.5 + root.lowHz / (2 * root.dataSpan)
        viewTo: 0.5 + root.highHz / (2 * root.dataSpan)

        // A click tunes to 10 Hz precision, the wheel by the step; both keep it open.
        MouseArea {
            id: tuneArea
            objectName: "fineTuneArea"
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.CrossCursor
            onClicked: function (mouse) {
                const hz = root.radio.frequencyHz + root.lowHz + mouse.x / width * (root.highHz - root.lowHz)
                root.radio.setFrequency(Math.round(hz / 10) * 10)
                root.touch()
            }
            onExited: if (root.active) hideTimer.restart()
            StepWheel {
                onSteps: count => {
                    root.radio.tuneSteps(count)
                    root.touch()
                }
            }
        }
    }
    Text {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 4
        objectName: "fineTuneSpan"
        // "±1,50 kHz" around the carrier, "0 … +2,80 kHz" or "−0,25 … +1,75 kHz" when
        // it is off centre.
        function signed(hz) {
            return hz === 0 ? "0" : (hz < 0 ? "\u2212" : "+") + Theme.num(Math.abs(hz) / 1000, 2)
        }
        text: root.lowHz === -root.highHz
              ? "±" + Theme.num(root.highHz / 1000, 2) + " kHz"
              : signed(root.lowHz) + " \u2026 " + signed(root.highHz) + " kHz"
        color: Theme.onScope.dim
        font.pixelSize: 10
    }
}
