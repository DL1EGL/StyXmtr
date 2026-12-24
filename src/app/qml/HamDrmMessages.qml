// Short messages over HamDRM (KONZEPT_StyXmtr_HAMDRM.md, H8): the list, newest first,
// and below it the text to send; to the right of the picture or below the columns. One click sends one message, nothing goes out by
// itself, and Enter does not send either.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: "hamdrmMessages"
    required property var hamdrm
    required property bool idle           // the station can send now
    required property var clock           // seconds -> "0:22"
    property bool beside: false          // next to the picture, not below the columns
    property real besideTop: 0           // free above the list then, where the columns have buttons
    property real besideHeight: 0        // of the list then
    readonly property bool narrow: beside && width < 420 // text and Send in rows of their own
    readonly property string text: field.text.trim()
    // Depends on the format too, hence the second part.
    readonly property real seconds: text !== "" && hamdrm.txFormat ? hamdrm.messageSeconds(text) : 0
    spacing: 6

    FontMetrics { id: line; font.family: empty.font.family; font.pixelSize: 12 } // for the height, three lines of the list

    Connections {
        target: root.hamdrm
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
            objectName: "hamdrmMessageList"
            anchors.fill: parent
            anchors.margins: 4
            clip: true
            model: root.hamdrm.messages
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
                // 2026-12-23 14:05 UTC  DL1EGL
                Label {
                    Layout.leftMargin: 4
                    Layout.alignment: Qt.AlignTop
                    color: Theme.dim
                    font.pixelSize: 12
                    textFormat: Text.PlainText
                    text: row.modelData.utc.toISOString().substring(0, 16).replace("T", " ") + " UTC  "
                          + (row.modelData.own ? "TX" : row.modelData.callsign || "?")
                }
                Label {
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
        columns: root.narrow ? 2 : 3
        columnSpacing: 6
        rowSpacing: 6
        TextField {
            id: field
            objectName: "hamdrmMessageText"
            Layout.fillWidth: true
            Layout.columnSpan: root.narrow ? 2 : 1
            maximumLength: root.hamdrm.maxMessage
            placeholderText: qsTr("Nachricht, höchstens %1 Zeichen").arg(maximumLength)
        }
        Label {
            id: duration
            objectName: "hamdrmMessageLength"
            visible: root.seconds > 0
            color: Theme.dim
            font.pixelSize: 12
            text: qsTr("Sendedauer %1 min").arg(root.clock(root.seconds))
        }
        Button {
            objectName: "hamdrmMessageSend"
            Layout.columnSpan: root.narrow && !duration.visible ? 2 : 1
            Layout.alignment: Qt.AlignRight
            implicitWidth: 90
            text: "Send"
            enabled: root.idle && root.text !== ""
            onClicked: root.hamdrm.sendMessage(root.text)
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Sendet den Text als kleine Textdatei, mit Mode, QAM und Width aus „Senden mit“. EasyPal zeigt ihn auch an. Stop unter „Zum Senden“ bricht ab.")
        }
    }
}
