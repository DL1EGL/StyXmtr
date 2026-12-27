// Dragging the VFO line with the mouse, in the band scope and in the detail view:
// the line stays under the pointer until the button is released, on the grid of the
// step of the large frequency display. Without movement a press stays a click.
import QtQuick
import StyxMTR

Item {
    id: root
    required property var radio
    // Not on the air, not in RADE (leaving the DIGI segment switches the mode) and
    // not with the VFO lock; the place of use may add its own reason.
    property bool usable: true
    readonly property bool allowed: usable && radio.connected && !radio.transmit.onAir
                                    && !(radio.mode || "").startsWith("RADE") && !(radio.vfo || ({})).vfo_lock
    property bool held: false    // pressed on the line
    property bool active: false  // moved far enough: dragging
    property bool swallow: false // this press dragged: no click
    property real hz0: 0         // the VFO when grabbed
    property real hz: 0
    property real sent: 0
    property real x0: 0
    property real low: 0
    property real high: 0
    property real perPixel: 0
    onAllowedChanged: if (!allowed) cancel()

    // The scale as it is now applies to the whole drag: on a direct band the LO, and
    // with it the image, may jump on the way and must not feed back.
    function begin(x, lowHz, highHz, width) {
        x0 = x
        low = lowHz
        high = highHz
        perPixel = (highHz - lowHz) / width
        hz0 = radio.frequencyHz
        hz = hz0
        sent = hz0
        held = true
    }
    function moveTo(x) {
        if (!active && Math.abs(x - x0) < 4)
            return
        active = true
        swallow = true
        const step = Math.max(1, radio.stepHz)
        const wanted = Math.round((hz0 + (x - x0) * perPixel) / step) * step
        if (wanted < low || wanted > high)
            return
        hz = wanted
        if (!sendTimer.running)
            sendTimer.start()
    }
    function send() {
        if (!active || hz === sent)
            return
        sent = hz
        radio.setFrequency(hz)
    }
    function finish() {
        sendTimer.stop()
        send()
        held = false
        active = false
    }
    // Stops where the VFO is, without a last step.
    function cancel() {
        sendTimer.stop()
        if (held)
            swallow = true
        held = false
        active = false
    }
    // To the rig at most every 80 ms, a tuning step blocks the window.
    Timer {
        id: sendTimer
        interval: 80
        onTriggered: root.send()
    }
}
