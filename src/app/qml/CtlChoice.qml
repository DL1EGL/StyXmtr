// A choice as in LogRunner's "Gerät bedienen" (operate device). options is a list
// of [value, label]; chosen reports the value, not the label.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    property string label
    // Placed before every value in the list ("AGC Off"), then without a label on the
    // left. Like the values, not translated.
    property string prefix: ""
    property var options: []
    property var value
    property bool available: true
    property int boxWidth: 150
    // Width of the label; -1 means as wide as the text (where space is tight).
    property int labelWidth: 128
    signal chosen(var value)
    spacing: 6
    // In the operate-device area: all rows the same height (Theme.controlRow).
    property bool uniform: false
    Layout.preferredHeight: uniform ? Theme.controlRow : -1
    enabled: available

    function indexOfValue(v) {
        for (let i = 0; i < options.length; ++i) {
            if (String(options[i][0]) === String(v))
                return i
        }
        return -1
    }

    Label {
        visible: root.label !== ""
        text: root.label
        color: Theme.dim
        Layout.preferredWidth: root.labelWidth >= 0 ? root.labelWidth : implicitWidth
        elide: Text.ElideRight
    }
    ComboBox {
        id: box
        objectName: "choiceBox"
        // At least boxWidth, with prefix as wide as the longest value.
        implicitContentWidthPolicy: ComboBox.WidestText
        implicitWidth: Math.max(root.boxWidth, implicitContentWidth + leftPadding + rightPadding)
        model: root.options.map(o => root.prefix + o[1])
        displayText: currentIndex >= 0 ? currentText : root.prefix + (root.value === undefined ? "–" : String(root.value))
        onActivated: function (index) { root.chosen(root.options[index][0]) }
        // A new model sets the first entry. If the value keeps its place in the list,
        // the Binding below does not fire: Modus showed CENT instead of FIX once the
        // zoom steps had arrived from the rig.
        onModelChanged: currentIndex = root.indexOfValue(root.value)
    }
    // When the list closes, the selection gives up the focus: otherwise it kept it
    // after choosing, and the next arrow key switched e.g. ANT RX1 to RX2 instead
    // of tuning. While the list is open, keys keep working in it.
    Connections {
        target: box.popup
        function onClosed() { box.focus = false }
    }
    // The selection always follows the value, even after it was operated by hand
    // (e.g. Roger-Peep switched back on via the button while the Transmit section
    // still showed it as off). A plain binding to currentIndex was broken by the
    // ComboBox on the first selection.
    Binding {
        target: box
        property: "currentIndex"
        value: root.indexOfValue(root.value)
        restoreMode: Binding.RestoreNone
    }
}
