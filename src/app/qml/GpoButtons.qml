// The buttons of the group "GPO": GPO 1 to GPO 8, each switches the USB relays set to
// it under Settings > IO-Steuerung. Named under Settings > User-Btn. Not a toggle
// button of its own: the blue frame shows whether the GPO is on.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

GridLayout {
    id: root
    required property var radio
    columns: 2
    columnSpacing: 6
    rowSpacing: 6
    Repeater {
        model: root.radio.gpos.length
        Button {
            required property int index
            readonly property var gpo: root.radio.gpos[index] ?? ({ number: index + 1, name: "", on: false, assigned: false })
            readonly property string standardName: "GPO " + gpo.number
            objectName: "gpoButton_" + (index + 1)
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: (gpo.name || standardName).replace(/&/g, "&&") // "&" would mark a shortcut
            Accessible.name: gpo.name || standardName
            enabled: gpo.assigned
            checked: gpo.on
            highlighted: gpo.on
            onClicked: root.radio.setGpo(gpo.number, !gpo.on)
            HoverHandler { id: hover } // also over a disabled button
            ToolTip.visible: hover.hovered
            ToolTip.delay: 600
            ToolTip.text: (gpo.name ? standardName + ": " + gpo.name : standardName)
                          + (gpo.assigned ? "" : "\n" + qsTr("Kein Relais zugeordnet (Einstellungen > IO-Steuerung)"))
        }
    }
}
