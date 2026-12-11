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
    property color barColor: Theme.meter
    // Colour per segment (index 0..segments-1); null = barColor everywhere. For the VU meters.
    property var colorAt: null
    // As in LogRunner's meterScale.js: the S-meter and the VU meters have 15
    // segments, all other instruments twelve of equal size.
    property int segments: 12
    // How many segments are lit: the n-th one as soon as the deflection reaches
    // its share (as in LogRunner, not rounded).
    readonly property int litCount: fraction >= 0 ? Math.min(segments, Math.floor(fraction * segments + 1e-9)) : 0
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

    PeakHold { id: peak; objectName: "peakHold"; count: root.litCount }

    Label {
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: 44
    }
    // As in OBS (LogRunner): the whole scale is always shown in its colours,
    // dimmed; the deflection runs bright over it, and the highest recently
    // lit segment stays bright for 20 s (PeakHold).
    Item {
        id: bar
        objectName: "meterBar"
        Layout.fillWidth: true
        Layout.preferredWidth: 80
        Layout.preferredHeight: 10
        Repeater {
            model: root.segments
            delegate: Rectangle {
                required property int index
                readonly property bool lit: index < root.litCount || (root.peakHold && index === peak.held - 1)
                // On whole pixels, so that every 1 px gap stays visible (fractional
                // widths would otherwise make segments run into each other).
                x: Math.round(index * (bar.width + 1) / root.segments)
                width: Math.round((index + 1) * (bar.width + 1) / root.segments) - x - 1
                height: bar.height
                radius: 1
                color: root.colorAt ? root.colorAt(index) : root.barColor
                opacity: lit ? 1 : 0.25
            }
        }
    }
    HoverHandler { id: meterHover }
    ToolTip.visible: root.tip !== "" && meterHover.hovered
    ToolTip.delay: 600
    ToolTip.text: root.tip
    // The widest contents determine the columns, not fixed pixels (Mac font).
    TextMetrics { id: numberMetrics; font: numberLabel.font; text: "−120.0" }
    TextMetrics { id: unitMetrics; font: unitLabel.font; text: "dBFS" }
    Label {
        id: numberLabel
        text: root.valueText
        color: Theme.text
        Layout.preferredWidth: Math.ceil(numberMetrics.advanceWidth)
        horizontalAlignment: Text.AlignRight
    }
    Label {
        id: unitLabel
        text: root.unit
        color: Theme.text
        Layout.leftMargin: -2
        Layout.preferredWidth: Math.ceil(unitMetrics.advanceWidth)
    }
}
