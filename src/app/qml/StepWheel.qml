// Mouse wheel in whole notches, also from Magic Mouse and trackpad.
//
// A mouse wheel reports 120 units per notch. The Magic Mouse on the Mac reports
// a swipe as many small partial steps with inertia and counts as a trackpad in
// Qt. Here the units are accumulated until a whole notch is complete; the
// inertia after letting go does not count, otherwise the frequency would keep running.
// steps(n, modifiers): n notches, positive upwards.
import QtQuick

WheelHandler {
    id: wheel
    target: null
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    // Units per notch; a classic mouse wheel delivers exactly one.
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
