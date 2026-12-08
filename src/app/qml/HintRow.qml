// Controls on the left, their explanation to the right. The left column has
// the same width on every page, so that the explanations line up below each
// other. Children go to the left.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: row
    property string hint: ""
    property color hintColor: Theme.dim
    // Below it, in the warning colour: what can go wrong.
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
        // Start small: otherwise the unwrapped text makes the page wide.
        Layout.preferredWidth: 240
        spacing: 6
        Label {
            objectName: row.objectName !== "" ? row.objectName + "Hint" : ""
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
