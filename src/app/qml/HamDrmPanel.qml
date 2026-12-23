// Digital SSTV (HAMDRM), four columns as laid out by the author (23 Dec 2026):
// mode and reception, the pictures to send with Repeat, the received pictures, and
// the picture arriving right now with its segments. The mode counts for sending
// only, the receiver recognises it by itself.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import StyxMTR

RowLayout {
    id: root
    objectName: "hamdrmPanel"
    required property var hamdrm
    // The large picture (HamDrmWindow in Main.qml), one per program.
    property var pictureWindow
    readonly property var st: hamdrm ? hamdrm.state : ({})
    readonly property int listHeight: 152
    readonly property int offsetHz: Math.round(st.offsetHz || 0) // whole Hz, no "-0"
    // The marked picture among those to send; by path, as the list is rebuilt on every change.
    property string markedPath: ""
    readonly property int markedIndex: hamdrm.sendFiles.findIndex(file => file.path === markedPath)
    spacing: 12

    // The three wide columns share the room evenly.
    component Column: ColumnLayout {
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: 6
    }
    component ListFrame: Rectangle {
        Layout.fillWidth: true
        implicitHeight: root.listHeight
        color: "transparent"
        border.color: Theme.border
        radius: 4
    }

    // -- Mode and reception --------------------------------------------------
    ColumnLayout {
        Layout.fillWidth: false
        Layout.preferredWidth: 150
        Layout.alignment: Qt.AlignTop
        spacing: 6
        CtlChoice {
            objectName: "hamdrmMode"
            label: "Mode"
            labelWidth: -1
            boxWidth: 60
            options: [["A", "A"], ["B", "B"], ["E", "E"]]
            value: root.hamdrm.txMode
            onChosen: v => root.hamdrm.txMode = v
            HoverHandler { id: modeHover }
            ToolTip.visible: modeHover.hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Mode zum Senden: A ist am schnellsten, B hält Mehrwege besser aus, E am besten. Beim Empfang erkennt StyXmtr ihn selbst.")
        }
        Button {
            objectName: "hamdrmReceive"
            implicitWidth: 120
            checkable: true
            checked: !!root.st.running
            highlighted: checked
            text: "Receive"
            onClicked: root.st.running ? root.hamdrm.stop() : root.hamdrm.start()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Sucht im Empfangston nach digitalen SSTV-Bildern. USB einstellen, NR und Auto-Notch ausschalten. Während der eigenen Sendung pausiert der Empfang.")
        }
        Label {
            objectName: "hamdrmSignal"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: root.st.running && root.st.signal === "receiving" ? Theme.good : Theme.dim
            font.pixelSize: 12
            text: !root.st.running ? qsTr("Empfang aus")
                : root.st.signal === "receiving" ? qsTr("empfängt") : qsTr("sucht")
        }
        Label {
            objectName: "hamdrmDetails"
            Layout.fillWidth: true
            visible: text !== ""
            wrapMode: Text.WordWrap
            color: Theme.dim
            font.pixelSize: 12
            text: !root.st.running || !root.st.mode ? ""
                : [root.st.mode + (root.st.qam > 0 ? ", " + root.st.qam + "-QAM" : ""),
                   Theme.num(root.st.bandwidthKhz, 1) + " kHz",
                   "S/N " + Theme.num(root.st.snrDb, 1) + " dB",
                   (root.offsetHz >= 0 ? "+" : "") + root.offsetHz + " Hz"].join("\n")
        }
    }

    // -- Pictures to send ----------------------------------------------------
    Column {
        Label { text: qsTr("Bilder zum Senden"); color: Theme.dim; font.pixelSize: 11 }
        ListFrame {
            ListView {
                id: sendList
                objectName: "hamdrmSendList"
                anchors.fill: parent
                anchors.margins: 4
                clip: true
                model: root.hamdrm.sendFiles
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: sendRow
                    required property var modelData
                    required property int index
                    readonly property bool chosen: index === root.markedIndex
                    width: sendList.width - 12
                    height: Theme.controlRow
                    radius: 2
                    color: chosen ? Theme.highlight : "transparent"
                    CtlCheck {
                        objectName: "hamdrmSendCheck"
                        anchors.left: parent.left
                        anchors.leftMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        labelWidth: 0
                        spacing: 0
                        value: !!sendRow.modelData.checked
                        onToggled: on => root.hamdrm.setSendChecked(sendRow.index, on)
                    }
                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: 28 // 4, the box of 18 and 6
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        elide: Text.ElideMiddle
                        textFormat: Text.PlainText
                        color: sendRow.chosen ? Theme.highlightText : Theme.text
                        font.pixelSize: 12
                        text: sendRow.modelData.name
                        TapHandler { onTapped: root.markedPath = sendRow.chosen ? "" : sendRow.modelData.path }
                    }
                }
                Label {
                    anchors.centerIn: parent
                    width: parent.width - 16
                    visible: sendList.count === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    color: Theme.dim
                    font.pixelSize: 12
                    text: qsTr("Noch keine Bilder. Add nimmt welche auf.")
                }
            }
        }
        RowLayout {
            spacing: 6
            CtlCheck {
                objectName: "hamdrmRepeat"
                label: qsTr("Wiederholen")
                labelWidth: labelImplicitWidth
                value: root.hamdrm.repeat
                onToggled: on => root.hamdrm.repeat = on
            }
            CtlChoice {
                objectName: "hamdrmRepeatMinutes"
                labelWidth: -1
                boxWidth: 90
                available: root.hamdrm.repeat
                options: [1, 2, 3, 5, 10, 15, 20, 30, 60].map(m => [m, m + " min"])
                value: root.hamdrm.repeatMinutes
                onChosen: v => root.hamdrm.repeatMinutes = v
                HoverHandler { id: minutesHover }
                ToolTip.visible: minutesHover.hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Abstand zwischen zwei Sendungen")
            }
        }
        RowLayout {
            spacing: 6
            Button {
                objectName: "hamdrmAdd"
                implicitWidth: 90
                text: "Add …"
                onClicked: addDialog.open()
            }
            Button {
                objectName: "hamdrmRemove"
                implicitWidth: 90
                text: "Remove"
                enabled: root.markedIndex >= 0
                onClicked: root.hamdrm.removeSendFile(root.markedIndex)
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Nimmt das markierte Bild aus der Liste. Die Datei bleibt.")
            }
        }
    }

    // -- Received pictures ---------------------------------------------------
    Column {
        Label { text: qsTr("Empfangene Bilder"); color: Theme.dim; font.pixelSize: 11 }
        ListFrame {
            ListView {
                id: receivedList
                objectName: "hamdrmReceivedList"
                anchors.fill: parent
                anchors.margins: 4
                clip: true
                model: root.hamdrm.received
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: receivedRow
                    required property var modelData
                    readonly property bool chosen: modelData.path === root.hamdrm.pictureInfo.path
                    width: receivedList.width - 12
                    height: Theme.controlRow
                    radius: 2
                    color: chosen ? Theme.highlight : "transparent"
                    Label {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        color: receivedRow.chosen ? Theme.highlightText : Theme.text
                        font.pixelSize: 12
                        // 2026-12-23 14:05 UTC  DL1EGL
                        text: receivedRow.modelData.utc.toISOString().substring(0, 16).replace("T", " ") + " UTC  "
                              + receivedRow.modelData.callsign
                    }
                    TapHandler { onTapped: root.hamdrm.show(receivedRow.modelData.path) }
                }
                Label {
                    anchors.centerIn: parent
                    visible: receivedList.count === 0
                    color: Theme.dim
                    font.pixelSize: 12
                    text: qsTr("Noch nichts empfangen.")
                }
            }
        }
        Button {
            objectName: "hamdrmFolder"
            implicitWidth: 90
            text: "Folder"
            onClicked: root.hamdrm.openFolder()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Öffnet den Ordner mit den empfangenen Bildern.")
        }
        Label {
            objectName: "hamdrmNote"
            Layout.fillWidth: true
            visible: text !== ""
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            color: Theme.warn
            font.pixelSize: 12
            text: root.st.error ? qsTr("Bild nicht gespeichert: %1").arg(root.st.error)
                : root.st.rejected ? qsTr("„%1“ ist kein Bild und wurde verworfen.").arg(root.st.rejected)
                : root.st.droppedS >= 1 ? qsTr("Der Rechner kommt nicht mit: %1 s Ton verloren.").arg(Theme.num(root.st.droppedS, 0))
                : ""
        }
    }

    // -- The picture arriving ------------------------------------------------
    Column {
        Label { text: qsTr("Aktuelles Bild"); color: Theme.dim; font.pixelSize: 11 }
        HamDrmPicture {
            Layout.fillWidth: true
            hamdrm: root.hamdrm
            pictureHeight: root.listHeight - 34 // strip and line below it, so the rows end level
        }
        Button {
            objectName: "hamdrmLarge"
            implicitWidth: 90
            text: "Large"
            onClicked: root.pictureWindow.open()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Zeigt das Bild groß in einem eigenen Fenster.")
        }
    }

    FileDialog {
        id: addDialog
        title: qsTr("Bilder zum Senden wählen")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Bilder (*.jpg *.jpeg *.png *.gif *.bmp *.jp2)")]
        onAccepted: root.hamdrm.addSendFiles(selectedFiles)
    }
}
