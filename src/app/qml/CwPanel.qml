// CW Decoder (experimental): writes down received CW, on this computer. CW Decoder
// switches it on and off; the text stands right here, one line per transmission, newest
// at the bottom. The dim end of a running line may still change.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: "cwPanel"
    required property var reader
    readonly property var st: reader ? reader.state : ({})
    spacing: 6 // like the buttons on the right

    readonly property bool behind: !!st.running && st.droppedS > 0
    readonly property string status: {
        if (st.error)
            return st.error
        if (!st.cwMode)
            return qsTr("Liest nur in CW, CW-R, CW-D und CW-R-D mit.")
        if (!st.running)
            return ""
        if (st.transmitting)
            return qsTr("Pause, eigene Sendung")
        const parts = [st.toneHz > 0 ? qsTr("Ton bei %1 Hz").arg(Theme.num(st.toneHz, 0)) : qsTr("sucht einen Ton")]
        if (st.droppedS > 0)
            parts.push(qsTr("%1 s verloren, der Rechner kommt nicht nach").arg(Theme.num(st.droppedS, 0)))
        return parts.join("  ·  ")
    }

    function escaped(text) {
        return String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }
    // The callsigns in bold, what may still change in dim.
    function styled(text, pending, calls) {
        const words = String(text).split(" ").map(word => {
            const bare = word.replace(/^[.,?]+|[.,?]+$/g, "")
            return calls.indexOf(bare) >= 0 ? "<b>" + escaped(word) + "</b>" : escaped(word)
        })
        return words.join(" ") + (pending ? "<font color=\"" + Theme.dim + "\">" + escaped(pending) + "</font>" : "")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Button {
            objectName: "cwButton"
            implicitWidth: 120
            text: "CW Decoder"
            // Selected while it runs (DESIGN.md R4), the text stays the same.
            highlighted: !!root.st.running
            onClicked: root.st.running ? root.reader.stop() : root.reader.start()
        }
        Label {
            objectName: "cwStatus"
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
            color: root.st.error || root.behind ? Theme.warn : Theme.dim
            text: root.status
        }
        RowLayout {
            spacing: 8
            Button {
                id: copyButton
                objectName: "cwCopy"
                property bool copied: false
                implicitWidth: 90
                enabled: list.count > 0
                text: copied ? "Copied" : "Copy"
                onClicked: {
                    root.reader.copyToClipboard()
                    copied = true
                    copiedTimer.restart()
                }
                Timer { id: copiedTimer; interval: 2000; onTriggered: copyButton.copied = false }
            }
            Button {
                objectName: "cwClear"
                implicitWidth: 90
                enabled: list.count > 0
                text: "Clear"
                onClicked: root.reader.clear()
            }
        }
    }

    RowLayout {
        Layout.leftMargin: 6 // level with the columns in the frame
        spacing: 10
        Label { text: "UTC"; color: Theme.dim; Layout.preferredWidth: 40 }
        Label { text: "kHz"; color: Theme.dim; Layout.preferredWidth: kHzMetrics.width; horizontalAlignment: Text.AlignRight }
        Label { text: qsTr("Text"); color: Theme.dim; Layout.fillWidth: true }
    }
    TextMetrics { id: kHzMetrics; font.family: Fonts.mono; text: "10.489.999,9" }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 148
        color: "transparent"
        border.color: Theme.border
        radius: 4
        ListView {
            id: list
            objectName: "cwList"
            anchors.fill: parent
            anchors.margins: 6
            clip: true
            spacing: 4
            model: root.reader ? root.reader.lines : null
            // Follows the newest line, also while it grows, unless scrolled up by hand.
            property bool follow: true
            function toEnd() {
                if (follow)
                    positionViewAtEnd()
            }
            onMovementEnded: follow = atYEnd
            onCountChanged: {
                if (count === 0)
                    follow = true
                Qt.callLater(toEnd)
            }
            onContentHeightChanged: Qt.callLater(toEnd)
            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                Component.onCompleted: implicitWidth = 2 * implicitWidth
                onPressedChanged: if (!pressed) list.follow = list.atYEnd
            }
            delegate: RowLayout {
                id: row
                required property string utc
                required property real frequencyHz
                required property string readText
                required property string pendingText
                required property var callsigns
                width: ListView.view.width - 24
                spacing: 10
                Label {
                    text: row.utc
                    color: Theme.text; font.family: Fonts.mono
                    Layout.preferredWidth: 40; Layout.alignment: Qt.AlignTop
                }
                Label {
                    text: Theme.num(row.frequencyHz / 1000, 1)
                    color: Theme.text; font.family: Fonts.mono
                    Layout.preferredWidth: kHzMetrics.width; Layout.alignment: Qt.AlignTop
                    horizontalAlignment: Text.AlignRight
                }
                Label {
                    objectName: "cwText"
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    textFormat: Text.StyledText
                    color: Theme.text
                    text: root.styled(row.readText, row.pendingText, row.callsigns)
                }
            }
            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                color: Theme.dim
                text: qsTr("Noch nichts erkannt.")
            }
        }
    }

    Label {
        objectName: "cwNote"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        text: qsTr("Experimentelle Funktion. Der Decoder sucht den stärksten getasteten Ton nahe der CW-Tonhöhe und folgt ihm. Der Text kann falsch sein, besonders bei schwachen Signalen und unruhiger Handtastung. Umlaute und Betriebszeichen wie SK kennt er nicht. Der graue Text am Ende einer Zeile kann sich noch ändern. Gerechnet wird auf diesem Rechner, nichts geht ins Netz. Die eigene Sendung wird nicht mitgeschrieben.")
    }
}
