// A collapsible section as in LogRunner's TRX window: header with ▾/▸ and
// label, below it the content. When collapsed the content stays (the controls
// keep their state), it is just invisible.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    property string title
    property bool open: true
    property bool separator: true
    // Without a header row: then it is expanded and collapsed from outside (buttons in the sidebar).
    property bool showHeader: true
    // A heading without a toggle, for sections that are opened from outside.
    property bool showTitle: false
    // The line above the heading; off when there already is one above.
    property bool titleLine: true
    readonly property real headerHeight: (separatorLine.visible ? separatorLine.height : 0)
                                         + (headerRow.visible ? headerRow.height : 0)
    default property alias content: body.data
    // Items on the right of the header (e.g. "Neu lesen").
    property alias headerExtras: extras.data
    signal toggled(bool open)
    spacing: 0
    // Without a header row and collapsed: remove it entirely. Otherwise the empty
    // section kept its height in the layout (S-meter plot closed: 202 px gap).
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
        objectName: "sectionTitle"
        visible: root.showTitle && !root.showHeader && root.open
        Layout.leftMargin: 8
        Layout.topMargin: 4
        // One font height of spacing to the following item.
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
            objectName: "sectionToggle"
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
