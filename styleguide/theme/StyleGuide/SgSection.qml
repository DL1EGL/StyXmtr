// Collapsible section: header "▾/▸  Title" (ToolButton, 13 px bold) or just a
// title (13 px bold, 1 px line above). Content: margin 8 left/right,
// 6 bottom, spacing 4. When collapsed the content is kept, just invisible.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string title
    property bool open: true
    property bool separator: true
    property bool showHeader: true
    property bool showTitle: false
    property bool titleLine: true
    readonly property real headerHeight: (separatorLine.visible ? separatorLine.height : 0)
                                         + (headerRow.visible ? headerRow.height : 0)
    default property alias content: body.data
    property alias headerExtras: extras.data
    signal toggled(bool open)
    spacing: 0
    visible: showHeader || open
    Layout.fillHeight: false

    Rectangle {
        id: separatorLine
        visible: root.separator && root.showHeader
        Layout.fillWidth: true
        implicitHeight: 1
        color: Theme.border
    }
    Rectangle {
        visible: root.showTitle && !root.showHeader && root.open && root.titleLine
        Layout.fillWidth: true
        Layout.topMargin: 6
        implicitHeight: 1
        color: Theme.border
    }
    Label {
        id: titleLabel
        visible: root.showTitle && !root.showHeader && root.open
        Layout.leftMargin: 8
        Layout.topMargin: 4
        Layout.bottomMargin: titleLabel.implicitHeight
        text: root.title
        font.bold: true
        font.pixelSize: 13
        color: Theme.text
    }
    RowLayout {
        id: headerRow
        visible: root.showHeader
        Layout.fillWidth: true
        spacing: 6
        ToolButton {
            text: (root.open ? "▾  " : "▸  ") + root.title
            font.bold: true
            font.pixelSize: 13
            onClicked: {
                root.open = !root.open
                root.toggled(root.open)
            }
        }
        RowLayout {
            id: extras
            spacing: 6
        }
        Item { Layout.fillWidth: true }
    }
    ColumnLayout {
        id: body
        visible: root.open
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        Layout.bottomMargin: 6
        spacing: 4
    }
}
