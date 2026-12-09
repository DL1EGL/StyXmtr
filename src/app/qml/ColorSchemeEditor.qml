// The page "Farbschemata" of the settings: own colour schemes for all band
// scope displays (scope_schemes.h). Default and Heat are built in and serve as
// templates. As long as the page holds unsaved changes, every display shows
// them (choice "preview"); the settings window asks before closing (K21).
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: editor
    objectName: "colorSchemeEditor"
    spacing: 8

    // The scheme shown in the choice box: "default", "heat", "spectravue" or "user:<name>".
    property string choice: "default"
    readonly property bool builtin: !isNew && !choice.startsWith("user:")
    // A copy made with "Neu" that is not saved yet.
    property bool isNew: false
    // Name of the own scheme being edited, as it is stored.
    readonly property string original: isNew || builtin ? "" : choice.slice(5)

    property string name: ""
    property string author: ""
    property var colors: []
    property string curve: ""
    property int selectedIndex: 0
    property var saved: ({ name: "", author: "", colors: [], curve: "" })
    readonly property bool dirty: isNew || name !== saved.name || author !== saved.author
                                  || curve !== saved.curve || colors.join() !== saved.colors.join()

    property string message: ""
    property bool messageIsError: false
    property bool confirmDelete: false

    readonly property var choices: ScopeSchemes.builtins
                                   .concat(ScopeSchemes.names.map(n => ({ value: "user:" + n, text: n })))

    // Shows the scheme of a choice as saved; ends the preview.
    function load(wanted) {
        const scheme = ScopeSchemes.schemeOf(wanted)
        isNew = false
        choice = scheme.builtin ? scheme.id : "user:" + scheme.name
        name = scheme.name
        author = scheme.author
        colors = scheme.map
        curve = scheme.curve
        saved = { name: name, author: author, colors: colors.slice(), curve: curve }
        selectedIndex = 0
        confirmDelete = false
        ScopeSchemes.clearPreview()
    }
    function showPreview() {
        if (dirty)
            ScopeSchemes.setPreview(colors, curve)
        else
            ScopeSchemes.clearPreview()
    }
    function freeName(base) {
        const taken = n => ScopeSchemes.builtins.map(b => b.text.toLowerCase())
                               .concat(ScopeSchemes.names.map(t => t.toLowerCase()))
                               .indexOf(n.toLowerCase()) >= 0
        let candidate = base
        for (let i = 2; taken(candidate); ++i)
            candidate = base + " (" + i + ")"
        return candidate
    }
    // "Neu": an unsaved copy of the scheme shown.
    function newCopy() {
        isNew = true
        name = freeName(qsTr("%1 Kopie").arg(name))
        message = ""
        confirmDelete = false
        showPreview()
    }
    function setName(text) { name = text; message = "" }
    function setAuthor(text) { author = text; message = "" }
    function setColor(index, value) {
        const hex = String(value).slice(0, 7).toLowerCase()
        if (index < 0) {
            curve = hex
        } else {
            const next = colors.slice()
            next[index] = hex
            colors = next
        }
        message = ""
        showPreview()
    }
    function mix(a, b) {
        const ca = parseInt(a.slice(1), 16), cb = parseInt(b.slice(1), 16)
        let out = "#"
        for (const shift of [16, 8, 0]) {
            const v = Math.round((((ca >> shift) & 255) + ((cb >> shift) & 255)) / 2)
            out += (v < 16 ? "0" : "") + v.toString(16)
        }
        return out
    }
    // Behind the chosen colour, the colour halfway to the next one.
    function insertColor() {
        if (colors.length >= 16)
            return
        const i = selectedIndex
        const next = colors.slice()
        next.splice(i + 1, 0, mix(colors[i], colors[Math.min(i + 1, colors.length - 1)]))
        colors = next
        selectedIndex = i + 1
        message = ""
        showPreview()
    }
    function removeColor() {
        if (colors.length <= 2)
            return
        const next = colors.slice()
        next.splice(selectedIndex, 1)
        colors = next
        selectedIndex = Math.min(selectedIndex, colors.length - 1)
        message = ""
        showPreview()
    }
    // True when saved; the saved scheme becomes the one of Bandscope > Colors.
    function save() {
        const error = ScopeSchemes.update(original, { name: name, author: author, map: colors, curve: curve })
        if (error !== "") {
            message = error
            messageIsError = true
            return false
        }
        const stored = "user:" + name.trim()
        Theme.store.scopeColors = stored
        load(stored)
        message = qsTr("Gespeichert.")
        messageIsError = false
        return true
    }
    function discard() {
        load(choice)
        message = ""
    }
    function removeScheme() {
        const gone = original
        const error = ScopeSchemes.remove(gone)
        confirmDelete = false
        if (error !== "") {
            message = error
            messageIsError = true
            return
        }
        if (Theme.store.scopeColors === "user:" + gone)
            Theme.store.scopeColors = "default"
        load(Theme.store.scopeColors)
        message = qsTr("„%1“ gelöscht.").arg(gone)
        messageIsError = false
    }
    function importFrom(url) {
        const result = ScopeSchemes.importUrl(url)
        if (result.error !== "") {
            message = result.error
            messageIsError = true
            return
        }
        load("user:" + result.name)
        message = qsTr("„%1“ importiert.").arg(result.name)
        messageIsError = false
    }
    function exportTo(url) {
        const error = ScopeSchemes.exportUrl(original, url)
        message = error !== "" ? error : qsTr("„%1“ exportiert.").arg(original)
        messageIsError = error !== ""
    }

    Component.onCompleted: load(Theme.store.scopeColors)

    // -- Choice of the scheme ------------------------------------------------
    Label { text: qsTr("Schema"); color: Theme.text; font.bold: true }
    HintRow {
        objectName: "schemeChoiceRow"
        hint: qsTr("StyXmtr Default, StyXmtr Heat und Spectravue sind eingebaut und lassen sich nicht ändern. „Neu“ macht eine Kopie des gezeigten Farbschemas, die du bearbeiten kannst. Eigene Farbschemata liegen je als Datei im Ordner %1. „Importieren…“ liest Farbkarten von SDR++ (JSON) und Paletten von WSJT-X und JS8Call (.pal).")
              .arg(ScopeSchemes.folder)
        warning: editor.dirty ? qsTr("Erst speichern oder verwerfen, dann ein anderes Farbschema wählen.") : ""
        RowLayout {
            spacing: 6
            Label { text: qsTr("Farbschema"); color: Theme.dim; Layout.preferredWidth: 128 }
            ComboBox {
                objectName: "schemeChoice"
                // Only shows a scheme; not a setting the window has to ask about.
                readonly property bool appliedByButton: true
                Layout.preferredWidth: 220
                enabled: !editor.dirty
                model: editor.choices
                textRole: "text"
                valueRole: "value"
                currentIndex: Math.max(0, editor.choices.findIndex(c => c.value === editor.choice))
                onActivated: index => {
                    editor.load(editor.choices[index].value)
                    editor.message = ""
                }
            }
        }
        RowLayout {
            spacing: 6
            Button {
                objectName: "schemeNew"
                text: qsTr("Neu")
                enabled: !editor.dirty
                onClicked: editor.newCopy()
            }
            Button {
                objectName: "schemeDelete"
                text: qsTr("Löschen")
                enabled: !editor.dirty && !editor.builtin
                onClicked: editor.confirmDelete = true
            }
            Button {
                objectName: "schemeImport"
                text: qsTr("Importieren…")
                enabled: !editor.dirty
                onClicked: importDialog.open()
            }
            Button {
                objectName: "schemeExport"
                text: qsTr("Exportieren…")
                enabled: !editor.dirty && !editor.builtin
                onClicked: exportDialog.open()
            }
        }
        // Deleting asks on the page itself.
        RowLayout {
            objectName: "schemeDeleteQuestion"
            visible: editor.confirmDelete
            spacing: 6
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.warn
                text: qsTr("„%1“ löschen?").arg(editor.original)
            }
            Button {
                objectName: "schemeDeleteYes"
                text: qsTr("Löschen")
                onClicked: editor.removeScheme()
            }
            Button {
                objectName: "schemeDeleteNo"
                text: qsTr("Abbrechen")
                onClicked: editor.confirmDelete = false
            }
        }
    }

    // -- Editing ---------------------------------------------------------------
    Label {
        text: qsTr("Bearbeiten")
        color: Theme.text; font.bold: true
        topPadding: 8
    }
    HintRow {
        objectName: "schemeEditRow"
        hint: qsTr("Links stehen die Farben für schwache Signale, rechts die für starke. Ein Klick auf ein Farbfeld wählt es und öffnet die Farbauswahl. „Farbe einfügen“ setzt hinter das gewählte Feld die Farbe auf halbem Weg zum nächsten, ein Farbschema hat 2 bis 16 Farben. „Spektrum“ ist die Farbe der Spektrumlinie, die Zeitplots nehmen sie auch. Bis zum Speichern zeigen alle Anzeigen den bearbeiteten Stand.")
        RowLayout {
            spacing: 6
            Label { text: qsTr("Name"); color: Theme.dim; Layout.preferredWidth: 128 }
            TextField {
                objectName: "schemeName"
                readonly property bool appliedByButton: true // applied by "Speichern"
                Layout.preferredWidth: 220
                enabled: !editor.builtin
                maximumLength: 60
                text: editor.name
                onTextEdited: editor.setName(text)
            }
        }
        RowLayout {
            spacing: 6
            Label { text: qsTr("Autor"); color: Theme.dim; Layout.preferredWidth: 128 }
            TextField {
                objectName: "schemeAuthor"
                readonly property bool appliedByButton: true // applied by "Speichern"
                Layout.preferredWidth: 220
                enabled: !editor.builtin
                text: editor.author
                onTextEdited: editor.setAuthor(text)
            }
        }
        GradientBar {
            objectName: "schemeGradient"
            Layout.fillWidth: true
            colors: editor.colors
        }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: editor.colors
                delegate: ColorSwatch {
                    required property int index
                    required property string modelData
                    objectName: "schemeColor" + index
                    value: modelData
                    enabled: !editor.builtin
                    selected: index === editor.selectedIndex && !editor.builtin
                    onClicked: {
                        editor.selectedIndex = index
                        picker.edit(index, modelData)
                    }
                }
            }
        }
        RowLayout {
            spacing: 6
            Button {
                objectName: "schemeInsert"
                text: qsTr("Farbe einfügen")
                enabled: !editor.builtin && editor.colors.length < 16
                onClicked: editor.insertColor()
            }
            Button {
                objectName: "schemeRemove"
                text: qsTr("Farbe entfernen")
                enabled: !editor.builtin && editor.colors.length > 2
                onClicked: editor.removeColor()
            }
        }
        RowLayout {
            spacing: 6
            Label { text: qsTr("Spektrum"); color: Theme.dim; Layout.preferredWidth: 128 }
            ColorSwatch {
                objectName: "schemeCurve"
                value: editor.curve
                enabled: !editor.builtin
                onClicked: picker.edit(-1, editor.curve)
            }
        }
        RowLayout {
            spacing: 6
            Button {
                objectName: "schemeSave"
                text: qsTr("Speichern")
                enabled: editor.dirty
                highlighted: editor.dirty
                onClicked: editor.save()
            }
            Button {
                objectName: "schemeDiscard"
                text: qsTr("Verwerfen")
                enabled: editor.dirty
                onClicked: editor.discard()
            }
        }
        Label {
            objectName: "schemeMessage"
            Layout.fillWidth: true
            visible: editor.message !== ""
            wrapMode: Text.WordWrap
            color: editor.messageIsError ? Theme.warn : Theme.dim
            font.pixelSize: 12
            text: editor.message
        }
    }

    // -- For all schemes: not stored with a scheme, hence at the end ----------
    Label {
        objectName: "allSchemesTitle"
        text: qsTr("Für alle Farbschemata")
        color: Theme.text; font.bold: true
        topPadding: 8
    }
    HintRow {
        objectName: "curveFillRow"
        hint: qsTr("So zeichnet StyXmtr die Fläche unter der Spektrumkurve. Verlauf: in der Farbe der Kurve, am Rauschboden kräftig, zum unteren Rand hin blass. Gleichmäßig: überall gleich kräftig. Nur Linie: keine Fläche, nur die Kurve. Das gilt für das große Bandscope und die Detailansicht, mit jedem Farbschema, und wird nicht mit dem Farbschema gespeichert.")
        RowLayout {
            spacing: 6
            Label { text: qsTr("Fläche unter der Kurve"); color: Theme.dim; Layout.preferredWidth: 128 }
            ComboBox {
                id: curveFillChoice
                objectName: "curveFill"
                Layout.preferredWidth: 220
                readonly property var fills: [
                    { text: qsTr("Verlauf"), value: "gradient" },
                    { text: qsTr("Gleichmäßig"), value: "solid" },
                    { text: qsTr("Nur Linie"), value: "line" }
                ]
                model: fills
                textRole: "text"
                valueRole: "value"
                currentIndex: Math.max(0, fills.findIndex(f => f.value === ScopeSchemes.curveFill))
                onActivated: index => ScopeSchemes.curveFill = fills[index].value
            }
        }
    }

    ColorDialog {
        id: picker
        property int target: 0
        title: target < 0 ? qsTr("Farbe des Spektrums") : qsTr("Farbe %1").arg(target + 1)
        function edit(index, value) {
            target = index
            selectedColor = value
            open()
        }
        onAccepted: editor.setColor(target, selectedColor.toString())
    }
    FileDialog {
        id: importDialog
        title: qsTr("Farbschema importieren")
        nameFilters: [qsTr("Farbschemata (*.json *.pal)"), qsTr("Alle Dateien (*)")]
        onAccepted: editor.importFrom(selectedFile)
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Farbschema exportieren")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Farbschemata (*.json)")]
        onAccepted: editor.exportTo(selectedFile)
    }
}
