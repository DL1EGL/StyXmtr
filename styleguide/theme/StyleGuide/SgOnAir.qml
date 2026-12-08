// "On Air": white, bold, 12 px, padding 2 on Theme.bad with radius 3.
// Blinks while transmitting: opacity to 0.45 in 600 ms, back to 1.0
// in 600 ms, endless, linear (the only animation in the application).
import QtQuick
import QtQuick.Controls

Label {
    id: root
    property bool running: true
    text: qsTr("On Air")
    color: Theme.textOnColor
    font.bold: true
    font.pixelSize: 12
    padding: 2
    background: Rectangle { color: Theme.bad; radius: 3 }
    SequentialAnimation on opacity {
        running: root.running
        loops: Animation.Infinite
        NumberAnimation { to: 0.45; duration: 600 }
        NumberAnimation { to: 1.0; duration: 600 }
    }
}
