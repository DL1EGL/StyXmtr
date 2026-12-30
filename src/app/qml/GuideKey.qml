// One entry of the legend above the detail view (USB-D, LSB-D): the guide line in its
// colour and the name of the digital mode. A click shows or hides its lines.
import QtQuick
import QtQuick.Controls
import StyxMTR

AbstractButton {
    id: root
    property color lineColor
    padding: 0
    opacity: checked ? 1 : 0.5
    activeFocusOnTab: true
    contentItem: Row {
        spacing: 4
        // On the background of the band scope, so that the colour looks as in the display.
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 12
            height: 12
            radius: 3
            color: Theme.guideColors.background
            border.color: root.visualFocus ? Theme.accent : Theme.border
            Rectangle {
                visible: root.checked
                anchors.centerIn: parent
                width: 4
                height: 8
                color: root.lineColor
            }
        }
        Label {
            text: root.text
            color: Theme.dim
        }
    }
}
