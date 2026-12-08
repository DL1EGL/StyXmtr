// Band plan strip at the bottom edge of the waterfall: 14 high, one rectangle
// per segment in the colour of its kind, border 0.5 px Theme.border, text 9 px
// Theme.textSoft (only if width > text width + 4). Single marks: 1 px line
// Theme.text with a 7 px hit area.
// plan = [[fromHz, toHz, kind, text], ...], kind: cw|digital|phone|beacon|fm|sat|other
// marks = [[hz, tooltip], ...]
import QtQuick
import QtQuick.Controls

Item {
    id: root
    property var plan: []
    property var marks: []
    property real lowHz: 0
    property real highHz: 0
    height: Theme.bandplanHeight
    visible: plan.length > 0 && highHz > lowHz

    function colorOf(kind) {
        return ({ cw: Theme.bandplan_cw, digital: Theme.bandplan_digital, phone: Theme.bandplan_phone,
                  beacon: Theme.bandplan_beacon, fm: Theme.bandplan_fm, sat: Theme.bandplan_sat,
                  other: Theme.bandplan_other })[kind]
    }

    Repeater {
        model: root.plan
        delegate: Rectangle {
            required property var modelData
            readonly property real span: root.highHz - root.lowHz
            readonly property real x0: Math.max(0, (modelData[0] - root.lowHz) / span * root.width)
            readonly property real x1: Math.min(root.width, (modelData[1] - root.lowHz) / span * root.width)
            visible: x1 > x0
            x: x0
            width: x1 - x0
            height: root.height
            border.color: Theme.border
            border.width: 0.5
            color: root.colorOf(modelData[2])
            Text {
                anchors.centerIn: parent
                visible: parent.width > implicitWidth + 4
                text: parent.modelData[3]
                color: Theme.textSoft
                font.pixelSize: 9
            }
        }
    }
    Repeater {
        model: root.marks
        delegate: Item {
            required property var modelData
            readonly property real at: (modelData[0] - root.lowHz) / (root.highHz - root.lowHz) * root.width
            visible: at >= 0 && at < root.width
            x: Math.round(at) - 3
            width: 7
            height: root.height
            Rectangle {
                x: 3
                width: 1
                height: parent.height
                color: Theme.text
            }
            HoverHandler { id: markHover }
            ToolTip.visible: markHover.hovered
            ToolTip.text: modelData[1]
        }
    }
}
