// Recording: Record records the reception, Play transmits the last recording
// or the file chosen with File, like the Voice-Keyer. Below it the I/Q row:
// IQ Record records the spectrum around the centre, IQ Play plays it back
// instead of the Pluto (receive, not transmit).
// Folder, format, sample size and splitting are in the settings under Audio.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: "recordingPanel"
    required property var recorder
    property var iqRecorder
    property var tx
    readonly property var st: recorder ? recorder.state : ({})
    readonly property var iq: iqRecorder ? iqRecorder.state : ({})
    readonly property bool txUsable: !!tx && tx.available
    // On a receiver without Play and File: both are for transmitting.
    property bool receiveOnly: false
    property string receiverName: "" // an RTL-SDR or Airspy instead of a Pluto
    spacing: 6 // like the buttons on the right

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Button {
            id: recordButton
            objectName: "recordButton"
            implicitWidth: 120
            checkable: true
            checked: !!root.st.recording
            enabled: !root.st.saving
            text: root.st.recording ? ("● Record %1").arg(root.st.elapsed || "0:00")
                                    : root.st.saving ? "Saving …" : "● Record"
            palette.buttonText: checked ? Theme.bad : Theme.textSoft
            onClicked: root.recorder.toggleRecord()
        }
        Button {
            objectName: "playButton"
            visible: !root.receiveOnly
            implicitWidth: 120
            checkable: true
            checked: !!root.st.playing
            highlighted: checked
            enabled: (root.txUsable && !!root.st.file) || !!root.st.playing
            text: root.st.playing ? ("▶ Play %1").arg(root.st.left || "0:00") : "▶ Play"
            onClicked: root.recorder.play()
        }
        Button {
            objectName: "fileButton"
            visible: !root.receiveOnly
            implicitWidth: 90
            text: "File …"
            enabled: !root.st.playing
            onClicked: fileDialog.open()
        }
        Label {
            objectName: "recordingNote"
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
            color: Theme.dim
            font.pixelSize: 12
            text: root.st.note ? root.st.note
                : root.st.recording ? qsTr("Nimmt den Empfang auf: %1").arg(root.st.target)
                : root.receiveOnly ? qsTr("Record nimmt den Empfang auf, ein zweiter Klick beendet.")
                : root.st.file ? qsTr("Play sendet %1").arg(root.st.file)
                : qsTr("Record nimmt den Empfang auf, ein zweiter Klick beendet. Play sendet die letzte Aufnahme, File wählt eine andere.")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        visible: !!root.iqRecorder
        Button {
            objectName: "iqRecordButton"
            implicitWidth: 120
            checkable: true
            checked: !!root.iq.recording
            enabled: !!root.iq.available && !root.iq.playing
            text: root.iq.recording ? ("● IQ Record %1").arg(root.iq.elapsed || "0:00") : "● IQ Record"
            palette.buttonText: checked ? Theme.bad : Theme.textSoft
            onClicked: root.iqRecorder.toggleRecord()
        }
        Button {
            objectName: "iqPlayButton"
            implicitWidth: 120
            checkable: true
            checked: !!root.iq.playing
            highlighted: checked
            enabled: !!root.iq.available && !root.iq.recording && (!!root.iq.target || !!root.iq.playing)
            text: root.iq.playing ? ("▶ IQ Play %1").arg(root.iq.left || "0:00") : "▶ IQ Play"
            onClicked: root.iqRecorder.play()
        }
        Button {
            objectName: "iqFileButton"
            implicitWidth: 90
            text: "IQ File …"
            enabled: !!root.iq.available && !root.iq.playing && !root.iq.recording
            onClicked: iqFileDialog.open()
        }
        Label {
            objectName: "iqNote"
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
            color: Theme.dim
            font.pixelSize: 12
            text: root.iq.recording
                ? (root.iq.dropped > 0 ? qsTr("%1, %2 Teil(e), %3 Blöcke verloren (Platte zu langsam)").arg(root.iq.size).arg(root.iq.parts).arg(root.iq.dropped)
                                       : qsTr("%1, %2 Teil(e): %3").arg(root.iq.size).arg(root.iq.parts).arg(root.iq.file))
                : root.iq.playing ? (root.receiverName ? qsTr("Spielt %1 statt des Empfängers") : root.receiveOnly ? qsTr("Spielt %1 statt des Pluto") : qsTr("Spielt %1 statt des Pluto, Senden gesperrt")).arg(root.iq.file)
                : root.iq.note ? root.iq.note
                : root.iq.target ? qsTr("IQ Play spielt %1").arg(root.iq.target)
                : root.receiverName ? qsTr("IQ Record nimmt das Spektrum um die Mitte auf, IQ Play spielt es statt des Empfängers (%1) ab.").arg(root.receiverName)
                : qsTr("IQ Record nimmt das Spektrum um die Mitte auf, IQ Play spielt es statt des Pluto ab.")
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Aufnahme zum Senden wählen")
        nameFilters: [qsTr("Aufnahmen (*.wav *.mp3)")]
        currentFolder: root.recorder ? root.recorder.folderUrl : ""
        onAccepted: root.recorder.choose(selectedFile)
    }
    FileDialog {
        id: iqFileDialog
        title: qsTr("I/Q-Aufnahme zum Abspielen wählen")
        nameFilters: [qsTr("I/Q-Aufnahmen (*.wav)")]
        currentFolder: root.recorder ? root.recorder.folderUrl : ""
        onAccepted: root.iqRecorder.choose(selectedFile)
    }
}
