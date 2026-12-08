// A colour of a scheme as a small square (component K22). A click sends
// clicked(); the page chooses the swatch and opens the colour dialog.
import QtQuick
import QtQuick.Controls
import StyxMTR

Rectangle {
    id: swatch
    // "#rrggbb"; user data, not a design colour.
    property string value: "#000000"
    property bool selected: false
    signal clicked()

    implicitWidth: Theme.controlRow
    implicitHeight: Theme.controlRow
    radius: 2
    color: value
    border.width: selected ? 2 : 1
    border.color: selected ? Theme.highlight : Theme.border
    opacity: enabled ? 1 : 0.5

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: swatch.clicked()
    }
    ToolTip.visible: mouse.containsMouse
    ToolTip.text: swatch.value
}
