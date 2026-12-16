// One row of the "Instruments" column: name, bar, value.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property string label
    // Fraction 0..1; below 0 means: no value.
    property real fraction: -1
    property string valueText: "–"
    // Colour roles: Theme, or Theme.onScope on the band scope.
    property var roles: Theme
    property color barColor: roles.meter
    // Colour per segment (index 0..segments-1); null = barColor everywhere. For the VU meters.
    property var colorAt: null
    // Scale steps as in LogRunner's meterScale.js: the S-meter and the VU meters
    // have 15, all other instruments twelve of equal size. MeterBar draws twice
    // as many boxes, or the steps as continuous zones (Settings > Darstellung).
    property int segments: 12
    // Lit boxes (or pixels when continuous) and how many there are.
    readonly property int litCount: bar.litCount
    readonly property int boxes: bar.boxes
    // Inertia from the settings; off for values that do not swing (PTT, temperatures).
    property bool inertia: true
    property string tip: ""
    // The bright segment of the highest recent deflection (off for the PTT timer).
    property bool peakHold: true
    // Number and unit in two columns: the number right-aligned, the unit
    // left-aligned next to it. Both widths are the same in all rows, so all
    // bars have the same length too.
    property string unit: ""
    // The bar takes the width the value on the right does not need.
    Layout.fillWidth: true
    spacing: 6
    // Without a value semi-transparent, as in LogRunner.
    opacity: fraction >= 0 ? 1 : 0.5

    Label {
        text: root.label
        color: root.roles.dim
        Layout.preferredWidth: 44
    }
    MeterBar {
        id: bar
        objectName: "meterBar"
        Layout.fillWidth: true
        Layout.preferredWidth: 80
        Layout.preferredHeight: 10
        fraction: root.fraction
        segments: root.segments
        colorAt: root.colorAt
        barColor: root.barColor
        peakHold: root.peakHold
        inertia: root.inertia
    }
    // A HoverHandler reports hover even on a disabled item. The hidden RX or TX group
    // (Instruments.qml, switching) lies over the shown one with enabled false: without
    // this, its tips would appear over the meters that are shown.
    HoverHandler { id: meterHover; enabled: root.enabled }
    ToolTip.visible: root.tip !== "" && root.enabled && meterHover.hovered
    ToolTip.delay: 600
    ToolTip.text: root.tip
    // The widest contents determine the columns, not fixed pixels (Mac font).
    TextMetrics { id: numberMetrics; font: numberLabel.font; text: "−120.0" }
    TextMetrics { id: unitMetrics; font: unitLabel.font; text: "dBFS" }
    Label {
        id: numberLabel
        text: root.valueText
        color: root.roles.text
        Layout.preferredWidth: Math.ceil(numberMetrics.advanceWidth)
        horizontalAlignment: Text.AlignRight
    }
    Label {
        id: unitLabel
        text: root.unit
        color: root.roles.text
        Layout.leftMargin: -2
        Layout.preferredWidth: Math.ceil(unitMetrics.advanceWidth)
    }
}
