// Label (dim) - slider - value (text). Widths 128 / 112 / 64,
// spacing 6. stretch: the slider takes the free space (at least 36).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root
    property string label
    property real from: 0
    property real to: 100
    property real stepSize: 1
    property real value: 0
    property string unit: ""
    property bool signed: false
    property int decimals: 0
    property bool available: true
    property int labelWidth: Theme.labelWidth
    property int sliderWidth: Theme.sliderWidth
    property int valueWidth: Theme.valueWidth
    property int valueAlign: Text.AlignLeft
    property bool stretch: false
    property int minimumSliderWidth: 36
    property bool uniform: false
    property var valueText: null
    readonly property alias slider: slider
    signal moved(real value)
    spacing: 6
    Layout.preferredHeight: uniform ? Theme.controlRow : -1
    enabled: available

    Label {
        visible: root.label !== ""
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: root.labelWidth
        elide: Text.ElideRight
    }
    Slider {
        id: slider
        implicitWidth: root.sliderWidth
        Layout.fillWidth: root.stretch
        Layout.minimumWidth: root.stretch ? root.minimumSliderWidth : -1
        Layout.preferredWidth: root.sliderWidth
        from: root.from
        to: root.to
        stepSize: root.stepSize
        snapMode: Slider.SnapAlways
        onMoved: root.moved(value)
        SgWheel {
            onSteps: function (count, modifiers) {
                const n = (modifiers & Qt.ShiftModifier) ? 10 : 1
                slider.value = Math.max(root.from, Math.min(root.to, slider.value + count * n * root.stepSize))
                root.moved(slider.value)
            }
        }
    }
    Binding {
        target: slider
        property: "value"
        value: root.value
        when: !slider.pressed
        restoreMode: Binding.RestoreNone
    }
    Label {
        Layout.preferredWidth: root.valueWidth
        horizontalAlignment: root.valueAlign
        color: Theme.text
        text: root.valueText ? root.valueText(slider.value)
              : (root.signed && slider.value > 0 ? "+" : "")
                + slider.value.toLocaleString(Qt.locale(), "f", root.decimals) + root.unit
    }
}
