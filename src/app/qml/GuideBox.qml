// A tick for the guide lines of one digital mode in the fine tuning view (Settings >
// Darstellung > Feinansicht), behind it a field with the line in its colour.
import QtQuick
import QtQuick.Controls
import StyxMTR

Row {
    id: root
    property alias text: box.text
    property alias checked: box.checked
    property alias toolTip: tip.text
    property color lineColor
    signal toggled(bool on)
    spacing: 6

    CheckBox {
        id: box
        objectName: "guideCheck"
        onToggled: root.toggled(checked)
        ToolTip {
            id: tip
            visible: box.hovered
            delay: 800
        }
    }
    // On the background of the band scope, so that the colour looks as in the display.
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: 12
        height: 12
        radius: 3
        color: Theme.guideColors.background
        border.color: Theme.border
        Rectangle {
            anchors.centerIn: parent
            width: 4
            height: 8
            color: root.lineColor
        }
    }
}
