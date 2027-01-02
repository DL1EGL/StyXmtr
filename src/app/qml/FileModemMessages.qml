// Short messages over a file modem: the list, newest first, and below it the text to
// send; to the right of the picture or below the columns. One click sends one message, and
// so does Enter if the frequency is free. Nothing goes out by itself.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: root.prefix + "Messages"
    required property var modem
    required property string prefix       // of the object names
    required property string sendHint
    required property bool idle           // the station can send now
    property bool receiveOnly: false      // only the list
    required property var clock           // seconds -> "0:22"
    property bool beside: false          // next to the picture, not below the columns
    property real besideTop: 0           // free above the list then, where the columns have buttons
    property real besideHeight: 0        // of the list then
    readonly property bool narrow: beside && width < 420 // text and Send in rows of their own
    readonly property string text: field.text.trim()
    // Depends on the format too, hence the second part.
    readonly property real seconds: text !== "" && modem.txFormat ? modem.messageSeconds(text) : 0
    // Time and callsign of all messages are as wide as the widest, so that the texts stand
    // below each other. At most this much of the list; a longer callsign is cut off.
    readonly property real headMaximum: list.width * 0.6
    readonly property real headWidth: {
        let widest = 0
        for (const message of modem.messages)
            widest = Math.max(widest, line.advanceWidth(head(message)))
        return Math.min(Math.ceil(widest) + 1, headMaximum)
    }
    property bool held: false // Enter did not send, the frequency was not free
    spacing: 6

    // 2026-12-23 14:05 UTC  DL1EGL
    function head(message) {
        return message.utc.toISOString().substring(0, 16).replace("T", " ") + " UTC  " + (message.callsign || "?")
    }

    FontMetrics { id: line; font.family: empty.font.family; font.pixelSize: 12 } // for the height, three lines of the list

    Connections {
        target: root.modem
        // Always to the newest message, also after scrolling by hand.
        function onMessagesChanged() { Qt.callLater(list.positionViewAtBeginning) }
        function onMessageSent() { field.clear() }
    }

    Label { text: qsTr("Nachrichten"); color: Theme.dim; font.pixelSize: 11 }
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: root.beside ? root.besideTop : 0
        implicitHeight: root.beside ? root.besideHeight : 3 * Math.ceil(line.height) + 8
        color: "transparent"
        border.color: Theme.border
        radius: 4
        ListView {
            id: list
            objectName: root.prefix + "MessageList"
            anchors.fill: parent
            anchors.margins: 4
            clip: true
            model: root.modem.messages
            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            }
            delegate: GridLayout {
                id: row
                required property var modelData
                width: list.width - 12
                columns: root.narrow ? 1 : 2
                columnSpacing: 12
                rowSpacing: 0
                Label {
                    objectName: root.prefix + "MessageHead"
                    Layout.leftMargin: 4
                    Layout.fillWidth: root.narrow
                    Layout.preferredWidth: root.narrow ? -1 : root.headWidth
                    Layout.alignment: Qt.AlignTop
                    color: Theme.dim
                    font.pixelSize: 12
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    text: root.head(row.modelData)
                }
                Label {
                    objectName: root.prefix + "MessageBody"
                    Layout.fillWidth: true
                    Layout.leftMargin: root.narrow ? 4 : 0
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText // from the air
                    color: row.modelData.own ? Theme.dim : Theme.text
                    font.pixelSize: 12
                    text: row.modelData.text
                }
            }
        }
        Label {
            id: empty
            anchors.centerIn: parent
            visible: list.count === 0
            color: Theme.dim
            font.pixelSize: 12
            text: qsTr("Noch keine Nachrichten.")
        }
    }
    GridLayout {
        visible: !root.receiveOnly
        columns: root.narrow ? 2 : 3
        columnSpacing: 6
        rowSpacing: 6
        TextField {
            id: field
            objectName: root.prefix + "MessageText"
            Layout.fillWidth: true
            Layout.columnSpan: root.narrow ? 2 : 1
            maximumLength: root.modem.maxMessage
            placeholderText: qsTr("Nachricht, höchstens %1 Zeichen").arg(maximumLength)
            onTextChanged: root.held = false
            onAccepted: if (root.idle && root.text !== "") root.held = !root.modem.sendMessageIfFree(root.text)
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Enter sendet, wenn auf der Frequenz seit 3 s nichts zu hören ist. Send sendet sofort.")
        }
        Label {
            id: duration
            objectName: root.prefix + "MessageLength"
            visible: root.seconds > 0
            color: Theme.dim
            font.pixelSize: 12
            text: qsTr("Sendedauer %1 min").arg(root.clock(root.seconds))
        }
        Button {
            objectName: root.prefix + "MessageSend"
            Layout.columnSpan: root.narrow && !duration.visible ? 2 : 1
            Layout.alignment: Qt.AlignRight
            implicitWidth: 90
            text: "Send"
            enabled: root.idle && root.text !== ""
            onClicked: {
                root.held = false
                root.modem.sendMessage(root.text)
            }
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: root.sendHint
        }
    }
    Label {
        objectName: root.prefix + "MessageHeld"
        Layout.fillWidth: true
        visible: root.held && !root.receiveOnly
        wrapMode: Text.WordWrap
        color: Theme.warn
        font.pixelSize: 12
        text: qsTr("Nicht gesendet, die Frequenz war belegt. Noch einmal Enter drücken, wenn sie frei ist, oder mit Send sofort senden.")
    }
}
