// Divider between curve and waterfall: 8 px grab area containing a 2 px line
// Theme.accent, visible (80 %) only on hover, drag or focus.
// Arrow keys +-0.02, double-click = default. Used as a child of the split element.
import QtQuick
import QtQuick.Controls

Item {
    id: root
    property real fraction: 0.2
    property real minimum: 0.1
    property real maximum: 0.7
    property real standard: 0.2
    property string tip: ""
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
    ToolTip.visible: root.tip !== "" && mouse.containsMouse && !mouse.pressed
    ToolTip.delay: 800
    ToolTip.text: root.tip
}
