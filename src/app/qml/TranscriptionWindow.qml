// Transcription: the window with the text. One per program (in Main.qml), opened
// and closed through the button Transcription in its panel. Closing the window
// switches the transcription off, so there is no "running but unseen".
// The newest section is at the bottom and the list follows it as long as nobody
// has scrolled up. A change of frequency by more than 1 kHz gets a line of its own.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

SideWindow {
    id: root
    objectName: "transcriptionWindow"
    required property var transcriber
    readonly property var lines: transcriber ? transcriber.lines : []
    title: qsTr("Transkription")
    width: 820
    height: 560
    minimumWidth: 480
    minimumHeight: 240

    // On: start the recognition and show the window; off: both end.
    function open() {
        if (!root.transcriber.running)
            root.transcriber.start()
        root.show()
        root.raise()
        root.requestActivate()
    }
    function shut() {
        root.transcriber.stop()
        root.close()
    }
    onClosing: root.transcriber.stop()

    // Size and place, and the settings of the panel (there can be two panels,
    // one per layout, but only this one window).
    Settings {
        id: place
        category: "ui/transcriptionWindow"
        property int x: -1
        property int y: -1
        property int width: 820
        property int height: 560
    }
    Settings {
        id: saved
        category: "ui/transcription"
        property string model: ""
        property string language: "auto"
        property bool saveText: false
        property string translate: "off"
        property bool ownTx: false
    }
    Component.onCompleted: {
        width = place.width
        height = place.height
        if (place.x >= 0 && place.y >= 0) {
            x = place.x
            y = place.y
        }
        if (saved.model !== "")
            root.transcriber.model = saved.model
        root.transcriber.language = saved.language
        root.transcriber.saveText = saved.saveText
        root.transcriber.translate = saved.translate
        root.transcriber.ownTx = saved.ownTx
    }
    onVisibleChanged: {
        if (visible)
            return
        place.x = x
        place.y = y
        place.width = width
        place.height = height
    }
    Connections {
        target: root.transcriber
        function onSettingsChanged() {
            saved.model = root.transcriber.model
            saved.language = root.transcriber.language
            saved.saveText = root.transcriber.saveText
            saved.translate = root.transcriber.translate
            saved.ownTx = root.transcriber.ownTx
        }
    }

    // The text with the callsigns and locators in bold.
    function styled(text, calls) {
        let out = String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
        for (const call of (calls || []))
            out = out.replace(new RegExp("\\b" + call + "\\b", "g"), "<b>" + call + "</b>")
        return out
    }
    function khz(hz) {
        return Theme.num(hz / 1000, 1)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6

        RowLayout {
            spacing: 10
            Label { text: "UTC"; color: Theme.dim; Layout.preferredWidth: 40 }
            Label { text: "kHz"; color: Theme.dim; Layout.preferredWidth: kHzMetrics.width; horizontalAlignment: Text.AlignRight }
            Label { text: qsTr("Sprache"); color: Theme.dim; Layout.preferredWidth: 50 }
            Label { text: qsTr("Text"); color: Theme.dim; Layout.fillWidth: true }
        }
        TextMetrics { id: kHzMetrics; font.family: Fonts.mono; text: "10.489.999,9" }

        ListView {
            id: list
            objectName: "transcriptionList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: root.lines
            // Follows the newest line unless scrolled up by hand.
            property bool follow: true
            onMovementEnded: follow = atYEnd
            onCountChanged: if (follow) Qt.callLater(positionViewAtEnd)
            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                Component.onCompleted: implicitWidth = 2 * implicitWidth
            }
            delegate: ColumnLayout {
                id: row
                required property var modelData
                required property int index
                readonly property var before: index > 0 ? root.lines[index - 1] : null
                readonly property bool newFrequency: !!before
                    && Math.abs(modelData.frequencyHz - before.frequencyHz) > 1000
                width: ListView.view.width - 24
                spacing: 4
                // A new frequency: a line of its own.
                RowLayout {
                    visible: row.newFrequency
                    Layout.topMargin: 6
                    spacing: 8
                    Rectangle { Layout.preferredWidth: 40; Layout.preferredHeight: 1; color: Theme.border }
                    Label { color: Theme.dim; text: root.khz(row.modelData.frequencyHz) + " kHz" }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }
                }
                RowLayout {
                    spacing: 10
                    Label {
                        text: row.modelData.utc || ""
                        color: Theme.text; font.family: Fonts.mono
                        Layout.preferredWidth: 40; Layout.alignment: Qt.AlignTop
                    }
                    Label {
                        text: root.khz(row.modelData.frequencyHz)
                        color: Theme.text; font.family: Fonts.mono
                        Layout.preferredWidth: kHzMetrics.width; Layout.alignment: Qt.AlignTop
                        horizontalAlignment: Text.AlignRight
                    }
                    Label {
                        text: (row.modelData.own ? "TX " : "")
                              + (row.modelData.language ? String(row.modelData.language).toUpperCase() : "–")
                        color: Theme.dim
                        Layout.preferredWidth: 50; Layout.alignment: Qt.AlignTop
                    }
                    Label {
                        objectName: "transcriptionText"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        textFormat: Text.StyledText
                        color: Theme.text
                        text: root.styled(row.modelData.text, (row.modelData.callsigns || []).concat(row.modelData.locators || []))
                    }
                }
                // The translation under the text, in dim, with its language where
                // the language of the text stands.
                RowLayout {
                    visible: !!row.modelData.translation
                    spacing: 10
                    Item { Layout.preferredWidth: 40 }
                    Item { Layout.preferredWidth: kHzMetrics.width }
                    Label {
                        text: String(row.modelData.translationLanguage || "").toUpperCase()
                        color: Theme.dim
                        Layout.preferredWidth: 50; Layout.alignment: Qt.AlignTop
                    }
                    Label {
                        objectName: "transcriptionTranslation"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        textFormat: Text.StyledText
                        color: Theme.dim
                        text: root.styled(row.modelData.translation || "", (row.modelData.callsigns || []).concat(row.modelData.locators || []))
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                color: Theme.dim
                text: qsTr("Noch nichts erkannt.")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                objectName: "transcriptionCount"
                Layout.fillWidth: true
                color: Theme.dim
                text: qsTr("%1 Durchgänge").arg(list.count)
            }
            Button {
                id: copyButton
                objectName: "transcriptionCopy"
                property bool copied: false
                implicitWidth: 90
                enabled: list.count > 0
                text: copied ? "Copied" : "Copy"
                onClicked: {
                    root.transcriber.copyToClipboard()
                    copied = true
                    copiedTimer.restart()
                }
                Timer { id: copiedTimer; interval: 2000; onTriggered: copyButton.copied = false }
            }
            Button {
                objectName: "transcriptionClear"
                implicitWidth: 90
                enabled: list.count > 0
                text: "Clear"
                onClicked: root.transcriber.clear()
            }
        }
    }
}
