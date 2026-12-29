// Where the processing happens: at the simulated transponder, at the Pluto directly
// or through a StyXmtr-Bridge on the network, e.g. on the Pi. Lives in Settings >
// TRX control. StyXmtr remembers the choice for the next start.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: panel
    objectName: "connectionPanel"
    required property var radio
    spacing: 6
    // The fields end where the left column of every HintRow ends (leftWidth):
    // indent 28, label 80, gap 5 of the row or grid before them.
    property real columnWidth: 380
    readonly property real fieldWidth: columnWidth - 28 - 80 - 5

    // The fields as they currently are - when the page is shown.
    function load() {
        remoteChoice.checked = radio.remoteAddress !== ""
        deviceChoice.checked = radio.remoteAddress === "" && radio.localDevice
        localChoice.checked = radio.remoteAddress === "" && !radio.localDevice
        address.text = radio.remoteAddress !== "" ? radio.remoteAddress : radio.savedAddress
        token.text = radio.savedToken
        deviceUri.text = radio.localDevice ? radio.uri : radio.savedLocalUri
    }
    Component.onCompleted: load()

    Label { text: qsTr("Verbindung"); color: Theme.text; font.bold: true }
    ButtonGroup { id: choice }
    RadioButton {
        id: localChoice
        objectName: "localChoice"
        ButtonGroup.group: choice
        text: qsTr("Nachgebauter Transponder")
    }
    Label {
        Layout.leftMargin: 28
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        font.pixelSize: 12
        text: qsTr("Ohne Gerät: Baken und Ton zum Testen.")
    }
    RadioButton {
        id: deviceChoice
        objectName: "deviceChoice"
        ButtonGroup.group: choice
        text: qsTr("Pluto direkt (USB oder Netzwerk)")
    }
    RowLayout {
        Layout.leftMargin: 28
        Layout.fillWidth: true
        enabled: deviceChoice.checked
        Label { text: qsTr("Adresse"); color: Theme.dim; Layout.preferredWidth: 80 }
        TextField {
            id: deviceUri
            objectName: "deviceUri"
            readonly property bool appliedByButton: true // applied by the button next to it, no confirmation prompt on close
            Layout.preferredWidth: panel.fieldWidth
            placeholderText: "ip:192.168.2.1"
        }
    }
    RadioButton {
        id: remoteChoice
        objectName: "remoteChoice"
        ButtonGroup.group: choice
        text: qsTr("Pluto über StyXmtr-Bridge")
    }
    GridLayout {
        Layout.leftMargin: 28
        Layout.fillWidth: true
        columns: 2
        enabled: remoteChoice.checked
        Label { text: qsTr("Adresse"); color: Theme.dim; Layout.preferredWidth: 80 }
        TextField {
            id: address
            objectName: "address"
            readonly property bool appliedByButton: true // applied by the button next to it, no confirmation prompt on close
            Layout.preferredWidth: panel.fieldWidth
            placeholderText: qsTr("plutopi.local oder 192.168.1.50:52100")
        }
        Label { text: qsTr("Schlüssel"); color: Theme.dim }
        TextField {
            id: token
            objectName: "token"
            readonly property bool appliedByButton: true // applied by the button next to it, no confirmation prompt on close
            Layout.preferredWidth: panel.fieldWidth
            echoMode: TextInput.Password
            placeholderText: qsTr("aus PlutoService/schluessel.txt auf dem Pi")
        }
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.accent
        font.pixelSize: 12
        visible: remoteChoice.checked
        text: qsTr("Der Dienst öffnet dabei den Pluto, an dem er hängt.")
    }
    // Connect on the left, address and state to its right. Like Connect/Disconnect
    // in the status bar: while connected the button reads "Trennen" and closes the
    // connection, otherwise it connects with the choice above. As wide as the wider
    // of the two words, so the state next to it does not move. 12 px above it
    // instead of the column's 6: the action stands apart from the fields (17 Dec 2026).
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 12
        Button {
            id: connectButton
            objectName: "connectButton"
            text: panel.radio.connected ? qsTr("Trennen") : qsTr("Verbinden")
            highlighted: true
            implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                                    Math.ceil(Math.max(connectMetrics.advanceWidth, disconnectMetrics.advanceWidth)) + leftPadding + rightPadding)
            enabled: !panel.radio.busy && (panel.radio.connected || localChoice.checked
                                           || (deviceChoice.checked && deviceUri.text.trim() !== "")
                                           || (remoteChoice.checked && address.text.trim() !== ""))
            TextMetrics { id: connectMetrics; font: connectButton.font; text: qsTr("Verbinden") }
            TextMetrics { id: disconnectMetrics; font: connectButton.font; text: qsTr("Trennen") }
            onClicked: {
                if (panel.radio.connected) {
                    panel.radio.close()
                } else if (remoteChoice.checked) {
                    panel.radio.connectTo(address.text, token.text)
                } else {
                    panel.radio.connectLocal(deviceChoice.checked ? deviceUri.text : "")
                }
            }
        }
        Label {
            objectName: "connectionState"
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: panel.radio.connected ? Theme.good : Theme.dim
            font.pixelSize: 12
            text: panel.radio.uri + "  ·  " + (panel.radio.connected ? qsTr("offen") : panel.radio.busy ? qsTr("öffnet") : qsTr("zu"))
        }
    }
}
