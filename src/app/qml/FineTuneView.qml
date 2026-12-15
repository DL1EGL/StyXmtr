// Fine tuning view in the band scope: tuned with a step below 100 Hz on the band
// scope, the IF around the VFO appears at the left, spectrum above and waterfall
// below the divider, from the same data as the detail view. It goes away by itself
// 10 s after the last tuning step. The section follows the mode.
import QtQuick
import QtQuick.Controls
import QtCore
import StyxMTR

Rectangle {
    id: root
    objectName: "fineTuneView"
    required property var radio
    // The line between spectrum and waterfall, and the height of the band scope.
    property real dividerY: 0
    property real scopeHeight: 0
    // How long it stays after the last tuning step.
    property int hideMs: 10000
    property bool active: false
    readonly property bool usable: radio.connected && radio.mode !== "WFM"
    // Half width around the VFO per mode: CW ±0.5 kHz, AM and FM ±6.5 kHz, the
    // others (SSB, data, RADE) ±3 kHz, so that the filter fits.
    readonly property real wantedHz: {
        const mode = radio.mode || ""
        if (mode.startsWith("CW"))
            return 500
        if (mode === "AM" || mode === "FM" || mode === "NFM")
            return 6500
        return 3000
    }
    readonly property var detail: radio.detailView || ({})
    // What arrives (an open detail view keeps its own span) and the part shown.
    readonly property real dataSpan: detail.if_span_hz || wantedHz
    readonly property real span: Math.min(dataSpan, wantedHz)

    // From the middle: a quarter of the spectrum up, a quarter of the waterfall down.
    x: 34
    y: Math.round(dividerY * 0.75)
    width: 220
    height: Math.round(dividerY * 0.25 + (scopeHeight - dividerY) * 0.25)
    z: 2
    visible: active && usable && height > 20
    color: Theme.onScope.pane
    border.color: Theme.onScope.border
    radius: 2

    // Called on every tuning step with a step below 100 Hz.
    function touch() {
        if (!usable)
            return
        active = true
        hideTimer.restart()
    }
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

    // Range and ref. level as set in the detail view.
    Settings {
        id: store
        category: "ui/detail"
        property real ifRange: 60
        property real ifRef: 0
    }

    Trace {
        id: trace
        objectName: "fineTuneTrace"
        anchors.fill: parent
        anchors.margins: 1
        readonly property var floorDb: root.detail.if_floor_db
        points: floorDb !== undefined && floorDb !== null ? (root.detail.if_points || "") : ""
        dbBase: root.detail.db_base !== undefined ? root.detail.db_base : -130
        dbStep: root.detail.db_step !== undefined ? root.detail.db_step : 0.5
        bottomDb: (floorDb !== undefined && floorDb !== null ? floorDb : -120) - store.ifRef - store.ifRange * 16 / 144
        rangeDb: store.ifRange * 160 / 144
        smoothing: Theme.smoothing; colors: Theme.scopeColors
        adaptRate: 0.06
        autoLevels: Theme.store.waterfallLevels !== "fixed"
        smoothKey: root.detail.if_center_hz || 0
        frame: root.detail.if_seq ?? -1
        // The divider on the divider of the band scope.
        view: "all"
        split: height > 0 ? Math.max(0.05, Math.min(0.95, (root.dividerY - root.y - 1) / height)) : 0.5
        // VFO line red, the filter dashed red with a light area, as in the detail view.
        marker: 0.5
        markerColor: "#ff503c"
        readonly property var rx: root.radio.rx
        readonly property bool hasFilter: !!rx && rx.filter_low !== undefined && rx.filter_high !== undefined
                                          && rx.filter_high > rx.filter_low
        passFrom: hasFilter ? 0.5 + rx.filter_low / (2 * root.dataSpan) : -1
        passTo: hasFilter ? 0.5 + rx.filter_high / (2 * root.dataSpan) : -1
        spanHz: 0
        viewFrom: 0.5 - root.span / (2 * root.dataSpan)
        viewTo: 0.5 + root.span / (2 * root.dataSpan)

        // A click tunes to 10 Hz precision, the wheel by the step; both keep it open.
        MouseArea {
            id: tuneArea
            objectName: "fineTuneArea"
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.CrossCursor
            onClicked: function (mouse) {
                const hz = root.radio.frequencyHz + (mouse.x / width - 0.5) * 2 * root.span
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
        text: "±" + Theme.num(root.span / 1000, 2) + " kHz"
        color: Theme.onScope.dim
        font.pixelSize: 10
    }
}
