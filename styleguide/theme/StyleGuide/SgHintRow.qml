// Settings row: controls on the left (at least 380 wide, spacing 8),
// hint (12 px, dim, wrapping) and warning (12 px, warn) on the right. Spacing 24.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: row
    property string hint: ""
    property color hintColor: Theme.dim
    property string warning: ""
    property real leftWidth: 380
    default property alias content: left.data

    Layout.fillWidth: true
    spacing: 24

    ColumnLayout {
        id: left
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: Math.max(implicitWidth, row.leftWidth)
        Layout.maximumWidth: Math.max(implicitWidth, row.leftWidth)
        spacing: 8
    }
    ColumnLayout {
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: true
        Layout.preferredWidth: 240
        spacing: 6
        Label {
            Layout.fillWidth: true
            visible: text !== ""
            wrapMode: Text.WordWrap
            color: row.hintColor
            font.pixelSize: 12
            text: row.hint
        }
        Label {
            Layout.fillWidth: true
            visible: text !== ""
            wrapMode: Text.WordWrap
            color: Theme.warn
            font.pixelSize: 12
            text: row.warning
        }
    }
}
