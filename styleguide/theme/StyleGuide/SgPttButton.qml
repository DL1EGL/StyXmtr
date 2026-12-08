// PTT: bold, full width. While transmitting the face is Theme.tx, text
// white, plus a solid Theme.tx area (radius 2) behind the Fusion
// gradient (z -0.5), so that the button glows a saturated red.
import QtQuick
import QtQuick.Controls

Button {
    id: root
    property bool lit: false
    text: "PTT"
    font.bold: true
    checkable: true
    checked: lit
    palette.button: lit ? Theme.tx : Theme.button
    palette.buttonText: lit ? Theme.textOnColor : Theme.text
    Rectangle {
        anchors.fill: parent
        z: -0.5
        radius: 2
        visible: root.lit
        color: Theme.tx
    }
}
