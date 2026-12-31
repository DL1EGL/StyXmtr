// The frequency display: every digit can be turned with the mouse wheel and
// clicked at the top or bottom.
import QtQuick
import StyxMTR

Row {
    id: root
    property double hz: 0
    property color color: Theme.frequency
    property int pixelSize: 40
    // Mouse wheel on digit n (units = 0): change the frequency by 10^n.
    signal digitTuned(double newHz)
    // Typed on the ten-key pad.
    signal entered(double newHz)
    // The digit last turned, as a step (10^n Hz) - for the mouse wheel on the
    // waterfall.
    signal digitStep(double stepHz)
    // The current tuning step: this digit is underlined. Clicking a digit makes
    // its position the step.
    property double stepHz: 0
    // Before the digits the VFO shown ("VFO A", "VFO B"), after them, in split,
    // whether it is the receive or the transmit VFO ("RX", "TX"); empty: nothing
    // (requested by the author, 18 Dec 2026). 16 px `dim`, on the baseline of the
    // digits, 8 px apart. Both places are as wide as the widest of the four texts
    // and stay reserved while a VFO is shown, so the digits do not move when A and
    // B or split change (reported 18 Dec 2026).
    property string vfoLabel: ""
    property real lowestHz: 70e6 // where the radio in use begins to receive
    property string roleLabel: ""
    // In the fixed font "VFO A" and "VFO B" are equally wide, so the label does
    // not move either (reported 19 Dec 2026); "RX" and "TX" are narrower.
    readonly property real labelWidth: Math.ceil(Math.max(metricsA.advanceWidth, metricsB.advanceWidth)) + 8

    readonly property string digits: hz > 0 ? Math.round(hz).toString() : "0"
    spacing: 0

    // A long press anywhere on the display opens the ten-key pad (requested by
    // the author, 21 Dec 2026); a short click still steps the digit. The entry
    // tunes like a digit, so the main window applies it the same way.
    TapHandler {
        objectName: "keypadPress"
        enabled: root.hz > 0
        onLongPressed: keypad.open()
    }
    FrequencyKeypad {
        id: keypad
        vfoHz: root.hz
        lowestHz: root.lowestHz
        onEntered: hz => root.entered(hz)
    }

    // The baseline of the digits, for the two labels.
    Text {
        id: digitProbe
        visible: false
        text: "0"
        font.pixelSize: root.pixelSize
        font.family: Fonts.mono
        font.bold: true
    }
    TextMetrics {
        id: metricsA
        font.pixelSize: 16
        font.family: Fonts.mono
        text: "VFO A"
    }
    TextMetrics {
        id: metricsB
        font.pixelSize: 16
        font.family: Fonts.mono
        text: "VFO B"
    }
    Text {
        objectName: "frequencyVfoLabel"
        visible: root.vfoLabel !== ""
        text: root.vfoLabel
        color: Theme.dim
        font.pixelSize: 16
        font.family: Fonts.mono
        width: root.labelWidth
        horizontalAlignment: Text.AlignRight
        rightPadding: 8
        y: Math.round(digitProbe.baselineOffset - baselineOffset)
    }

    Repeater {
        model: root.digits.length
        delegate: Item {
            required property int index
            readonly property int power: root.digits.length - 1 - index
            // In kHz (requested by the author, 21 Dec 2026): after the kHz digit
            // the decimal sign of the language, before it a space between the
            // groups of three instead of a dot.
            readonly property bool dotAfter: power > 0 && power % 3 === 0
            width: digit.width + (dotAfter ? dot.width : 0)
            height: digit.height

            Text {
                id: digit
                text: root.digits[index]
                color: root.hz > 0 ? root.color : "#555"
                font.pixelSize: root.pixelSize
                font.family: Fonts.mono
                font.bold: true
            }
            Text {
                id: dot
                visible: dotAfter
                anchors.left: digit.right
                anchors.baseline: digit.baseline
                text: power === 3 ? Theme.locale.decimalPoint : " "
                color: root.color
                opacity: 0.6
                font.pixelSize: root.pixelSize * 0.8
                font.family: Fonts.mono
            }
            Rectangle {
                objectName: "stepMark"
                visible: root.stepHz === Math.pow(10, power)
                anchors.left: digit.left
                anchors.right: digit.right
                anchors.top: digit.bottom
                anchors.topMargin: -Math.round(root.pixelSize * 0.12)
                height: Math.max(2, Math.round(root.pixelSize / 16))
                color: root.color
            }
            TapHandler {
                objectName: "digitTap"
                enabled: root.hz > 0
                // Upper half of the digit: one step up, lower half: one step down.
                // The digit becomes the step at the same time.
                onTapped: function (eventPoint, button) {
                    root.forceActiveFocus() // arrow keys act here, not in the most recently used field
                    const step = Math.pow(10, power)
                    root.digitStep(step)
                    const up = eventPoint.position.y < digit.height / 2
                    const next = root.hz + (up ? step : -step)
                    if (next > 0)
                        root.digitTuned(next)
                }
            }
            StepWheel {
                onSteps: function (count) {
                    if (root.hz <= 0)
                        return
                    root.digitStep(Math.pow(10, power))
                    root.digitTuned(root.hz + count * Math.pow(10, power))
                }
            }
        }
    }
    // The unit after the digits, like the labels: 16 px `dim` on the baseline, 8 px away.
    Text {
        objectName: "frequencyDisplayUnit"
        text: "kHz"
        color: Theme.dim
        font.pixelSize: 16
        font.family: Fonts.mono
        leftPadding: 8
        y: Math.round(digitProbe.baselineOffset - baselineOffset)
    }
    Text {
        objectName: "frequencyRoleLabel"
        visible: root.vfoLabel !== ""
        text: root.roleLabel
        color: Theme.dim
        font.pixelSize: 16
        font.family: Fonts.mono
        width: root.labelWidth
        leftPadding: 8
        y: Math.round(digitProbe.baselineOffset - baselineOffset)
    }
}
