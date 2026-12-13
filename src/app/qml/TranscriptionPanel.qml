// Transcription (experimental): writes down what is received, on this computer.
// Transcription switches the recognition on and opens its window (one window for
// the whole program, textWindow); Save text writes every line into a text file in
// the recording folder. Model and language apply at once, a running recognition
// starts anew with them; Translate applies from the next section on.
// A missing model is fetched only after a question in the panel that names size,
// source and folder (Download, Cancel); the progress stays in the panel.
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
    readonly property var models: transcriber ? transcriber.models : ({})
    // "model" or "translate" while the question is open, else empty.
    property string ask: ""
    function mb(bytes) { return Theme.num(bytes / 1e6, 0) }
    // Transcription on: first the model, if it is missing.
    function switchOn() {
        if (root.models.model && root.models.model.bytes > 0 && root.models.folder)
            root.ask = "model"
        else
            root.textWindow.open()
    }
    readonly property string question: {
        const m = ask ? (models[ask] || {}) : {}
        if (ask === "model")
            return qsTr("Für die Transkription mit %1 fehlen noch %2 MB. StyXmtr lädt sie einmal von %3 in den Ordner %4. Danach läuft alles ohne Internet.")
                .arg(transcriber.model === "small" ? "Small" : "Turbo").arg(mb(m.bytes || 0)).arg(m.hosts || "").arg(models.folder || "")
        if (ask === "translate")
            return qsTr("Für die Übersetzung (%1) fehlen noch %2 MB. StyXmtr lädt sie einmal von %3 in den Ordner %4. Danach läuft alles ohne Internet.")
                .arg(transcriber.translate === "de" ? "German" : "English").arg(mb(m.bytes || 0)).arg(m.hosts || "").arg(models.folder || "")
        return ""
    }
    Connections {
        target: root.transcriber
        function onDownloadFinished(ok, what) {
            root.ask = ""
            if (ok && what === "model" && root.textWindow)
                root.textWindow.open()
        }
    }
    spacing: 6 // like the buttons on the right
    // On the Raspberry Pi only the note: too slow there.
    readonly property bool supported: !transcriber || transcriber.supported

    Label {
        objectName: "transcriptionUnsupported"
        visible: !root.supported
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        text: qsTr("Auf dem Raspberry Pi gibt es Transcription nicht. Für die Spracherkennung reicht dort die Rechenleistung nicht: Selbst das kleine Modell kommt kaum mit, und der Pi drosselt sich dabei vor Wärme.")
    }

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
        if (models.error && !models.running)
            return qsTr("Laden fehlgeschlagen: %1").arg(models.error)
        if (st.available === false)
            return st.reason || ""
        if (st.loading)
            return qsTr("Modell wird geladen …")
        // Off says nothing: the Transcription button already shows it (requested by the author, 13 Dec 2026).
        if (!st.running)
            return ""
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
        visible: root.supported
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
            onClicked: root.st.running ? root.textWindow.shut() : root.switchOn()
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
            onChosen: v => {
                root.transcriber.translate = v
                if (v !== "off" && root.models.translate && root.models.translate.bytes > 0 && root.models.folder)
                    root.ask = "translate"
                else if (root.ask === "translate")
                    root.ask = ""
            }
        }
        Item { Layout.fillWidth: true }
    }

    RowLayout {
        visible: root.supported
        Layout.fillWidth: true
        spacing: 12
        Button {
            objectName: "saveTextButton"
            implicitWidth: 120
            text: "Save text"
            highlighted: root.transcriber.saveText
            onClicked: root.transcriber.saveText = !root.transcriber.saveText
        }
        // The own transmission as well, from the downlink (QO-100); lines with "TX".
        // A check box like QTOC-Decode (requested by the author, 13 Dec 2026;
        // before a button that was selected while on).
        CheckBox {
            objectName: "ownTxBox"
            Layout.alignment: Qt.AlignVCenter
            text: "Own TX"
            leftPadding: 0
            checked: root.transcriber.ownTx
            onToggled: root.transcriber.ownTx = checked
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Auch die eigene Sendung mitschreiben, so wie sie vom Satelliten zurückkommt. Nur auf QO-100.")
        }
        Label {
            objectName: "transcriptionStatus"
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
            color: root.st.error || root.behind || (root.models.error && !root.models.running) ? Theme.warn : Theme.dim
            text: root.status
        }
    }

    // The question before a download: size, source, folder.
    RowLayout {
        objectName: "modelQuestion"
        visible: root.ask !== "" && !root.models.running
        Layout.fillWidth: true
        spacing: 12
        Label {
            objectName: "modelQuestionText"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.text
            text: root.question
        }
        Button {
            objectName: "modelDownloadButton"
            implicitWidth: 90
            Layout.alignment: Qt.AlignTop
            text: "Download"
            highlighted: true
            onClicked: root.transcriber.download(root.ask)
        }
        Button {
            objectName: "modelQuestionCancel"
            implicitWidth: 90
            Layout.alignment: Qt.AlignTop
            text: "Cancel"
            onClicked: root.ask = ""
        }
    }

    // While downloading: how far, and Cancel.
    RowLayout {
        objectName: "modelProgressRow"
        visible: !!root.models.running
        Layout.fillWidth: true
        spacing: 12
        ProgressBar {
            objectName: "modelProgress"
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, root.models.totalBytes || 0)
            value: root.models.doneBytes || 0
        }
        Label {
            color: Theme.dim
            text: qsTr("%1 von %2 MB").arg(root.mb(root.models.doneBytes || 0)).arg(root.mb(root.models.totalBytes || 0))
        }
        Button {
            objectName: "modelDownloadCancel"
            implicitWidth: 90
            text: "Cancel"
            onClicked: root.transcriber.cancelDownload()
        }
    }

    Label {
        objectName: "transcriptionNote"
        visible: root.supported
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        text: qsTr("Experimentelle Funktion. Der Text kann falsch sein, besonders bei schwachen Signalen und bei Rufzeichen. Gerechnet wird auf diesem Rechner, nichts geht ins Netz außer dem einmaligen Laden der Modelle. Wer die Sprache fest einstellt, bekommt bei einer anderen Sprache eine heimliche, schlechte Übersetzung, deshalb steht sie ab Werk auf Auto. Die eigene Sendung wird nur mit Own TX mitgeschrieben. Die Übersetzung ist maschinell und kann den Sinn verfehlen.")
    }
}
