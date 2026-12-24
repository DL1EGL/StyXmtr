// Digital SSTV (HamDRM), three columns as laid out by the author (24 Dec 2026):
// how to send, the pictures to send with Send, and the picture arriving right now
// with its segments and Receive, whose place the received pictures take with Folder. The first column
// counts for sending only, the receiver recognises all of it by itself. To the right of
// the picture the short messages (HamDrmMessages.qml), in a narrow window below.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: "hamdrmPanel"
    required property var hamdrm
    // The large picture (HamDrmWindow in Main.qml), one per program.
    property var pictureWindow
    readonly property var st: hamdrm ? hamdrm.state : ({})
    property bool listing: false // column 3 shows the received pictures instead of the picture
    readonly property int frameHeight: 148 // the list and the picture
    readonly property int settingsWidth: 150
    readonly property int columnWidth: 318 // fits the narrowest window
    // The information about the signal stands in the frame, to the right of the picture;
    // on a screen too small for the columns it goes below.
    readonly property int infoWidth: 120
    readonly property bool infoInside: picture.width >= 300
    // The messages stand to the right of the segments. From fixed sizes only, as the
    // layout itself depends on it.
    readonly property real columnsWidth: settingsWidth + 2 * (columnWidth + 12) + 18
    readonly property int messagesMinimum: 270
    readonly property int messagesMaximum: 2 * columnWidth + 12
    readonly property bool messagesBeside: width - columnsWidth >= 12 + messagesMinimum
    readonly property var format: hamdrm.txFormat
    readonly property var info: hamdrm.sendInfo
    readonly property var tx: hamdrm.sending
    readonly property bool sending: tx.phase !== ""
    // To a request or to sending segments again, both without a click.
    readonly property bool counting: (st.autoS || 0) > 0 || (st.autoResendS || 0) > 0
    // Segments go out again without a click only while the panel with its Stop is in sight.
    onVisibleChanged: if (!visible) hamdrm.autoResend = false
    Component.onDestruction: if (hamdrm) hamdrm.autoResend = false
    function cancelCountdown() {
        if ((st.autoResendS || 0) > 0)
            hamdrm.cancelAutoResend()
        if ((st.autoS || 0) > 0)
            hamdrm.cancelAutoRequest()
    }
    // Room for a request or for sending segments again: idle or between two rounds.
    readonly property bool idle: (tx.phase === "" || tx.phase === "waiting") && !info.station
    readonly property var asked: hamdrm.requests.length > 0 ? hamdrm.requests[0] : null
    // 94 -> "1:34"
    function clock(seconds) {
        const s = Math.max(0, Math.round(seconds))
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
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
    readonly property int markedIndex: hamdrm.sendFiles.findIndex(file => file.path === markedPath)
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
                objectName: "hamdrmSignal"
                wrapMode: Text.WordWrap
                color: root.st.running && root.st.signal === "receiving" ? Theme.good : Theme.dim
                text: !root.st.running ? qsTr("Empfang aus")
                    : root.st.own ? (root.st.signal === "receiving" ? qsTr("liest die eigene Sendung mit")
                                                                    : qsTr("wartet auf die eigene Sendung"))
                    : root.st.signal === "receiving" ? qsTr("empfängt") : qsTr("sucht")
            }
            InfoLine { objectName: "hamdrmFileSource"; elide: Text.ElideRight; text: picture.source }
            InfoLine { objectName: "hamdrmFileNote"; elide: Text.ElideMiddle; text: picture.fileName }
            InfoLine { objectName: "hamdrmFileCount"; wrapMode: Text.WordWrap; text: picture.count }
            InfoLine {
                objectName: "hamdrmDetails"
                wrapMode: Text.WordWrap
                text: !root.st.running || !root.st.mode ? ""
                    : [root.st.mode + (root.st.qam > 0 ? ", " + root.st.qam + "-QAM" : ""),
                       "S/N " + Theme.num(root.st.snrDb, 1) + " dB",
                       Theme.num(root.st.bandwidthKhz, 1) + " kHz · " + (root.offsetHz >= 0 ? "+" : "") + root.offsetHz + " Hz"
                      ].join(root.infoInside ? "\n" : " · ")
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
        function load() { small.image = root.hamdrm.thumbnail(path) }
        width: 60
        height: 40
        radius: 2
        color: "transparent"
        border.color: Theme.border
        onPathChanged: load()
        PictureView {
            id: small
            objectName: "hamdrmPreview"
            anchors.fill: parent
            anchors.margins: 1
        }
        Label {
            objectName: "hamdrmPreviewKind"
            anchors.centerIn: parent
            visible: small.empty
            textFormat: Text.PlainText
            color: preview.textColor
            font.pixelSize: 11
            text: preview.path.substring(preview.path.lastIndexOf(".") + 1).substring(0, 4).toUpperCase()
        }
        Connections {
            target: root.hamdrm
            function onThumbnailReady(path) {
                if (path === preview.path)
                    preview.load()
            }
        }
    }
    readonly property int listRow: 46 // three of them fill a list

    // -- How to send ---------------------------------------------------------
    component FormatChoice: CtlChoice {
        id: choice
        required property string key
        property string hint
        labelWidth: 56
        boxWidth: 84
        value: root.format[key]
        onChosen: v => root.hamdrm.setTxFormat(key, v)
        HoverHandler { id: choiceHover }
        ToolTip.visible: choiceHover.hovered
        ToolTip.delay: 600
        ToolTip.text: choice.hint
    }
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
            Layout.alignment: Qt.AlignTop
            spacing: 12
            ColumnLayout {
                id: settings
                Layout.fillWidth: false
                Layout.preferredWidth: root.settingsWidth
                Layout.alignment: Qt.AlignTop
                spacing: 6
                Label { text: qsTr("Senden mit"); color: Theme.dim; font.pixelSize: 11 }
                FormatChoice {
                    objectName: "hamdrmMode"
                    key: "mode"
                    label: "Mode"
                    options: [["A", "A"], ["B", "B"], ["E", "E"]]
                    hint: qsTr("A ist am schnellsten, B hält Mehrwege besser aus, E am besten. Beim Empfang erkennt StyXmtr den Mode selbst.")
                }
                FormatChoice {
                    objectName: "hamdrmQam"
                    key: "qam"
                    label: "QAM"
                    options: [[4, "4"], [16, "16"], [64, "64"]]
                    hint: qsTr("4 kommt am sichersten an und reicht ab knapp 6 dB S/N. 16 und 64 sind schneller, brauchen aber mehr: 16 ab 11 dB, 64 ab 16 dB.")
                }
                FormatChoice {
                    objectName: "hamdrmKhz"
                    key: "khz"
                    label: "Width"
                    options: [[2.3, Theme.num(2.3, 1) + " kHz"], [2.5, Theme.num(2.5, 1) + " kHz"]]
                    hint: qsTr("Breite des Signals")
                }
                FormatChoice {
                    objectName: "hamdrmRs"
                    key: "rs"
                    label: "RS"
                    options: [[0, "off"], [1, "RS1"], [2, "RS2"], [3, "RS3"], [4, "RS4"]]
                    hint: qsTr("Fehlerschutz über das ganze Bild: RS1 ersetzt bis zu 12 % verlorene Segmente, RS2 25 %, RS3 37 %, RS4 50 %. Dafür dauert die Sendung länger. Ohne RS wächst das Bild beim Empfänger mit. Kleine Bilder gehen immer ohne RS hinaus, EasyPal zeigt sie sonst oft nicht an.")
                }
                FormatChoice {
                    objectName: "hamdrmSize"
                    key: "size"
                    label: "Size"
                    options: [320, 480, 640, 800, 854, 960, 1024, 1280].map(n => [n, n + " px"])
                    hint: qsTr("Längere Seite des gesendeten Bildes. Kleinere Bilder bleiben, wie sie sind.")
                }
                FormatChoice {
                    objectName: "hamdrmQuality"
                    key: "quality"
                    label: "Quality"
                    options: [["low", "Low"], ["normal", "Normal"], ["high", "High"]]
                    hint: qsTr("Wie stark das Bild komprimiert wird. High sieht besser aus und dauert länger.")
                }
                // What suits the own signal, measured on the own transmission from QO-100.
                component AdviceLine: InfoLine {
                    Layout.preferredWidth: 1 // wraps instead of making the column wider
                    wrapMode: Text.WordWrap
                }
                ColumnLayout {
                    objectName: "hamdrmAdvice"
                    readonly property var advice: root.hamdrm.advice
                    readonly property bool known: advice.state === "known"
                    id: adviceBox
                    Layout.fillWidth: true
                    visible: !!advice.state
                    spacing: 0
                    AdviceLine {
                        objectName: "hamdrmAdviceMissing"
                        visible: !adviceBox.known
                        text: qsTr("Für eine Empfehlung einmal mit „Eigene Sendung mitlesen“ senden.")
                    }
                    AdviceLine {
                        objectName: "hamdrmAdviceSnr"
                        visible: adviceBox.known
                        text: adviceBox.known ? "S/N " + Theme.num(adviceBox.advice.snrDb, 1) + " dB, "
                                                + adviceBox.advice.utc.toISOString().substring(11, 16) + " UTC" : ""
                    }
                    AdviceLine {
                        objectName: "hamdrmAdviceText"
                        visible: adviceBox.known
                        color: adviceBox.advice.fits ? Theme.good : Theme.text
                        text: !adviceBox.known ? "" : adviceBox.advice.fits ? qsTr("Einstellung passt.")
                            : qsTr("Empfohlen: %1").arg(adviceBox.advice.mode + ", " + adviceBox.advice.qam + "-QAM, RS" + adviceBox.advice.rs)
                    }
                    AdviceLine {
                        objectName: "hamdrmAdviceNext"
                        visible: adviceBox.known && (adviceBox.advice.weak || adviceBox.advice.nextQam > 0)
                        color: adviceBox.advice.weak ? Theme.warn : Theme.dim
                        text: !adviceBox.known ? ""
                            : adviceBox.advice.weak ? qsTr("Signal schwach. Mehr Leistung hilft, aber unter der Bake bleiben.")
                            : qsTr("Für %1-QAM fehlen %2 dB.").arg(adviceBox.advice.nextQam).arg(Theme.num(adviceBox.advice.missingDb, 1))
                    }
                    Button {
                        objectName: "hamdrmApply"
                        Layout.topMargin: 6
                        implicitWidth: 90
                        visible: adviceBox.known && !adviceBox.advice.fits
                        text: "Apply"
                        onClicked: root.hamdrm.applyAdvice()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Stellt Mode, QAM und RS wie empfohlen ein. Die Empfehlung lässt 3 dB Reserve und gilt für das S/N an Ihrer Station.")
                    }
                }
            }

            // -- Pictures to send ----------------------------------------------------
            Column {
                Label { text: qsTr("Zum Senden"); color: Theme.dim; font.pixelSize: 11 }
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
                        ToolTip.text: qsTr("Nimmt den markierten Eintrag aus der Liste. Die Datei selbst bleibt.")
                    }
                }
                ListFrame {
                    ListView {
                        id: sendList
                        objectName: "hamdrmSendList"
                        anchors.fill: parent
                        anchors.margins: 4
                        clip: true
                        // By number: a tick changes the row and does not scroll the list back.
                        model: root.hamdrm.sendFiles.length
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle {
                            id: sendRow
                            required property int index
                            readonly property var modelData: root.hamdrm.sendFiles[index] || ({ path: "", name: "" })
                            readonly property bool chosen: index === root.markedIndex
                            width: sendList.width - 12
                            height: root.listRow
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
                                    objectName: "hamdrmSendName"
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
                }
                RowLayout {
                    spacing: 6
                    Button {
                        objectName: "hamdrmSend"
                        // As wide as the list, together with USB-D when that is next to it.
                        implicitWidth: root.columnWidth - (switchMode.visible ? switchMode.width + 6 : 0)
                        text: root.sending || root.counting ? "Stop"
                            : root.info.count > 0 ? "Send · " + root.clock(root.info.seconds) + " min" : "Send"
                        checkable: true
                        checked: root.sending || root.counting
                        highlighted: checked
                        enabled: root.sending || root.counting || (!root.info.problem && !root.info.preparing)
                        // The countdown first; a running repetition stays.
                        onClicked: root.counting ? root.cancelCountdown() : root.sending ? root.hamdrm.stopSending() : root.hamdrm.send()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sendet die angehakten Einträge nacheinander. Stop bricht sofort ab.")
                    }
                    Button {
                        id: switchMode
                        objectName: "hamdrmSwitchMode"
                        implicitWidth: 90
                        visible: !root.sending && root.info.problem === "mode"
                        text: root.info.dataMode
                        onClicked: root.hamdrm.switchMode()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Schaltet auf den Datenbetrieb um, in dem HamDRM sendet.")
                    }
                }
                RowLayout {
                    spacing: 12
                    CtlCheck {
                        objectName: "hamdrmAutoResend"
                        label: "REQ Ack Auto"
                        labelWidth: labelImplicitWidth
                        value: root.hamdrm.autoResend
                        onToggled: on => root.hamdrm.autoResend = on
                        HoverHandler { id: autoResendHover }
                        ToolTip.visible: autoResendHover.hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sendet angeforderte Segmente nach 12 s ohne Klick nach, höchstens dreimal je Bild. Stop bricht ab. Receive muss an sein. Nur einschalten, solange jemand an der Station ist. Beim Schließen des Bereichs und nach jedem Programmstart aus.")
                    }
                    CtlChoice {
                        objectName: "hamdrmRepeat"
                        label: "Repeat"
                        labelWidth: -1
                        boxWidth: 90
                        options: [[0, qsTr("Aus")]].concat([1, 2, 3, 5, 10, 15, 20, 30, 60].map(m => [m, m + " min"]))
                        value: root.hamdrm.repeat ? root.hamdrm.repeatMinutes : 0
                        onChosen: v => {
                            if (v > 0)
                                root.hamdrm.repeatMinutes = v
                            root.hamdrm.repeat = v > 0
                        }
                        HoverHandler { id: repeatHover }
                        ToolTip.visible: repeatHover.hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sendet die angehakten Einträge nach der eingestellten Zeit erneut, bis Sie Stop drücken. Mit „Aus“ verliert jeder Eintrag seinen Haken, sobald er gesendet ist.")
                    }
                }
                CtlCheck {
                    objectName: "hamdrmMonitor"
                    label: qsTr("Eigene Sendung mitlesen")
                    labelWidth: labelImplicitWidth
                    value: root.hamdrm.monitor
                    onToggled: on => root.hamdrm.monitor = on
                    HoverHandler { id: monitorHover }
                    ToolTip.visible: monitorHover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Zeigt beim Senden über QO-100, was vom Satelliten zurückkommt: Bild, Segmente und S/N. Receive muss an sein. Gespeichert wird nichts.")
                }
                Button {
                    objectName: "hamdrmResend"
                    implicitWidth: 90
                    visible: root.asked !== null
                    enabled: root.idle
                    text: "Resend"
                    onClicked: root.hamdrm.resend()
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Sendet nur die angeforderten Segmente. Alle, denen welche davon fehlen, vervollständigen damit ihren Empfang.")
                }
                Label {
                    objectName: "hamdrmAsked"
                    Layout.fillWidth: true
                    visible: root.asked !== null
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    color: Theme.text
                    font.pixelSize: 12
                    text: root.asked ? qsTr("%1 fordert %2 von %3 Segmenten an: %4, %5 min").arg(root.asked.callsigns || "?")
                                           .arg(root.asked.missing).arg(root.asked.total).arg(root.asked.name)
                                           .arg(root.clock(root.asked.seconds)) : ""
                }
                Label {
                    objectName: "hamdrmSendState"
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
                        : root.tx.phase === "sending" ? qsTr("Sendung %1 von %2, noch %3 min").arg(root.tx.index).arg(root.tx.count)
                                                            .arg(root.clock(root.tx.lengthS - root.tx.positionS))
                        : root.tx.phase === "waiting" ? qsTr("nächste Sendung in %1 min").arg(root.clock(root.tx.nextS))
                        : root.info.preparing ? qsTr("wird vorbereitet") : ""
                }
                Label {
                    objectName: "hamdrmSendNote"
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
                        : root.info.station && (root.asked || root.st.missing > 0 || messages.text !== "") ? root.reason(root.info.station)
                        : root.info.problem && root.hamdrm.sendFiles.length > 0 ? root.reason(root.info.problem) : ""
                }
            }

            // -- The picture arriving ------------------------------------------------
            Column {
                Label { id: pictureHeading; text: root.listing ? qsTr("Empfangen") : qsTr("Aktuelles Bild"); color: Theme.dim; font.pixelSize: 11 }
                RowLayout {
                    id: pictureButtons
                    spacing: 6
                    Button {
                        objectName: "hamdrmFolder"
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
                        objectName: "hamdrmLarge"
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
                    HamDrmPicture {
                        id: picture
                        anchors.fill: parent
                        visible: !root.listing
                        bare: true
                        hamdrm: root.hamdrm
                        pictureHeight: root.frameHeight
                        sideRoom: root.infoInside ? root.infoWidth + 6 : 0
                    }
                    Item {
                        objectName: "hamdrmInfo"
                        anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 4 }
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
                                    objectName: "hamdrmReceivedText"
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
                                        root.hamdrm.show(receivedRow.modelData.path)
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
                        objectName: "hamdrmReceive"
                        implicitWidth: 90
                        checkable: true
                        checked: !!root.st.running
                        highlighted: checked
                        text: "Receive"
                        onClicked: root.st.running ? root.hamdrm.stop() : root.hamdrm.start()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Sucht im Empfangston nach digitalen SSTV-Bildern und Dateien. USB einstellen, NR und Auto-Notch ausschalten. Während der eigenen Sendung pausiert der Empfang.")
                    }
                    Button {
                        objectName: "hamdrmRequest"
                        implicitWidth: Math.max(90, implicitContentWidth + leftPadding + rightPadding)
                        enabled: (root.st.missing || 0) > 0 && root.st.signal !== "receiving" && root.idle
                        text: "REQ Missing"
                        onClicked: root.hamdrm.requestMissing()
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Bittet die sendende Station um die fehlenden Segmente. Geht kurz auf Sendung.")
                    }
                }
                CtlCheck {
                    objectName: "hamdrmAutoRequest"
                    label: "REQ Auto"
                    labelWidth: labelImplicitWidth
                    value: root.hamdrm.autoRequest
                    onToggled: on => root.hamdrm.autoRequest = on
                    HoverHandler { id: autoHover }
                    ToolTip.visible: autoHover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Fordert fehlende Segmente nach dem Ende einer Sendung ohne Klick an, höchstens zweimal je Bild. Stop bricht ab. Nur einschalten, solange jemand an der Station ist. Nach jedem Programmstart aus.")
                }
                Label {
                    objectName: "hamdrmNote"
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
            // Beside the picture, level with it: the segments.
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 12 // takes the rest
                Layout.alignment: Qt.AlignTop
                Layout.leftMargin: -6 // 6 from the picture
                Layout.topMargin: pictureHeading.implicitHeight + pictureButtons.implicitHeight + 12
                spacing: 6
                SegmentStrip {
                    objectName: "hamdrmSegments"
                    Layout.alignment: Qt.AlignTop | Qt.AlignLeft
                    implicitHeight: root.frameHeight
                    vertical: true
                    segments: picture.segments
                }
            }
        }

        // -- Messages -------------------------------------------------------------
        HamDrmMessages {
            id: messages
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            beside: root.messagesBeside
            // Beside the picture the list is level with it and as high.
            besideTop: pictureButtons.implicitHeight + 6
            besideHeight: root.frameHeight
            hamdrm: root.hamdrm
            idle: root.idle
            clock: root.clock
        }
    }
    Label {
        objectName: "hamdrmHint"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        text: qsTr("Experimentelle Funktion. Senden und Mitlesen der eigenen Sendung sind über QO-100 geprüft. Der Empfang fremder Stationen und das Nachfordern fehlender Segmente sind über Funk noch nicht geprüft.")
    }

    FileDialog {
        id: addDialog
        title: qsTr("Bilder und Dateien zum Senden wählen")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Bilder und Dateien (%1)").arg("*.jpg *.jpeg *.png *.gif *.bmp *.jp2 *.txt *.adi *.csv *.gpx *.pdf"),
                      qsTr("Bilder (*.jpg *.jpeg *.png *.gif *.bmp *.jp2)"),
                      qsTr("Dateien (%1)").arg("*.txt *.adi *.csv *.gpx *.pdf")]
        onAccepted: root.hamdrm.addSendFiles(selectedFiles)
    }
}
