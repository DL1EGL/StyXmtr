// Status bar: 26 high, background Theme.shadow, margins 10, spacing 18,
// all texts and ToolButtons 12 px (ToolButtons 22 high). Content as children.
import QtQuick
import QtQuick.Layouts

Rectangle {
    default property alias content: row.data
    Layout.fillWidth: true
    implicitHeight: Theme.statusBarHeight
    color: Theme.shadow
    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 18
    }
}
