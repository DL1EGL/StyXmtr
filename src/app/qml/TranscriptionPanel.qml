// Transcription (experimental): writes down what is received, on this computer.
// Transcription switches the recognition on and opens its window (one window for
// the whole program, textWindow); Save text writes every line into a text file in
// the recording folder. Model and language apply at once, a running recognition
// starts anew with them; Translate applies from the next section on.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: "transcriptionPanel"
    required property var transcriber
    property var textWindow
    readonly property var st: transcriber ? transcriber.state : ({})
    spacing: 6 // like the buttons on the right

    // Values in English as everywhere in the main window (DESIGN.md 7.2).
    readonly property var languages: [
        ["auto", "Auto"], ["de", "German"], ["en", "English"], ["fr", "French"], ["it", "Italian"],
        ["es", "Spanish"], ["nl", "Dutch"], ["pt", "Portuguese"], ["pl", "Polish"], ["cs", "Czech"],
        ["da", "Danish"], ["sv", "Swedish"], ["no", "Norwegian"], ["fi", "Finnish"], ["hu", "Hungarian"],
        ["ro", "Romanian"], ["hr", "Croatian"], ["el", "Greek"], ["ru", "Russian"], ["uk", "Ukrainian"],
        ["tr", "Turkish"]
    ]
    function languageName(code) {
        const hit = languages.find(l => l[0] === code)
        return hit ? hit[1] : String(code).toUpperCase()
    }
    readonly property bool behind: !!st.running && (st.rtf > 1 || st.droppedS > 0)
    readonly property string status: {
        if (st.error)
            return st.error
        if (st.available === false)
            return st.reason || ""
        if (st.loading)
            return qsTr("Modell wird geladen …")
        if (!st.running)
            return qsTr("Aus")
        const parts = [qsTr("läuft")]
        if (st.rtf > 0)
            parts.push(qsTr("%1 × Echtzeit").arg(Theme.num(st.rtf, 2)))
        if (st.language)
            parts.push(qsTr("Sprache: %1").arg(languageName(st.language)))
        if (st.translationNote)
            parts.push(qsTr("Übersetzung: %1").arg(st.translationNote))
        if (st.textFile)
            parts.push(st.textFile)
        if (st.droppedS > 0)
            parts.push(qsTr("%1 s verloren, Model Small rechnet schneller").arg(Theme.num(st.droppedS, 0)))
        else if (st.rtf > 1)
            parts.push(qsTr("kommt nicht nach, Model Small rechnet schneller"))
        return parts.join("  ·  ")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Button {
            objectName: "transcriptionButton"
            implicitWidth: 120
            text: "Transcription"
            // Selected while it runs (DESIGN.md R4); the text stays the same so the
            // button does not change its width.
            highlighted: !!root.st.running
            enabled: !!root.textWindow
            onClicked: root.st.running ? root.textWindow.shut() : root.textWindow.open()
        }
        CtlChoice {
            objectName: "transcriptionModel"
            label: qsTr("Modell")
            labelWidth: -1
            boxWidth: 100
            options: [["small", "Small"], ["turbo", "Turbo"]]
            value: root.transcriber.model
            onChosen: v => root.transcriber.model = v
        }
        CtlChoice {
            objectName: "transcriptionLanguage"
            label: qsTr("Sprache")
            labelWidth: -1
            boxWidth: 120
            options: root.languages
            value: root.transcriber.language
            onChosen: v => root.transcriber.language = v
        }
        CtlChoice {
            objectName: "transcriptionTranslate"
            label: qsTr("Übersetzen")
            labelWidth: -1
            boxWidth: 100
            options: [["off", "Off"], ["de", "German"], ["en", "English"]]
            value: root.transcriber.translate
            onChosen: v => root.transcriber.translate = v
        }
        Item { Layout.fillWidth: true }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Button {
            objectName: "saveTextButton"
            implicitWidth: 120
            text: "Save text"
            highlighted: root.transcriber.saveText
            onClicked: root.transcriber.saveText = !root.transcriber.saveText
        }
        Label {
            objectName: "transcriptionStatus"
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
            color: root.st.error || root.behind ? Theme.warn : Theme.dim
            text: root.status
        }
    }

    Label {
        objectName: "transcriptionNote"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        text: qsTr("Experimentelle Funktion. Der Text kann falsch sein, besonders bei schwachen Signalen und bei Rufzeichen. Gerechnet wird auf diesem Rechner, nichts geht ins Netz. Wer die Sprache fest einstellt, bekommt bei einer anderen Sprache eine heimliche, schlechte Übersetzung, deshalb steht sie ab Werk auf Auto. Die eigene Sendung wird nicht mitgeschrieben. Die Übersetzung ist maschinell und kann den Sinn verfehlen.")
    }
}
