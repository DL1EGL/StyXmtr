// Header of a group in the right column when Settings > Darstellung >
// "Aufteilung" is "Gruppen": ▾/▸ and the name, like the header of a Section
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
    // As high as a button of the column (requested by the author, 11 Dec 2026);
    // 0 keeps the height of the text (Instrumente, whose place stays).
    property real buttonHeight: 0
    Layout.fillWidth: true
    Layout.preferredHeight: buttonHeight > 0 ? buttonHeight : implicitHeight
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
