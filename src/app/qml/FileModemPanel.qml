// The panel of a file modem (app/file_modem.h), shared by HamDRM and the ALT-Modem
// (HamDrmPanel.qml, AltModemPanel.qml), three columns as laid out by the author:
// how to send, the pictures to send with Send, and the picture arriving right now
// with its segments and Receive, whose place the received pictures take with Folder. The
// first column counts for sending only, the receiver recognises all of it by itself. To
// the right of the picture the short messages, in a narrow window below.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: root.prefix + "Panel"
    required property var modem
    // On a receiver only what arrives: the picture and the messages.
    property bool receiveOnly: false
    property bool simplex: false // the own transmission is not received
    // -- What the two do differently ---------------------------------------------
    required property string prefix    // of the object names
    required property Component choices // column 1: how to send
    required property string hint      // at the very bottom
    required property string switchHint
    required property string receiveHint
    required property string messageHint
    required property string applyHint
    // The recommendation in words; empty as long as there is none, or nothing faster.
    property string recommended
    property string missing
    // What is known of the signal, besides S/N and frequency.
    property string signalMode
    property string signalWidth
    // The large picture (FileModemWindow in Main.qml), one per modem.
    property var pictureWindow
    readonly property var st: modem ? modem.state : ({})
    property bool listing: false // column 3 shows the received pictures instead of the picture
    readonly property int frameHeight: 148 // the list and the picture
    readonly property int settingsWidth: 150
    readonly property int columnWidth: 327 // fits the narrowest window
    // The information about the signal stands in the frame, to the right of the picture;
    // on a screen too small for the columns it goes below.
    readonly property int infoWidth: 120
    readonly property bool infoInside: picture.width >= 300
    // The messages stand to the right of the picture. From fixed sizes only, as the
    // layout itself depends on it.
    readonly property real columnsWidth: receiveOnly ? columnWidth : settingsWidth + 2 * (columnWidth + 12)
    readonly property int messagesMinimum: 270
    readonly property int messagesMaximum: 2 * columnWidth + 12
    readonly property bool messagesBeside: width - columnsWidth >= 12 + messagesMinimum
    readonly property var format: modem.txFormat
    readonly property var info: modem.sendInfo
    readonly property var tx: modem.sending
    readonly property bool sending: tx.phase !== ""
    // While sending, a bar that runs empty and the amounts in the frame of the list.
    readonly property bool progressing: tx.phase === "sending" && tx.lengthS > 0
    readonly property real sentShare: progressing ? Math.min(1, Math.max(0, tx.positionS / tx.lengthS)) : 0
    // To a request or to sending segments again, both without a click.
    readonly property bool counting: (st.autoS || 0) > 0 || (st.autoResendS || 0) > 0
    // Segments go out again without a click only while the panel with its Stop is in sight.
    onVisibleChanged: if (!visible) leave()
    Component.onDestruction: if (modem) leave()
    function leave() {
        modem.autoResend = false
        modem.selfTest = false
        if (!modem.autoRequest)
            modem.cancelAutoRequest() // what a click on REQ Missing left for later
    }
    function cancelCountdown() {
        if ((st.autoResendS || 0) > 0)
            modem.cancelAutoResend()
        if ((st.autoS || 0) > 0)
            modem.cancelAutoRequest()
    }
    // Room for a request or for sending segments again: idle or between two rounds.
    readonly property bool idle: (tx.phase === "" || tx.phase === "waiting") && !info.station
    readonly property var asked: modem.requests.length > 0 ? modem.requests[0] : null
    // 94 -> "1:34"
    function clock(seconds) {
        const s = Math.max(0, Math.round(seconds))
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }
    // Segments are counted, bytes shown in kB.
    function amount(units) { return modem.inBytes ? Theme.num(units / 1000, 1) : units }
    // A part of what goes out; a message has only a few bytes.
    function txAmount(share) {
        const bytes = tx.bytes * share
        return tx.bytes < 1000 ? qsTr("%1 Byte").arg(Math.round(bytes)) : qsTr("%1 kB").arg(Theme.num(bytes / 1000, 1))
    }
    // Why nothing can be sent, in words.
    function reason(problem) {
        switch (problem) {
        case "disconnected": return qsTr("Ohne Rig kein Senden.")
        case "locked": return qsTr("Senden ist gesperrt.")
        case "callsign": return qsTr("Das eigene Rufzeichen fehlt in den Einstellungen.")
        case "mode": return qsTr("Senden geht in USB-D und LSB-D.")
        case "busy": return qsTr("Es wird schon gesendet.")
        case "tooLong": return qsTr("Länger als der PTT-Timer erlaubt: %1 min.").arg(clock(info.longestS))
        case "none": return info.preparing ? "" : qsTr("Nichts angehakt.")
        case "aborted": return qsTr("Sendung abgebrochen.")
        case "refused": return qsTr("Das Rig hat nicht auf Sendung geschaltet.")
        }
        return problem
    }
    readonly property int offsetHz: Math.round(st.offsetHz || 0) // whole Hz, no "-0"
    // The marked picture among those to send; by path, as the list is rebuilt on every change.
    property string markedPath: ""
    readonly property int markedIndex: modem.sendFiles.findIndex(file => file.path === markedPath)
    spacing: 12

    // The two wide columns do not grow with the window. They only give way on a screen
    // too small for the page next to the memory column.
    component Column: ColumnLayout {
        Layout.fillWidth: true
        Layout.preferredWidth: root.columnWidth
        Layout.maximumWidth: root.columnWidth
        Layout.alignment: Qt.AlignTop
        spacing: 6
    }
    component InfoLine: Label {
        Layout.fillWidth: true
        visible: text !== ""
        color: Theme.dim
        font.pixelSize: 12
        textFormat: Text.PlainText // name and callsign come from the air
    }
    Component {
        id: signalInfo
        ColumnLayout {
            spacing: 0
            InfoLine {
                objectName: root.prefix + "Signal"
                wrapMode: Text.WordWrap
                color: root.st.running && root.st.signal === "receiving" ? Theme.good : Theme.dim
                text: !root.st.running ? qsTr("Empfang aus")
                    : root.st.own ? (root.st.signal === "receiving" ? qsTr("liest die eigene Sendung mit")
                                                                    : qsTr("wartet auf die eigene Sendung"))
                    : root.st.test && root.st.signal === "receiving" ? qsTr("liest die eigene Sendung mit")
                    : root.st.signal === "receiving" ? qsTr("empfängt") : qsTr("sucht")
            }
            InfoLine { objectName: root.prefix + "FileSource"; elide: Text.ElideRight; text: picture.source }
            InfoLine { objectName: root.prefix + "FileNote"; elide: Text.ElideMiddle; text: picture.fileName }
            InfoLine { objectName: root.prefix + "FileCount"; wrapMode: Text.WordWrap; text: picture.count }
            InfoLine {
                objectName: root.prefix + "Details"
                wrapMode: Text.WordWrap
                text: !root.st.running || !root.st.mode ? ""
                    : [root.signalMode,
                       "S/N " + Theme.num(root.st.snrDb, 1) + " dB",
                       root.signalWidth + (root.offsetHz >= 0 ? "+" : "") + root.offsetHz + " Hz"
                      ].join(root.infoInside ? "\n" : " · ")
            }
        }
    }
    // How much goes out, how much of it is out and how long it takes.
    Component {
        id: sendProgress
        ColumnLayout {
            spacing: 0
            InfoLine {
                objectName: root.prefix + "SendBytes"
                wrapMode: Text.WordWrap
                text: root.progressing ? qsTr("zu senden %1").arg(root.txAmount(1)) : ""
            }
            InfoLine {
                objectName: root.prefix + "SentBytes"
                wrapMode: Text.WordWrap
                color: Theme.tx
                text: root.progressing ? qsTr("gesendet %1").arg(root.txAmount(root.sentShare)) : ""
            }
            InfoLine {
                objectName: root.prefix + "SendLength"
                wrapMode: Text.WordWrap
                text: root.progressing ? qsTr("Dauer %1 min").arg(root.clock(root.tx.lengthS)) : ""
            }
            InfoLine {
                objectName: root.prefix + "SendLeft"
                wrapMode: Text.WordWrap
                text: root.progressing ? qsTr("noch %1 min").arg(root.clock(root.tx.lengthS - root.tx.positionS)) : ""
            }
        }
    }
    component ListFrame: Rectangle {
        Layout.fillWidth: true
        implicitHeight: root.frameHeight
        color: "transparent"
        border.color: Theme.border
        radius: 4
    }

    // The picture of a row in the lists; for a file or an unreadable picture its extension.
    component Preview: Rectangle {
        id: preview
        property string path
        property color textColor: Theme.dim
        function load() { small.image = root.modem.thumbnail(path) }
        width: 60
        height: 40
        radius: 2
        color: "transparent"
        border.color: Theme.border
        onPathChanged: load()
        PictureView {
            id: small
            objectName: root.prefix + "Preview"
            anchors.fill: parent
            anchors.margins: 1
        }
        Label {
            objectName: root.prefix + "PreviewKind"
            anchors.centerIn: parent
            visible: small.empty
            textFormat: Text.PlainText
            color: preview.textColor
            font.pixelSize: 11
            text: preview.path.substring(preview.path.lastIndexOf(".") + 1).substring(0, 4).toUpperCase()
        }
        Connections {
            target: root.modem
            function onThumbnailReady(path) {
                if (path === preview.path)
                    preview.load()
            }
        }
    }
    readonly property int listRow: 46 // three of them fill a list

    // The columns, and to their right the messages; in a narrow window below them.
    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.messagesBeside
            ? root.columnsWidth + 12 + root.messagesMaximum : Number.POSITIVE_INFINITY
        columns: root.messagesBeside ? 2 : 1
        columnSpacing: 12
        rowSpacing: 12
        RowLayout {
            Layout.fillWidth: !root.messagesBeside
            Layout.preferredWidth: root.messagesBeside ? root.columnsWidth : -1
            Layout.maximumWidth: root.columnsWidth
            Layout.alignment: Qt.AlignTop
            spacing: 12
            ColumnLayout {
                id: settings
                visible: !root.receiveOnly
                Layout.fillWidth: false
                Layout.preferredWidth: root.settingsWidth
                Layout.alignment: Qt.AlignTop
                spacing: 6
                Label { text: qsTr("Senden mit"); color: Theme.dim; font.pixelSize: 11 }
                Loader { sourceComponent: root.choices }
                // What suits the own signal, measured on the own transmission from QO-100.
                component AdviceLine: InfoLine {
                    Layout.preferredWidth: 1 // wraps instead of making the column wider
                    wrapMode: Text.WordWrap
                }
                ColumnLayout {
                    objectName: root.prefix + "Advice"
                    readonly property var advice: root.modem.advice
                    readonly property bool known: advice.state === "known"
                    id: adviceBox
                    Layout.fillWidth: true
                    visible: !!advice.state
                    spacing: 0
                    AdviceLine {
                        objectName: root.prefix + "AdviceMissing"
                        visible: !adviceBox.known
                        text: qsTr("Für eine Empfehlung einmal mit „Eigene Sendung mitlesen“ senden.")
                    }
                    AdviceLine {
                        objectName: root.prefix + "AdviceSnr"
                        visible: adviceBox.known
                        text: adviceBox.known ? "S/N " + Theme.num(adviceBox.advice.snrDb, 1) + " dB, "
                                                + adviceBox.advice.utc.toISOString().substring(11, 16) + " UTC" : ""
                    }
                    AdviceLine {
                        objectName: root.prefix + "AdviceText"
                        visible: adviceBox.known
                        color: adviceBox.advice.fits ? Theme.good : Theme.text
                        text: !adviceBox.known ? "" : adviceBox.advice.fits ? qsTr("Einstellung passt.")
                            : qsTr("Empfohlen: %1").arg(root.recommended)
                    }
                    AdviceLine {
                        objectName: root.prefix + "AdviceNext"
                        visible: adviceBox.known && (adviceBox.advice.weak || root.missing !== "")
                        color: adviceBox.advice.weak ? Theme.warn : Theme.dim
                        text: !adviceBox.known ? ""
                            : adviceBox.advice.weak ? qsTr("Signal schwach. Mehr Leistung hilft, aber unter der Bake bleiben.")
                            : root.missing
                    }
                    Button {
                        objectName: root.prefix + "Apply"
                        Layout.topMargin: 6
                        implicitWidth: 90
                        visible: adviceBox.known && !adviceBox.advice.fits
                        text: "Apply"
                        onClicked: root.modem.applyAdvice()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: root.applyHint
                    }
                }
            }

            // -- Pictures to send ----------------------------------------------------
            Column {
                visible: !root.receiveOnly
                Label { text: qsTr("Zum Senden"); color: Theme.dim; font.pixelSize: 11 }
                RowLayout {
                    spacing: 6
                    Button {
                        objectName: root.prefix + "Add"
                        implicitWidth: 90
                        text: "Add …"
                        onClicked: addDialog.open()
                    }
                    Button {
                        objectName: root.prefix + "Remove"
                        implicitWidth: 90
                        text: "Remove"
                        enabled: root.markedIndex >= 0
                        onClicked: root.modem.removeSendFile(root.markedIndex)
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Nimmt den markierten Eintrag aus der Liste. Die Datei selbst bleibt.")
                    }
                }
                ListFrame {
                    ListView {
                        id: sendList
                        objectName: root.prefix + "SendList"
                        anchors.fill: parent
                        anchors.margins: 4
                        anchors.rightMargin: !root.progressing ? 4
                            : 4 + sendStrip.width + 6 + (root.infoInside ? root.infoWidth + 6 : 0)
                        clip: true
                        // By number: a tick changes the row and does not scroll the list back.
                        model: root.modem.sendFiles.length
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle {
                            id: sendRow
                            required property int index
                            readonly property var modelData: root.modem.sendFiles[index] || ({ path: "", name: "" })
                            readonly property bool chosen: index === root.markedIndex
                            width: sendList.width - 12
                            height: root.listRow
                            radius: 2
                            color: chosen ? Theme.highlight : "transparent"
                            CtlCheck {
                                objectName: root.prefix + "SendCheck"
                                anchors.left: parent.left
                                anchors.leftMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                labelWidth: 0
                                spacing: 0
                                value: !!sendRow.modelData.checked
                                onToggled: on => root.modem.setSendChecked(sendRow.index, on)
                            }
                            Item {
                                anchors.fill: parent
                                anchors.leftMargin: 28 // 4, the box of 18 and 6
                                Preview {
                                    id: sendPreview
                                    anchors.verticalCenter: parent.verticalCenter
                                    path: sendRow.modelData.path
                                    textColor: sendRow.chosen ? Theme.highlightText : Theme.dim
                                }
                                Label {
                                    objectName: root.prefix + "SendName"
                                    anchors.left: sendPreview.right
                                    anchors.leftMargin: 6
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    wrapMode: Text.WrapAnywhere
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    color: sendRow.chosen ? Theme.highlightText : Theme.text
                                    font.pixelSize: 12
                                    text: sendRow.modelData.name
                                }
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
                            text: qsTr("Noch nichts in der Liste. Add nimmt Bilder und Dateien auf.")
                        }
                    }
                    // Like the segments received: full at the start, empty at the end.
                    SegmentStrip {
                        id: sendStrip
                        objectName: root.prefix + "SendStrip"
                        readonly property int boxes: 32
                        readonly property int full: Math.ceil(boxes * (1 - root.sentShare))
                        anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 4 }
                        visible: root.progressing
                        vertical: true
                        fillColor: Theme.tx // red = transmitting (R6)
                        segments: root.progressing ? "1".repeat(full) + "0".repeat(boxes - full) : ""
                    }
                    Loader {
                        anchors { right: sendStrip.left; top: parent.top; margins: 4; rightMargin: 6 }
                        width: root.infoWidth
                        active: root.progressing && root.infoInside
                        sourceComponent: sendProgress
                    }
                }
                RowLayout {
                    spacing: 6
                    Button {
                        objectName: root.prefix + "Send"
                        // As wide as the list, together with USB-D when that is next to it.
                        implicitWidth: root.columnWidth - (switchMode.visible ? switchMode.width + 6 : 0)
                        text: root.sending || root.counting ? "Stop"
                            : root.info.count > 0 ? "Send · " + root.clock(root.info.seconds) + " min" : "Send"
                        checkable: true
                        checked: root.sending || root.counting
                        highlighted: checked
                        enabled: root.sending || root.counting || (!root.info.problem && !root.info.preparing)
                        // The countdown first; a running repetition stays.
                        onClicked: root.counting ? root.cancelCountdown() : root.sending ? root.modem.stopSending() : root.modem.send()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sendet die angehakten Einträge nacheinander. Stop bricht sofort ab.")
                    }
                    Button {
                        id: switchMode
                        objectName: root.prefix + "SwitchMode"
                        implicitWidth: 90
                        visible: !root.sending && root.info.problem === "mode"
                        text: root.info.dataMode
                        onClicked: root.modem.switchMode()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: root.switchHint
                    }
                }
                RowLayout {
                    spacing: 12
                    CtlCheck {
                        objectName: root.prefix + "AutoResend"
                        label: "REQ Ack Auto"
                        labelWidth: labelImplicitWidth
                        value: root.modem.autoResend
                        onToggled: on => root.modem.autoResend = on
                        HoverHandler { id: autoResendHover }
                        ToolTip.visible: autoResendHover.hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sendet angeforderte Segmente nach einer kurzen Pause ohne Klick nach, höchstens dreimal je Bild. Stop bricht ab. Receive muss an sein. Nur einschalten, solange jemand an der Station ist. Beim Schließen des Bereichs und nach jedem Programmstart aus.")
                    }
                    CtlChoice {
                        objectName: root.prefix + "Repeat"
                        label: "Repeat"
                        labelWidth: -1
                        boxWidth: 90
                        options: [[0, qsTr("Aus")]].concat([1, 2, 3, 5, 10, 15, 20, 30, 60].map(m => [m, m + " min"]))
                        value: root.modem.repeat ? root.modem.repeatMinutes : 0
                        onChosen: v => {
                            if (v > 0)
                                root.modem.repeatMinutes = v
                            root.modem.repeat = v > 0
                        }
                        HoverHandler { id: repeatHover }
                        ToolTip.visible: repeatHover.hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sendet die angehakten Einträge nach der eingestellten Zeit erneut, bis Sie Stop drücken. Mit „Aus“ verliert jeder Eintrag seinen Haken, sobald er gesendet ist.")
                    }
                }
                RowLayout {
                    spacing: 12
                    CtlCheck {
                        objectName: root.prefix + "Monitor"
                        label: qsTr("Eigene Sendung mitlesen")
                        labelWidth: labelImplicitWidth
                        value: root.modem.monitor
                        onToggled: on => root.modem.monitor = on
                        HoverHandler { id: monitorHover }
                        ToolTip.visible: monitorHover.hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Zeigt beim Senden über QO-100, was vom Satelliten zurückkommt: Bild, Segmente und S/N. Receive muss an sein. Gespeichert wird nichts.")
                    }
                    CtlCheck {
                        objectName: root.prefix + "SelfTest"
                        label: qsTr("Selbsttest")
                        labelWidth: labelImplicitWidth
                        available: !root.simplex
                        value: root.modem.selfTest
                        onToggled: on => root.modem.selfTest = on
                        HoverHandler { id: selfTestHover }
                        ToolTip.visible: selfTestHover.hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Zum Ausprobieren über QO-100: Ihre eigene Sendung zählt wie die einer anderen Station. Von Bildern und Dateien geht beim Empfang absichtlich ein Stück verloren, damit sich REQ und Resend testen lassen. Nachrichten erscheinen zusätzlich als empfangen. Receive muss an sein. Gespeichert wird nichts. Beim Schließen des Bereichs und nach jedem Programmstart aus.")
                    }
                }
                Button {
                    objectName: root.prefix + "Resend"
                    implicitWidth: 90
                    visible: root.asked !== null
                    enabled: root.idle
                    text: "Resend"
                    onClicked: root.modem.resend()
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Sendet nur die angeforderten Segmente. Alle, denen welche davon fehlen, vervollständigen damit ihren Empfang.")
                }
                Label {
                    objectName: root.prefix + "Asked"
                    Layout.fillWidth: true
                    visible: root.asked !== null
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    color: Theme.text
                    font.pixelSize: 12
                    text: !root.asked ? ""
                        : (root.modem.inBytes ? qsTr("%1 fordert %2 von %3 kB an: %4, %5 min") : qsTr("%1 fordert %2 von %3 Segmenten an: %4, %5 min"))
                          .arg(root.asked.callsigns || "?").arg(root.amount(root.asked.missing))
                          .arg(root.amount(root.asked.total)).arg(root.asked.name).arg(root.clock(root.asked.seconds))
                }
                Label {
                    objectName: root.prefix + "SendState"
                    Layout.fillWidth: true
                    visible: text !== ""
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    color: root.tx.phase === "sending" ? Theme.good : Theme.dim
                    font.pixelSize: 12
                    text: (root.st.autoResendS || 0) > 0 ? qsTr("sendet Segmente nach in %1 s").arg(root.st.autoResendS)
                        : root.counting ? qsTr("fordert Segmente an in %1 s").arg(root.st.autoS)
                        : root.tx.phase === "preparing" ? qsTr("wird vorbereitet")
                        : root.tx.phase === "sending" && root.tx.kind === "request"
                          ? qsTr("fordert Segmente an, noch %1 min").arg(root.clock(root.tx.lengthS - root.tx.positionS))
                        : root.tx.phase === "sending" && root.tx.kind === "resend"
                          ? qsTr("sendet Segmente nach, noch %1 min").arg(root.clock(root.tx.lengthS - root.tx.positionS))
                        : root.tx.phase === "sending" && root.tx.kind === "message"
                          ? qsTr("sendet Nachricht, noch %1 min").arg(root.clock(root.tx.lengthS - root.tx.positionS))
                        : root.tx.phase === "waiting" ? qsTr("nächste Sendung in %1 min").arg(root.clock(root.tx.nextS))
                        : root.info.preparing ? qsTr("wird vorbereitet") : ""
                }
                Loader {
                    Layout.fillWidth: true
                    active: root.progressing && !root.infoInside
                    visible: active
                    sourceComponent: sendProgress
                }
                Label {
                    objectName: root.prefix + "SendNote"
                    Layout.fillWidth: true
                    visible: text !== ""
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    color: Theme.warn
                    font.pixelSize: 12
                    text: root.tx.limited ? qsTr("ALC oder Begrenzer greift ein, das verschlechtert das Signal.")
                        : root.tx.error ? root.reason(root.tx.error)
                        : root.sending ? ""
                        : root.info.failed ? qsTr("„%1“ lässt sich nicht senden.").arg(root.info.failed)
                        : root.info.station && (root.asked || root.st.open > 0 || messages.text !== "") ? root.reason(root.info.station)
                        : root.info.problem && root.modem.sendFiles.length > 0 ? root.reason(root.info.problem) : ""
                }
            }

            // -- The picture arriving ------------------------------------------------
            Column {
                Label { text: root.listing ? qsTr("Empfangen") : qsTr("Aktuelles Bild"); color: Theme.dim; font.pixelSize: 11 }
                RowLayout {
                    id: pictureButtons
                    spacing: 6
                    Button {
                        objectName: root.prefix + "Folder"
                        implicitWidth: 90
                        checkable: true
                        checked: root.listing
                        highlighted: checked
                        text: "Folder"
                        onClicked: root.listing = !root.listing
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Wechselt zwischen dem Bild und der Liste der empfangenen Bilder und Dateien. Ein Doppelklick auf das Bild öffnet den Ordner.")
                    }
                    Button {
                        objectName: root.prefix + "Large"
                        implicitWidth: 90
                        text: "Large"
                        onClicked: root.pictureWindow.open()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Zeigt das Bild groß in einem eigenen Fenster.")
                    }
                }
                // The picture or, with Folder, the list of what has been received.
                Item {
                    Layout.fillWidth: true
                    implicitHeight: root.frameHeight
                    FileModemPicture {
                        id: picture
                        anchors.fill: parent
                        visible: !root.listing
                        bare: true
                        modem: root.modem
                        prefix: root.prefix
                        pictureHeight: root.frameHeight
                        sideRoom: segmentStrip.width + 6 + (root.infoInside ? root.infoWidth + 6 : 0)
                    }
                    // At the right edge of the frame, so the next frame is 12 away like every other.
                    SegmentStrip {
                        id: segmentStrip
                        objectName: root.prefix + "Segments"
                        anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 4 }
                        visible: !root.listing
                        vertical: true
                        segments: picture.segments
                    }
                    Item {
                        objectName: root.prefix + "Info"
                        anchors { right: segmentStrip.left; top: parent.top; bottom: parent.bottom; margins: 4; rightMargin: 6 }
                        width: root.infoWidth
                        visible: !root.listing && root.infoInside
                        clip: true
                        Loader {
                            width: parent.width
                            active: root.infoInside
                            sourceComponent: signalInfo
                        }
                    }
                    ListFrame {
                        anchors.fill: parent
                        visible: root.listing
                        ListView {
                            id: receivedList
                            objectName: root.prefix + "ReceivedList"
                            anchors.fill: parent
                            anchors.margins: 4
                            clip: true
                            model: root.modem.received
                            ScrollBar.vertical: ScrollBar {}
                            delegate: Rectangle {
                                id: receivedRow
                                required property var modelData
                                readonly property bool chosen: modelData.path === root.modem.pictureInfo.path
                                width: receivedList.width - 12
                                height: root.listRow
                                radius: 2
                                color: chosen ? Theme.highlight : "transparent"
                                Preview {
                                    id: receivedPreview
                                    anchors.left: parent.left
                                    anchors.leftMargin: 2
                                    anchors.verticalCenter: parent.verticalCenter
                                    path: receivedRow.modelData.path
                                    textColor: receivedRow.chosen ? Theme.highlightText : Theme.dim
                                }
                                Label {
                                    objectName: root.prefix + "ReceivedText"
                                    anchors.left: receivedPreview.right
                                    anchors.leftMargin: 6
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    elide: Text.ElideRight
                                    color: receivedRow.chosen ? Theme.highlightText : Theme.text
                                    font.pixelSize: 12
                                    fontSizeMode: Text.HorizontalFit // the font of Linux is wider
                                    minimumPixelSize: 11
                                    // 2026-12-23 14:05 UTC, below it DL1EGL
                                    text: receivedRow.modelData.utc.toISOString().substring(0, 16).replace("T", " ") + " UTC\n"
                                          + [receivedRow.modelData.callsign, receivedRow.modelData.kind].filter(part => !!part).join("  ")
                                }
                                TapHandler {
                                    onTapped: {
                                        root.modem.show(receivedRow.modelData.path)
                                        root.listing = false
                                    }
                                }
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
                }
                RowLayout {
                    spacing: 6
                    Button {
                        objectName: root.prefix + "Receive"
                        implicitWidth: 90
                        checkable: true
                        checked: !!root.st.running
                        highlighted: checked
                        text: "Receive"
                        onClicked: root.modem.setReceive(!root.st.running)
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: root.receiveHint
                    }
                    Button {
                        objectName: root.prefix + "Request"
                        visible: !root.receiveOnly
                        implicitWidth: Math.max(90, implicitContentWidth + leftPadding + rightPadding)
                        enabled: (root.st.open || 0) > 0 && root.st.signal !== "receiving" && root.idle
                        text: "REQ Missing"
                        onClicked: root.modem.requestMissing()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Bittet die sendende Station um die fehlenden Segmente. Geht kurz auf Sendung. Haben mehrere Bilder Lücken, fragt StyXmtr sie nacheinander ab, jedes einmal. Stop bricht ab.")
                    }
                    // As soon as it is about more than the picture shown.
                    Label {
                        objectName: root.prefix + "Open"
                        Layout.fillWidth: true
                        visible: !root.receiveOnly && (root.st.open || 0) > (root.st.missing > 0 ? 1 : 0)
                        elide: Text.ElideRight
                        color: Theme.dim
                        font.pixelSize: 12
                        text: qsTr("%1 mit Lücken").arg(root.st.open || 0)
                    }
                }
                CtlCheck {
                    objectName: root.prefix + "AutoRequest"
                    visible: !root.receiveOnly
                    label: "REQ Auto"
                    labelWidth: labelImplicitWidth
                    value: root.modem.autoRequest
                    onToggled: on => root.modem.autoRequest = on
                    HoverHandler { id: autoHover }
                    ToolTip.visible: autoHover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Fordert fehlende Segmente nach dem Ende einer Sendung oder Serie ohne Klick an, ein Bild nach dem anderen, höchstens zweimal je Bild. Stop bricht ab. Nur einschalten, solange jemand an der Station ist. Nach jedem Programmstart aus.")
                }
                Label {
                    objectName: root.prefix + "Note"
                    Layout.fillWidth: true
                    visible: text !== ""
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    color: Theme.warn
                    font.pixelSize: 12
                    text: root.st.error ? qsTr("Nicht gespeichert: %1").arg(root.st.error)
                        : root.st.rejected ? qsTr("„%1“ ist weder Bild noch erlaubte Datei und wurde verworfen.").arg(root.st.rejected)
                        : root.st.droppedS >= 1 ? qsTr("Der Rechner kommt nicht mit: %1 s Ton verloren.").arg(Theme.num(root.st.droppedS, 0))
                        : ""
                }
                Loader {
                    Layout.fillWidth: true
                    active: !root.infoInside
                    visible: active
                    sourceComponent: signalInfo
                }
            }
        }

        // -- Messages -------------------------------------------------------------
        FileModemMessages {
            id: messages
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            beside: root.messagesBeside
            // Beside the picture the list is level with it and as high.
            besideTop: pictureButtons.implicitHeight + 6
            besideHeight: root.frameHeight
            modem: root.modem
            prefix: root.prefix
            sendHint: root.messageHint
            idle: root.idle
            receiveOnly: root.receiveOnly
            clock: root.clock
        }
    }
    Label {
        objectName: root.prefix + "Hint"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        text: root.hint
    }

    FileDialog {
        id: addDialog
        title: qsTr("Bilder und Dateien zum Senden wählen")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Bilder und Dateien (%1)").arg("*.jpg *.jpeg *.png *.gif *.bmp *.jp2 *.txt *.adi *.csv *.gpx *.pdf"),
                      qsTr("Bilder (*.jpg *.jpeg *.png *.gif *.bmp *.jp2)"),
                      qsTr("Dateien (%1)").arg("*.txt *.adi *.csv *.gpx *.pdf")]
        onAccepted: root.modem.addSendFiles(selectedFiles)
    }
}
