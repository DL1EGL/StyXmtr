// Toggle button with a device state (AF Mute, VOX, Auto-Notch ...): on = the
// blue frame of a selected button (checked + highlighted, as VFO A), not
// checkable, so the state comes from the device and not from the click. Since
// 18 Dec 2026; before, on had the face Theme.buttonOn with white text.
import QtQuick
import QtQuick.Controls

Button {
    property bool on: false
    checked: on
    highlighted: on
}
