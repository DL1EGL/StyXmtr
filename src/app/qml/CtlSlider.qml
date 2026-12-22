// A slider as in LogRunner's "Gerät bedienen" (operate device): label,
// slider, value. The value follows the device as long as nobody is dragging.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property string label
    property real from: 0
    property real to: 100
    property real stepSize: 1
    property real value: 0
    // Unit including a space, if one is wanted ("%" versus " Hz").
    property string unit: ""
    property bool signed: false
    property int decimals: 0
    property bool available: true
    // Widths where space is tight (detail view).
    property int labelWidth: 128
    property int sliderWidth: 112
    property int valueWidth: 64
    // Value right-aligned (sidebar: aligned with RIT and XIT above).
    property int valueAlign: Text.AlignLeft
    // The slider takes the free space and shrinks down to minimumSliderWidth
    // instead of having a fixed width (detail view: everything in one row).
    property bool stretch: false
    property int minimumSliderWidth: 36
    // When space is tight the label is shortened (…), the value never: this way
    // the detail view also fits next to the sidebar of a narrow window
    // (reported at a window width of 1260 px).
    property bool shrinkLabel: false
    signal moved(real value)
    spacing: 6
    // In the operate-device area: all rows the same height (Theme.controlRow).
    property bool uniform: false
    // Custom display of the value (function value -> text), otherwise number and unit.
    property var valueText: null
    Layout.preferredHeight: uniform ? Theme.controlRow : -1
    enabled: available

    Label {
        // Without a label remove it entirely, otherwise the row would have a gap.
        visible: root.label !== ""
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: root.labelWidth
        // In Qt an item without fillWidth always keeps its preferred width; it can
        // only be shortened with fillWidth, so here it is capped at the full width.
        Layout.fillWidth: root.shrinkLabel
        Layout.minimumWidth: root.shrinkLabel ? 0 : -1
        Layout.maximumWidth: root.shrinkLabel ? implicitWidth : -1
        elide: Text.ElideRight
    }
    Slider {
        id: slider
        // A click gives the focus, for the arrow keys: on macOS Qt Quick Controls take
        // it only by Tab otherwise (tst_app on the Mac, 22 Dec 2026).
        focusPolicy: Qt.StrongFocus
        implicitWidth: root.sliderWidth
        Layout.fillWidth: root.stretch
        Layout.minimumWidth: root.stretch ? root.minimumSliderWidth : -1
        Layout.preferredWidth: root.sliderWidth
        from: root.from
        to: root.to
        stepSize: root.stepSize
        snapMode: Slider.SnapAlways
        onMoved: root.moved(value)
        StepWheel {
            onSteps: function (count, modifiers) {
                const steps = (modifiers & Qt.ShiftModifier) ? 10 : 1
                const next = Math.max(root.from, Math.min(root.to,
                                      slider.value + count * steps * root.stepSize))
                slider.value = next
                root.moved(next)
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
                + Theme.num(slider.value, root.decimals) + root.unit
    }
}
