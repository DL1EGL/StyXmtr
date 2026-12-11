// Header of a group in the right column when Settings > Darstellung >
// "Rechte Spalte" is "Gruppen": ▾/▸ and the name, like the header of a Section
// (K13), but as small and dim as the heading "Instrumente". A click opens or
// closes the group; the column remembers the state.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ToolButton {
    id: root
    property string title
    property bool open: true
    signal openToggled(bool open)
    Layout.fillWidth: true
    padding: 0
    leftPadding: 0
    rightPadding: 0
    font.pixelSize: 12
    font.bold: true
    palette.buttonText: Theme.dim
    text: (open ? "▾  " : "▸  ") + title
    contentItem: Label {
        text: root.text
        font: root.font
        color: Theme.dim
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
    }
    onClicked: {
        open = !open
        openToggled(open)
    }
}
