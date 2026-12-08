// Gallery helper: a Fusion button whose state (hovered, pressed,
// keyboard focus) is fixed, so that all states can be seen side by side.
// It is drawn with Fusion's own ButtonPanel.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Fusion.impl

Button {
    id: b
    property bool forceHover: false
    property bool forceDown: false
    property bool forceFocus: false

    Item {
        id: fake
        visible: false
        property bool down: b.forceDown || b.down
        property bool hovered: b.forceHover || b.hovered
        property bool checked: b.checked
        property bool flat: b.flat
        property bool visualFocus: b.forceFocus || b.visualFocus
        property bool highlighted: b.highlighted
    }
    background: ButtonPanel {
        implicitWidth: 80
        implicitHeight: 24
        control: fake
        highlighted: b.highlighted
        enabled: b.enabled
    }
}
