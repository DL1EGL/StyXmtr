// Label (dim, 128) - ComboBox (150). options = [[value, text], ...];
// "chosen" reports the value. Without a match the box shows the value or "–".
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root
    property string label
    property var options: []
    property var value
    property bool available: true
    property int boxWidth: Theme.choiceWidth
    property int labelWidth: Theme.labelWidth
    property bool uniform: false
    signal chosen(var value)
    spacing: 6
    Layout.preferredHeight: uniform ? Theme.controlRow : -1
    enabled: available

    function indexOfValue(v) {
        for (let i = 0; i < options.length; ++i)
            if (String(options[i][0]) === String(v))
                return i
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
        implicitWidth: root.boxWidth
        model: root.options.map(o => o[1])
        displayText: currentIndex >= 0 ? currentText : (root.value === undefined ? "–" : String(root.value))
        onActivated: function (index) { root.chosen(root.options[index][0]) }
    }
    Binding {
        target: box
        property: "currentIndex"
        value: root.indexOfValue(root.value)
        restoreMode: Binding.RestoreNone
    }
}
