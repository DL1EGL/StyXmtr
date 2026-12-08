// Toggle button with colour state (AF Mute, VOX, Auto-Notch ...): on = face
// Theme.buttonOn, text white; off = Theme.button / Theme.text. Fusion
// draws gradient and frame from that. For selection buttons (VFO A, Split,
// area buttons) use checkable + highlighted instead: checked (Fusion blue).
import QtQuick
import QtQuick.Controls

Button {
    property bool on: false
    palette.button: on ? Theme.buttonOn : Theme.button
    palette.buttonText: on ? Theme.textOnColor : Theme.text
}
