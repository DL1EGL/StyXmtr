// The picture of the digital SSTV with its frame, below it the segments received so
// far and one line about the file. In the panel and in the large window (DESIGN.md K26).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    required property var hamdrm
    property int pictureHeight: 120
    readonly property var st: hamdrm ? hamdrm.state : ({})
    readonly property var info: hamdrm ? hamdrm.pictureInfo : ({})
    // The strip belongs to the file on the air, not to an older picture from the list.
    readonly property bool live: !!info.partial || !info.path
    spacing: 6

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        implicitHeight: root.pictureHeight
        color: "transparent"
        border.color: Theme.border
        radius: 4
        PictureView {
            objectName: "hamdrmPicture"
            anchors.fill: parent
            anchors.margins: 4
            image: root.hamdrm.picture
        }
        Label {
            objectName: "hamdrmPictureNote"
            anchors.centerIn: parent
            width: parent.width - 16
            visible: !!root.info.empty
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: root.info.error ? Theme.warn : Theme.dim
            font.pixelSize: 12
            text: root.info.own && root.st.file ? qsTr("Eigene Datei oder Nachricht, kein Bild.")
                : root.info.file ? qsTr("Eine Datei, kein Bild. Folder öffnet ihren Ordner.")
                : root.info.loading ? qsTr("Bild wird geöffnet …")
                : root.info.error === "unsupported" ? qsTr("Dieses Bildformat zeigt StyXmtr nicht an. Die Datei liegt im Ordner.")
                : root.info.error === "tooLarge" ? qsTr("Das Bild ist zu groß zum Anzeigen. Die Datei liegt im Ordner.")
                : root.info.error ? qsTr("Das Bild ist beschädigt.")
                : root.info.partial && root.st.file ? qsTr("Eine Datei kommt an.")
                : root.info.partial ? qsTr("Das Bild erscheint, sobald genug Segmente da sind.")
                : qsTr("Noch nichts empfangen.")
        }
    }
    SegmentStrip {
        objectName: "hamdrmSegments"
        Layout.fillWidth: true
        segments: root.live && root.st.segments ? root.st.segments : ""
    }
    Label {
        objectName: "hamdrmFileNote"
        Layout.fillWidth: true
        elide: Text.ElideMiddle
        color: Theme.dim
        font.pixelSize: 12
        textFormat: Text.PlainText // name and callsign come from the air
        text: {
            if (!root.live)
                return String(root.info.path).split(/[\\/]/).pop()
            if (!root.st.received)
                return ""
            const count = root.st.total > 0 ? qsTr("%1 von %2 Segmenten").arg(root.st.received).arg(root.st.total)
                                            : qsTr("%1 Segmente").arg(root.st.received)
            return [root.info.own ? qsTr("Eigene Sendung") : root.st.callsign, root.st.name, count].filter(part => !!part).join("  ·  ")
        }
    }
}
