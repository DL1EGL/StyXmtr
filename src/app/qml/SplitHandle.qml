// The divider between curve and waterfall as in LogRunner (scope.split,
// DetailView): drag, arrow keys, double-click resets. Sits as a child in
// the item whose height it splits; fraction is the share at the top.
import QtQuick
import QtQuick.Controls
import StyxMTR

Item {
    id: root
    property real fraction: 0.2
    property real minimum: 0.1
    property real maximum: 0.7
    property real standard: 0.2
    signal moved(real fraction)

    function setTo(value) {
        moved(Math.round(Math.max(minimum, Math.min(maximum, value)) * 100) / 100)
    }

    anchors.left: parent.left
    anchors.right: parent.right
    y: parent.height * fraction - height / 2
    height: 8
    activeFocusOnTab: true
    Keys.onUpPressed: setTo(fraction - 0.02)
    Keys.onDownPressed: setTo(fraction + 0.02)

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 2
        color: Theme.accent
        opacity: mouse.containsMouse || mouse.pressed || root.activeFocus ? 0.8 : 0
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.SizeVerCursor
        preventStealing: true
        onPressed: root.forceActiveFocus()
        onPositionChanged: function (event) {
            if (pressed)
                root.setTo(mapToItem(root.parent, event.x, event.y).y / root.parent.height)
        }
        onDoubleClicked: root.setTo(root.standard)
    }
    ToolTip.visible: mouse.containsMouse && !mouse.pressed
    ToolTip.delay: 800
    ToolTip.text: qsTr("Aufteilung zwischen Kurve und Wasserfall")
}
