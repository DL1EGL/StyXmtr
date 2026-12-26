// What each relay of a USB relay module does: one row per relay with the event it
// follows (PTT or CONNECT) and its delay. For both kinds of module; the values are
// the same, only one module applies at a time.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    required property var radio
    // In front of the object names, so that both sections can be told apart.
    property string namePrefix: "pttRelay"
    readonly property int numberWidth: 90
    readonly property int eventWidth: 120
    spacing: 6

    RowLayout {
        spacing: 10
        Label { Layout.preferredWidth: root.numberWidth; text: qsTr("Relais"); color: Theme.dim }
        Label { Layout.preferredWidth: root.eventWidth; text: qsTr("Ereignis"); color: Theme.dim }
        Label { text: qsTr("Verzögerung"); color: Theme.dim }
    }
    Repeater {
        // Only the number: with the list itself every change would build the rows anew
        // and take the focus from the field being edited.
        model: root.radio.pttRelayChannels.length
        RowLayout {
            id: line
            required property int index
            readonly property var channel: root.radio.pttRelayChannels[index]
                                           ?? ({ event: "ptt", delayMs: 30, minMs: 30, maxMs: 2000 })
            spacing: 10
            Label { Layout.preferredWidth: root.numberWidth; text: line.index + 1; color: Theme.text }
            ComboBox {
                objectName: root.namePrefix + "Event" + (line.index + 1)
                Layout.preferredWidth: root.eventWidth
                readonly property var events: ["ptt", "connect"]
                model: ["PTT", "CONNECT"]
                currentIndex: events.indexOf(line.channel.event)
                onActivated: index => root.radio.setPttRelayEvent(line.index, events[index])
            }
            SpinBox {
                objectName: root.namePrefix + "Delay" + (line.index + 1)
                editable: true
                from: line.channel.minMs
                to: line.channel.maxMs
                stepSize: 10
                value: line.channel.delayMs
                onValueModified: root.radio.setPttRelayDelay(line.index, value)
            }
            Label { text: "ms"; color: Theme.dim }
        }
    }
}
