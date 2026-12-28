// The USB relays as a table: one row per relay, those of a module below each other,
// its tick, kind and port in front of the first one. CH340 and TINY45 side by side;
// the table grows with the modules found.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    required property var radio
    // Rows were built anew: the settings window watches their controls (closing prompt).
    signal rowsBuilt()

    readonly property int enabledWidth: 44
    readonly property int kindWidth: 54
    readonly property int portWidth: 110
    readonly property int countWidth: 64
    readonly property int numberWidth: 40
    readonly property int eventWidth: 104
    readonly property int delayWidth: 110
    readonly property int checkWidth: 80
    // The width of the table, for a window too narrow for it.
    readonly property int tableWidth: enabledWidth + kindWidth + portWidth + countWidth + numberWidth + eventWidth
                                      + delayWidth + checkWidth + 7 * spacing
    property string checkedPort: ""
    property string checkResult: ""
    // On the network the list shows the modules at the service's computer; the GPO
    // buttons only switch modules at this PC.
    readonly property bool onService: radio.remoteAddress !== ""

    // The modules by name: only when another set of them is shown are the rows built
    // anew. A change within a row leaves them, and with them the focus.
    property var keys: []
    function updateKeys() {
        const now = radio.pttRelays.map(m => m.key)
        if (now.join(" ") !== keys.join(" "))
            keys = now
    }
    function search() {
        checkedPort = ""
        radio.refreshPttRelays()
    }
    Component.onCompleted: updateKeys()
    Connections {
        target: root.radio
        function onPttRelayChanged() { root.updateKeys() }
    }
    spacing: 8

    component Heading: Label {
        color: Theme.dim
        font.pixelSize: 12
    }

    RowLayout {
        visible: root.keys.length > 0
        spacing: root.spacing
        Heading { Layout.preferredWidth: root.enabledWidth; text: qsTr("Aktiv") }
        Heading { Layout.preferredWidth: root.kindWidth; text: qsTr("Typ") }
        Heading { Layout.preferredWidth: root.portWidth; text: qsTr("Anschluss") }
        Heading { Layout.preferredWidth: root.countWidth; text: qsTr("Anzahl") }
        Heading { Layout.preferredWidth: root.numberWidth; text: qsTr("Relais") }
        Heading { Layout.preferredWidth: root.eventWidth; text: qsTr("Ereignis") }
        Heading { Layout.preferredWidth: root.delayWidth; text: qsTr("Verzögerung (ms)") }
    }
    Repeater {
        model: root.keys
        RowLayout {
            id: moduleRow
            required property int index
            required property string modelData
            readonly property string key: modelData
            readonly property var module: root.radio.pttRelays.find(m => m.key === key)
                                          ?? ({ kind: "", id: "", found: false, enabled: false, fixedCount: true, channels: [] })
            readonly property bool usable: module.id !== ""
            objectName: "relayModule_" + key
            spacing: root.spacing
            CheckBox {
                objectName: "relayEnabled_" + moduleRow.key
                Layout.preferredWidth: root.enabledWidth
                Layout.preferredHeight: countBox.implicitHeight
                Layout.alignment: Qt.AlignTop
                enabled: moduleRow.usable
                Accessible.name: moduleRow.module.kind + " " + moduleRow.module.id
                Binding on checked {
                    value: moduleRow.module.enabled
                    restoreMode: Binding.RestoreNone
                }
                onToggled: root.radio.setPttRelayEnabled(moduleRow.key, checked)
            }
            Label {
                Layout.preferredWidth: root.kindWidth
                Layout.preferredHeight: countBox.implicitHeight
                Layout.alignment: Qt.AlignTop
                verticalAlignment: Text.AlignVCenter
                text: moduleRow.module.kind
                color: Theme.text
            }
            Label {
                id: portLabel
                objectName: "relayPort_" + moduleRow.key
                Layout.preferredWidth: root.portWidth
                Layout.preferredHeight: countBox.implicitHeight
                Layout.alignment: Qt.AlignTop
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideMiddle
                text: !moduleRow.usable ? qsTr("nicht lesbar")
                      : moduleRow.module.found ? moduleRow.module.id : qsTr("%1 fehlt").arg(moduleRow.module.id)
                color: moduleRow.usable && moduleRow.module.found ? Theme.text : Theme.warn
                HoverHandler { id: portHover }
                ToolTip.visible: portHover.hovered && truncated
                ToolTip.text: text
            }
            ComboBox {
                id: countBox
                objectName: "relayCount_" + moduleRow.key
                Layout.preferredWidth: root.countWidth
                Layout.alignment: Qt.AlignTop
                // The board with an ATtiny45 says itself how many relays it has.
                enabled: !moduleRow.module.fixedCount
                readonly property var counts: [1, 2, 4, 8]
                model: counts
                currentIndex: counts.indexOf(moduleRow.module.channels.length)
                onActivated: index => root.radio.setPttRelayCount(moduleRow.key, counts[index])
            }
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                spacing: root.spacing
                Repeater {
                    model: moduleRow.module.channels.length
                    onItemAdded: Qt.callLater(root.rowsBuilt)
                    RowLayout {
                        id: line
                        required property int index
                        readonly property var channel: moduleRow.module.channels[index]
                                                       ?? ({ event: "ptt", delayMs: 30, minMs: 30, maxMs: 2000 })
                        spacing: root.spacing
                        Label { Layout.preferredWidth: root.numberWidth; text: line.index + 1; color: Theme.text }
                        ComboBox {
                            objectName: "relayEvent_" + moduleRow.key + "_" + (line.index + 1)
                            Layout.preferredWidth: root.eventWidth
                            enabled: moduleRow.usable
                            readonly property var events: root.onService ? ["ptt", "connect"]
                                                          : ["ptt", "connect", "gpo1", "gpo2", "gpo3", "gpo4",
                                                             "gpo5", "gpo6", "gpo7", "gpo8"]
                            model: events.map(e => e.startsWith("gpo") ? "GPO " + e.slice(3) : e.toUpperCase())
                            currentIndex: events.indexOf(line.channel.event)
                            onActivated: index => root.radio.setPttRelayEvent(moduleRow.key, line.index, events[index])
                        }
                        SpinBox {
                            objectName: "relayDelay_" + moduleRow.key + "_" + (line.index + 1)
                            Layout.preferredWidth: root.delayWidth
                            enabled: moduleRow.usable
                            editable: true
                            from: line.channel.minMs
                            to: line.channel.maxMs
                            stepSize: 10
                            value: line.channel.delayMs
                            onValueModified: root.radio.setPttRelayDelay(moduleRow.key, line.index, value)
                        }
                    }
                }
            }
            Button {
                objectName: "relayCheck_" + moduleRow.key
                Layout.preferredWidth: root.checkWidth
                Layout.alignment: Qt.AlignTop
                enabled: moduleRow.usable && moduleRow.module.found
                text: qsTr("Prüfen")
                onClicked: {
                    root.checkResult = root.radio.pttRelayCheck(moduleRow.key)
                    root.checkedPort = moduleRow.module.id
                }
            }
        }
    }
    Label {
        objectName: "relayNone"
        visible: root.keys.length === 0
        color: Theme.dim
        text: root.onService ? qsTr("Kein USB-Relais am Rechner des Dienstes gefunden. Erst verbinden, dann suchen.")
                             : qsTr("Kein USB-Relais gefunden. Steckt es?")
    }
    Label {
        objectName: "relayCheckResult"
        Layout.fillWidth: true
        visible: root.checkedPort !== ""
        wrapMode: Text.WordWrap
        color: root.checkResult === "" ? Theme.text : Theme.warn
        text: root.checkedPort + ": " + (root.checkResult === "" ? qsTr("Klick gehört? Dann schaltet das Relais.") : root.checkResult)
    }
    RowLayout {
        spacing: 6
        Button {
            objectName: "relaySearch"
            text: qsTr("Suchen")
            onClicked: root.search()
        }
        TextField {
            id: portField
            objectName: "relayAddPort"
            readonly property bool appliedByButton: true
            Layout.preferredWidth: 200
            Layout.leftMargin: 10
            placeholderText: qsTr("Andere Schnittstelle")
            onAccepted: addButton.clicked()
        }
        Button {
            id: addButton
            objectName: "relayAdd"
            enabled: portField.text.trim() !== ""
            text: qsTr("Hinzufügen")
            onClicked: if (root.radio.addPttRelay(portField.text)) portField.clear()
        }
    }
}
