// Mouse wheel on controls and digits: 120 units (one notch) = one step;
// the touchpad accumulates fractions, inertial scrolling (momentum) does not count.
// With Shift ten steps (the control decides).
import QtQuick

WheelHandler {
    id: wheel
    target: null
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    property real unitsPerStep: 120
    property real rest: 0
    signal steps(int count, int modifiers)

    onWheel: function (event) {
        if (event.phase === Qt.ScrollMomentum)
            return
        if (event.phase === Qt.ScrollBegin)
            rest = 0
        const delta = event.angleDelta.y
        if (delta === 0)
            return
        rest += delta
        const count = rest > 0 ? Math.floor(rest / unitsPerStep) : Math.ceil(rest / unitsPerStep)
        if (count !== 0) {
            rest -= count * unitsPerStep
            steps(count, event.modifiers)
        }
    }
}
