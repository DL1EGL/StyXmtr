// A switch as in LogRunner's "Gerät bedienen" (operate device): label on the left,
// check mark on the right. "checked" shows the check mark, "value" comes from the device.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property string label
    property bool value: false
    property bool available: true
    // As with CtlSlider/CtlChoice: this keeps the box aligned with the controls above.
    property int labelWidth: 128
    readonly property alias checked: box.checked
    // How wide the label is by itself (for a tight labelWidth).
    readonly property real labelImplicitWidth: checkLabel.implicitWidth
    signal toggled(bool on)
    spacing: 6
    // In the operate-device area: all rows the same height (Theme.controlRow).
    property bool uniform: false
    Layout.preferredHeight: uniform ? Theme.controlRow : -1
    enabled: available

    Label {
        id: checkLabel
        objectName: "checkLabel"
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: root.labelWidth
        elide: Text.ElideRight
    }
    CheckBox {
        id: box
        objectName: "checkBox"
        leftPadding: 0 // box left-aligned
        // No taller than a button: this keeps Repeat in the row of M1.
        topPadding: 0
        bottomPadding: 0
        onToggled: root.toggled(checked)
        // Own box: the style's box disappeared in the dark theme.
        indicator: Rectangle {
            implicitWidth: 18
            implicitHeight: 18
            x: box.leftPadding
            y: (box.height - height) / 2
            radius: 3
            color: Theme.field
            border.color: box.enabled ? Theme.dim : Theme.border
            Text {
                anchors.centerIn: parent
                visible: box.checked
                text: "✓"
                color: box.enabled ? Theme.text : Theme.dim
                font.pixelSize: 13
            }
        }
    }
    Binding {
        target: box
        property: "checked"
        value: root.value
        restoreMode: Binding.RestoreNone
    }
}
