// The colours of a scheme mixed from left (weak) to right (strong), as the
// displays mix them: linear between neighbours at equal spacing (component K23).
import QtQuick
import StyxMTR

Rectangle {
    id: bar
    // ["#rrggbb", ...]; user data, not design colours.
    property var colors: []

    implicitHeight: Theme.controlRow
    radius: 2
    color: "transparent"
    border.width: 1
    border.color: Theme.border
    clip: true

    Row {
        anchors.fill: parent
        anchors.margins: 1
        Repeater {
            model: Math.max(0, bar.colors.length - 1)
            delegate: Rectangle {
                required property int index
                width: parent.width / Math.max(1, bar.colors.length - 1)
                height: parent.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: bar.colors[index] }
                    GradientStop { position: 1; color: bar.colors[index + 1] }
                }
            }
        }
    }
}
