// The field for the registration key (start window and Settings > Registration).
// The key comes by e-mail, so it has to go in by paste: Ctrl+V (Cmd+V) works as
// in every text field, the right mouse button opens a menu with Cut, Copy, Paste
// and Select all (Qt 6.8 gives a TextField no menu of its own). Spaces and line
// breaks that come along from the mail are removed at once; the key has none.
import QtQuick
import QtQuick.Controls
import StyxMTR

TextField {
    id: field
    placeholderText: qsTr("Schlüssel PT1-…")
    selectByMouse: true
    // Keep the selection while the menu has the focus, otherwise Cut and Copy find nothing.
    persistentSelection: true

    onTextChanged: {
        const compact = text.replace(/\s+/g, "")
        if (compact !== text) {
            text = compact
            cursorPosition = text.length
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        cursorShape: Qt.IBeamCursor
        onClicked: (mouse) => {
            field.forceActiveFocus()
            editMenu.popup(mouse.x, mouse.y)
        }
    }

    Menu {
        id: editMenu
        objectName: "keyFieldMenu"
        MenuItem {
            text: qsTr("Ausschneiden")
            enabled: field.selectedText !== ""
            onTriggered: field.cut()
        }
        MenuItem {
            text: qsTr("Kopieren")
            enabled: field.selectedText !== ""
            onTriggered: field.copy()
        }
        MenuItem {
            objectName: "keyFieldPaste"
            text: qsTr("Einfügen")
            enabled: field.canPaste
            onTriggered: field.paste()
        }
        MenuItem {
            text: qsTr("Alles auswählen")
            enabled: field.text !== ""
            onTriggered: field.selectAll()
        }
        onClosed: field.forceActiveFocus()
    }
}
