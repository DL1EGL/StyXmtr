// "On Air": white, bold, 12 px, padding 2 on Theme.bad with radius 3.
// Steady, no animation (R11).
import QtQuick
import QtQuick.Controls

Label {
    text: qsTr("On Air")
    color: Theme.textOnColor
    font.bold: true
    font.pixelSize: 12
    padding: 2
    background: Rectangle { color: Theme.bad; radius: 3 }
}
