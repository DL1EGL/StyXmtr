// Label on the left (dim, 128), own box 18 x 18, radius 3, check mark
// "✓" 13 px. Own box, because the Fusion box disappeared in the dark theme.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root
    property string label
    property bool value: false
    property bool available: true
    property int labelWidth: Theme.labelWidth
    property bool uniform: false
    readonly property alias checked: box.checked
    signal toggled(bool on)
    spacing: 6
    Layout.preferredHeight: uniform ? Theme.controlRow : -1
    enabled: available

    Label {
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: root.labelWidth
        elide: Text.ElideRight
    }
    CheckBox {
        id: box
        leftPadding: 0
        topPadding: 0
        bottomPadding: 0
        onToggled: root.toggled(checked)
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
