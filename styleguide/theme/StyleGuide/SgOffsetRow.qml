// RIT/XIT row: button (56 wide, checkable, highlighted when on) - slider
// -2500..+2500 Hz with fill from the zero point (Fusion SliderGroove with
// offset/progress) - value right-aligned "+120 Hz" (width of "+2500 Hz" + 2).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Fusion.impl
import QtQuick.Layouts

RowLayout {
    id: line
    property string name: "RIT"
    property bool on: false
    property real offset: 0
    property real from: -2500
    property real to: 2500
    property real stepSize: 10
    property bool usable: true
    signal toggled(bool on)
    signal moved(real value)
    signal reset()
    Layout.fillWidth: true
    spacing: 6

    FontMetrics { id: offsetMetrics }
    readonly property int valueWidth: Math.ceil(offsetMetrics.advanceWidth("+2500 Hz")) + 2

    Button {
        text: line.name
        implicitWidth: 56
        checkable: true
        checked: line.on
        highlighted: checked
        enabled: line.usable
        onClicked: line.toggled(checked)
        onPressAndHold: line.reset()
    }
    Slider {
        id: offsetSlider
        Layout.fillWidth: true
        from: line.from
        to: line.to
        stepSize: line.stepSize
        snapMode: Slider.SnapAlways
        enabled: line.usable
        background: SliderGroove {
            readonly property real zero: (0 - offsetSlider.from) / (offsetSlider.to - offsetSlider.from)
            control: offsetSlider
            offset: Math.min(zero, offsetSlider.visualPosition)
            progress: Math.max(zero, offsetSlider.visualPosition)
            visualProgress: offsetSlider.visualPosition
        }
        onMoved: line.moved(Math.round(value))
        SgWheel {
            onSteps: function (count, modifiers) {
                if (!offsetSlider.enabled)
                    return
                const n = (modifiers & Qt.ShiftModifier) ? 10 : 1
                offsetSlider.value = Math.max(offsetSlider.from, Math.min(offsetSlider.to,
                                              offsetSlider.value + count * n * offsetSlider.stepSize))
                line.moved(Math.round(offsetSlider.value))
            }
        }
    }
    Binding {
        target: offsetSlider
        property: "value"
        value: Math.round(line.offset)
        when: !offsetSlider.pressed
        restoreMode: Binding.RestoreNone
    }
    Label {
        Layout.preferredWidth: line.valueWidth
        horizontalAlignment: Text.AlignRight
        color: Theme.text
        text: (offsetSlider.value > 0 ? "+" : "") + Math.round(offsetSlider.value) + " Hz"
    }
}
