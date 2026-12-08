// Instrument row: name (dim, 44) - segment bar (height 10) - number
// (right-aligned, width of "−120.0") - unit (width of "dBFS", -2 on the left).
// Segments on whole pixels with a 1 px gap, radius 1; off = 25 % opacity.
// Without a value (fraction < 0) the whole row at 50 %.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root
    property string label
    property real fraction: -1
    property string valueText: "–"
    property color barColor: Theme.meter
    property var colorAt: null
    property int segments: 12
    readonly property int litCount: fraction >= 0 ? Math.min(segments, Math.floor(fraction * segments + 1e-9)) : 0
    // Peak hold: the highest recently lit segment stays bright for holdMs.
    property int holdMs: 20000
    property int held: 0
    property string unit: ""
    property string tip: ""
    Layout.fillWidth: true
    spacing: 6
    opacity: fraction >= 0 ? 1 : 0.5

    onLitCountChanged: {
        if (litCount >= held) {
            held = litCount
            expiry.restart()
        }
    }
    Timer {
        id: expiry
        interval: root.holdMs
        onTriggered: {
            root.held = root.litCount
            if (root.litCount > 0)
                restart()
        }
    }

    Label {
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: Theme.meterNameWidth
    }
    Item {
        id: bar
        Layout.fillWidth: true
        Layout.preferredWidth: 80
        Layout.preferredHeight: Theme.meterHeight
        Repeater {
            model: root.segments
            delegate: Rectangle {
                required property int index
                readonly property bool lit: index < root.litCount || index === root.held - 1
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
