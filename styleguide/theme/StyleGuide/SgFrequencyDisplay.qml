// Large frequency display: digits mono bold (default 40 px, Theme.frequency,
// #555555 at 0 Hz), thousands separator 0.8 x size at 60 % opacity, the
// active digit underlined (height max(2, round(px/16)), offset
// -round(px*0.12)). Click upper half of a digit = up, lower half = down,
// the mouse wheel turns the digit.
import QtQuick

Row {
    id: root
    property double hz: 0
    property color color: Theme.frequency
    property int pixelSize: 40
    property double stepHz: 0
    signal digitTuned(double newHz)
    signal digitStep(double stepHz)

    readonly property string digits: hz > 0 ? Math.round(hz).toString() : "0"
    spacing: 0

    Repeater {
        model: root.digits.length
        delegate: Item {
            required property int index
            readonly property int power: root.digits.length - 1 - index
            readonly property bool dotAfter: power > 0 && power % 3 === 0
            width: digit.width + (dotAfter ? dot.width : 0)
            height: digit.height

            Text {
                id: digit
                text: root.digits[index]
                color: root.hz > 0 ? root.color : Theme.frequencyZero
                font.pixelSize: root.pixelSize
                font.family: Theme.monoFamily
                font.bold: true
            }
            Text {
                id: dot
                visible: dotAfter
                anchors.left: digit.right
                anchors.baseline: digit.baseline
                text: "."
                color: root.color
                opacity: 0.6
                font.pixelSize: root.pixelSize * 0.8
                font.family: Theme.monoFamily
            }
            Rectangle {
                visible: root.stepHz === Math.pow(10, power)
                anchors.left: digit.left
                anchors.right: digit.right
                anchors.top: digit.bottom
                anchors.topMargin: -Math.round(root.pixelSize * 0.12)
                height: Math.max(2, Math.round(root.pixelSize / 16))
                color: root.color
            }
            TapHandler {
                enabled: root.hz > 0
                onTapped: function (eventPoint, button) {
                    root.forceActiveFocus()
                    const step = Math.pow(10, power)
                    root.digitStep(step)
                    const up = eventPoint.position.y < digit.height / 2
                    const next = root.hz + (up ? step : -step)
                    if (next > 0)
                        root.digitTuned(next)
                }
            }
            SgWheel {
                onSteps: function (count) {
                    if (root.hz <= 0)
                        return
                    root.digitStep(Math.pow(10, power))
                    root.digitTuned(root.hz + count * Math.pow(10, power))
                }
            }
        }
    }
}
