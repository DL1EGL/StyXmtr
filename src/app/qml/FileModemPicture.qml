// The picture of a file modem with its frame, below it the segments received so
// far and one line about the file: the large window. The panel shows those two beside
// the picture itself (`bare`) (DESIGN.md K27).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    required property var modem
    required property string prefix // of the object names
    property int pictureHeight: 120
    property bool bare: false // only the picture
    property real sideRoom: 0 // kept free on the right in the frame, for the panel
    readonly property var st: modem ? modem.state : ({})
    readonly property var info: modem ? modem.pictureInfo : ({})
    // The strip belongs to the file on the air, not to an older picture from the list.
    readonly property bool live: !!info.partial || !info.path || (complete && st.path === info.path)
    // With RS a file is complete before its last segment is in.
    readonly property bool complete: !!st.done
    readonly property string segments: !live || !st.segments ? ""
        : complete ? "1".repeat(modem.inBytes ? st.segments.length : Math.max(st.total, st.segments.length)) : st.segments
    // Of the file: from whom, its name and how much of it is there.
    readonly property string source: !live || !st.received ? "" : info.own ? qsTr("Eigene Sendung") : (st.callsign || "")
    readonly property string fileName: !live ? String(info.path).split(/[\\/]/).pop() : st.received ? (st.name || "") : ""
    readonly property string count: !live || !st.received ? ""
        : complete ? qsTr("vollständig")
        : modem.inBytes ? qsTr("%1 von %2 kB").arg(Theme.num(st.received / 1000, 1)).arg(Theme.num(st.total / 1000, 1))
        : st.total > 0 ? qsTr("%1 von %2 Segmenten").arg(st.received).arg(st.total)
        : qsTr("%1 Segmente").arg(st.received)
    spacing: 6

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        implicitHeight: root.pictureHeight
        color: "transparent"
        border.color: Theme.border
        radius: 4
        // The way to the files themselves, StyXmtr opens none of them.
        TapHandler { onDoubleTapped: root.modem.openFolder() }
        PictureView {
            objectName: root.prefix + "Picture"
            anchors.fill: parent
            anchors.margins: 4
            anchors.rightMargin: 4 + root.sideRoom
            image: root.modem.picture
        }
        Label {
            objectName: root.prefix + "PictureNote"
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: -root.sideRoom / 2
            width: parent.width - 16 - root.sideRoom
            visible: !!root.info.empty
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: root.info.error ? Theme.warn : Theme.dim
            font.pixelSize: 12
            text: root.info.own && root.st.file ? qsTr("Eigene Datei oder Nachricht, kein Bild.")
                : root.info.file ? qsTr("Eine Datei, kein Bild. Ein Doppelklick öffnet ihren Ordner.")
                : root.info.loading ? qsTr("Bild wird geöffnet …")
                : root.info.error === "unsupported" ? qsTr("Dieses Bildformat zeigt StyXmtr nicht an. Die Datei liegt im Ordner.")
                : root.info.error === "tooLarge" ? qsTr("Das Bild ist zu groß zum Anzeigen. Die Datei liegt im Ordner.")
                : root.info.error ? qsTr("Das Bild ist beschädigt.")
                : root.info.partial && root.st.file ? qsTr("Eine Datei kommt an.")
                : root.info.partial ? qsTr("Das Bild erscheint, sobald genug Segmente da sind.")
                : !root.st.running ? qsTr("Empfang nicht eingeschaltet.")
                : qsTr("Noch nichts empfangen.")
        }
    }
    SegmentStrip {
        visible: !root.bare
        Layout.fillWidth: true
        segments: root.segments
    }
    // Name and count apart: in a narrow column the name gives way, never the count.
    RowLayout {
        visible: !root.bare
        Layout.fillWidth: true
        spacing: 0
        Label {
            Layout.fillWidth: true
            Layout.maximumWidth: Math.ceil(implicitWidth)
            elide: root.live ? Text.ElideRight : Text.ElideMiddle
            color: Theme.dim
            font.pixelSize: 12
            textFormat: Text.PlainText // name and callsign come from the air
            text: [root.source, root.fileName].filter(part => !!part).join("  ·  ")
        }
        Label {
            color: Theme.dim
            font.pixelSize: 12
            text: root.count ? "  ·  " + root.count : ""
        }
    }
}
