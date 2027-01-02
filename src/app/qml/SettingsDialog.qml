// The program settings: display, audio, Radio, IO control, interfaces,
// MIDI, console, CW key, colour schemes, registration, "About" and error report. The configuration
// file belongs to whoever created it and stays untouched: LNB and calibration
// from Radio are kept in the StyXmtr settings and take effect when
// connecting.
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import StyxMTR

// A separate window like a small main window: window title, a button bar like
// the area buttons on top, below it a line and a heading like an area, the same
// margins as in the main window, but without a status bar. On the left 8 to the
// button bar and 16 to the content, on the right the scroll bar (20) always kept
// free and 16 to the content, as with the sidebar.
ApplicationWindow {
    id: dialog
    objectName: "settingsDialog"
    required property var radio
    // A receiver: without the settings that only serve transmitting (DESIGN.md 4.11).
    readonly property bool receiveOnly: radio.receiveOnly
    readonly property bool usbReceiver: !!radio.activeRadio.usb_receiver // RTL-SDR or Airspy instead of a Pluto
    readonly property bool web: !!radio.activeRadio.web // a receiver on the Internet
    readonly property bool airspy: radio.activeRadio.prefix === "airspyhf:"
    title: "StyXmtr · " + qsTr("Einstellungen")
    flags: Qt.Dialog
    modality: Qt.ApplicationModal
    width: 760
    height: 600
    minimumWidth: 560
    minimumHeight: 400
    visible: false
    color: Theme.window

    palette.window: Theme.window
    palette.windowText: Theme.text
    palette.base: Theme.field
    palette.alternateBase: Theme.pane
    palette.text: Theme.text
    palette.button: Theme.button
    palette.buttonText: Theme.text
    palette.highlight: Theme.highlight
    palette.highlightedText: Theme.highlightText
    palette.mid: Theme.border
    palette.dark: Theme.shadow
    palette.light: Theme.light
    palette.placeholderText: Theme.placeholder

    readonly property var reg: radio.registration || ({})
    // The names of the groups of the columns, for the places (Darstellung) and the
    // columns of the area User-Btn (page User).
    readonly property var groupNames: ({
        instruments: qsTr("Instrumente"), instrumentsRx: qsTr("Instrumente RX"),
        instrumentsTx: qsTr("Instrumente TX"), instrumentsStatus: qsTr("Instrumente Status"),
        bandMode: "Band/Mode", receive: qsTr("Empfang"),
        vfo: "VFO", audio: "Audio", transmit: "Transmit", gpo: "GPO",
        panelRow1: qsTr("Panel-Reihe 1"), panelRow2: qsTr("Panel-Reihe 2"),
        clockLocal: "Clock Local", clockUtc: "Clock UTC",
        callsign: qsTr("Rufzeichen"), memoryRx: qsTr("Memory-Receiver")
    })
    // A choice of the area User-Btn: a group, or a single memory receiver
    // ("memoryRx3" → "Memory-Receiver MR3").
    function userChoiceName(key) {
        const single = /^memoryRx([1-8])$/.exec(key)
        return single ? qsTr("Memory-Receiver %1").arg("MR" + single[1]) : groupNames[key]
    }
    // The two support pages (page Registrierung), fixed here so that no other page can open.
    readonly property var supportUrls: ({
        kofi: "https://ko-fi.com/dl1egl",
        paypal: "https://www.paypal.com/donate/?hosted_button_id=3CPP6CJSENUTG"
    })
    readonly property var share: radio.share || ({})
    readonly property var cat: radio.rigctld || ({})
    readonly property var tci: radio.tci || ({})

    // Size and position for the next opening, as with the main window (6.7).
    Settings {
        id: windowStore
        category: "ui/settingsWindow"
        property int width: 0
        property int height: 0
        property int x: -100000
        property int y: -100000
    }
    property bool geometryReady: false
    function placeWindow() {
        if (windowStore.width >= minimumWidth && windowStore.height >= minimumHeight) {
            width = windowStore.width
            height = windowStore.height
        }
        const free = Qt.rect(Screen.virtualX, Screen.virtualY, Screen.desktopAvailableWidth, Screen.desktopAvailableHeight)
        if (windowStore.x >= free.x - 50 && windowStore.y >= free.y && windowStore.x < free.x + free.width - 100
                && windowStore.y < free.y + free.height - 100) {
            x = windowStore.x
            y = windowStore.y
        } else if (transientParent) { // the first time above the main window
            x = transientParent.x + (transientParent.width - width) / 2
            y = transientParent.y + (transientParent.height - height) / 2
        }
        geometryReady = true
    }
    function rememberGeometry() {
        if (!geometryReady || !visible || visibility !== Window.Windowed)
            return
        windowStore.width = width
        windowStore.height = height
        windowStore.x = x
        windowStore.y = y
    }
    onWidthChanged: rememberGeometry()
    onHeightChanged: rememberGeometry()
    onXChanged: rememberGeometry()
    onYChanged: rememberGeometry()

    function open() {
        if (!geometryReady)
            placeWindow()
        show()
        requestActivate()
    }

    Shortcut {
        sequence: "Esc"
        enabled: !closeQuestion.visible && !reporterNote.visible
        onActivated: dialog.close()
    }

    // Pending input on close: a field only applies its value with Enter or on a
    // focus change (editingFinished, for the editable choice box accepted).
    // Closing via the window title or Esc triggers neither: the input was lost
    // and yet still stood in the field the next time the window was opened.
    // Applies to every field that has the focus; excluded are fields applied by
    // a button of their own (appliedByButton: Connect, Save, Key).
    QtObject {
        id: pendingEdit
        property Item field: null
        property string startText: ""
        property bool edited: false
    }
    readonly property bool hasPendingEdit: pendingEdit.field !== null && pendingEdit.edited
                                           && pendingEdit.field.text !== pendingEdit.startText
                                           && pendingEdit.field.acceptableInput !== false
    onActiveFocusItemChanged: {
        const item = activeFocusItem
        const editable = !!item && typeof item.textEdited === "function" && typeof item.editingFinished === "function"
                         && !item.readOnly && item.appliedByButton !== true
        pendingEdit.field = editable ? item : null
        pendingEdit.startText = editable ? item.text : ""
        pendingEdit.edited = false
    }
    Connections {
        target: pendingEdit.field
        function onTextEdited() { pendingEdit.edited = true }
        function onEditingFinished() {
            pendingEdit.edited = false
            pendingEdit.startText = pendingEdit.field.text
            closeQuestion.done() // Enter in the field during the prompt means Apply
        }
    }

    // Check boxes and choices take effect immediately. On close the window still
    // asks if one of them was changed since opening; Discard restores the state
    // from when it was opened. Applies to every check box and every choice in the
    // window; excluded are choices that only a button next to them applies
    // (appliedByButton: templates, function).
    QtObject {
        id: controlChanges
        property var watched: []            // check boxes and choices already connected
        property var startIndex: new Map()  // choice -> index at opening
        property var changes: []            // { item, check, before }
        property bool reverting: false
    }
    // Index of a value in a list of { value, text } for a combo box, at least 0.
    // Not ComboBox.indexOfValue(): it is evaluated while the box is built, before
    // the model is set, returns -1 and the binding never runs again, so after a
    // restart the box showed its first entry instead of the stored one (reported
    // by the author, 12 Dec 2026). Reading `model` here makes it run again.
    function indexIn(list, v) {
        return Math.max(0, (list || []).findIndex(o => o.value === v))
    }
    function isCheck(item) {
        return item.tristate !== undefined && item.checkState !== undefined
               && typeof item.toggled === "function" && item.autoExclusive === false
    }
    function isChoice(item) {
        return typeof item.activated === "function" && item.textRole !== undefined
               && item.currentIndex !== undefined && item.popup !== undefined
    }
    function noteChange(item, check) {
        if (controlChanges.reverting || controlChanges.changes.some(c => c.item === item))
            return
        const before = check ? !item.checked : controlChanges.startIndex.get(item)
        if (before !== undefined)
            controlChanges.changes.push({ item: item, check: check, before: before })
    }
    function trackControls() {
        controlChanges.startIndex = new Map()
        controlChanges.changes = []
        watchControls()
    }
    // Also for controls built while the window is open (the table of the USB relays):
    // those already watched keep the state from when it was opened.
    function watchControls() {
        const walk = parentItem => {
            for (const item of parentItem.children) {
                const check = isCheck(item)
                if (item.appliedByButton !== true && (check || isChoice(item))) {
                    if (!check && !controlChanges.startIndex.has(item))
                        controlChanges.startIndex.set(item, item.currentIndex)
                    if (controlChanges.watched.indexOf(item) < 0) {
                        controlChanges.watched.push(item)
                        if (check)
                            item.toggled.connect(() => dialog.noteChange(item, true))
                        else
                            item.activated.connect(() => dialog.noteChange(item, false))
                    }
                }
                walk(item)
            }
        }
        walk(dialog.contentItem)
    }
    function changedControls() {
        return controlChanges.changes.filter(c => {
            // undefined: the control is gone (a row of the special frequencies, built
            // anew when a row is added or removed).
            const now = c.check ? c.item.checked : c.item.currentIndex
            return now !== undefined && now !== c.before
        })
    }
    // Reset like a click: the value is held briefly (Binding), the signal
    // applies it, after that the control's own binding applies again.
    Component {
        id: holdComponent
        Binding { restoreMode: Binding.RestoreBinding }
    }
    function revertControls() {
        controlChanges.reverting = true
        for (const c of changedControls().reverse()) {
            const hold = holdComponent.createObject(dialog, {
                target: c.item, property: c.check ? "checked" : "currentIndex", value: c.before })
            if (c.check)
                c.item.toggled()
            else
                c.item.activated(c.before)
            hold.when = false
            hold.destroy()
        }
        controlChanges.reverting = false
        controlChanges.changes = []
    }
    onVisibleChanged: {
        if (visible)
            trackControls()
        else if (reporterAfterClose)
            reporterWindowWanted()
        reporterAfterClose = false
        // The page "Farbschemata" starts with the scheme of Bandscope > Colors and
        // leaves no preview behind.
        schemeEditor.load(Theme.store.scopeColors)
    }

    onClosing: close => {
        const changed = changedControls()
        if (hasPendingEdit || changed.length > 0 || schemeEditor.dirty) {
            close.accepted = false
            closeQuestion.changed = changed
            closeQuestion.open()
        } else {
            controlChanges.changes = []
        }
    }

    // The confirmation prompt, built like the start window. It does not take the
    // focus from the field, its buttons do not either: the focus change would
    // already apply the input. Apply acts like Enter in the field and keeps changed
    // check boxes and choices. Discard restores the text and the check boxes and
    // choices from before. Cancel and Esc leave the window open.
    Popup {
        id: closeQuestion
        objectName: "settingsCloseQuestion"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 520
        modal: true
        focus: false
        closePolicy: Popup.NoAutoClose
        // Like a small window inside the window (requested by the author, 8 Dec 2026):
        // title bar and a 2 px frame in the accent color, so that it cannot be missed.
        // Not a window of its own: that would take the focus from the field and so
        // already apply the input.
        padding: 0
        background: Rectangle { color: Theme.popup; border.color: Theme.highlight; border.width: 2; radius: 6 }
        property var changed: []
        readonly property string question: {
            const parts = []
            if (dialog.hasPendingEdit)
                parts.push(qsTr("Die Eingabe „%1“ ist noch nicht übernommen.").arg(pendingEdit.field.text))
            const names = changed.map(c => c.check ? c.item.text : c.item.displayText).filter(n => n !== "")
            if (names.length > 0)
                parts.push(qsTr("Geändert: %1.").arg(names.map(n => "„" + n + "“").join(", ")))
            if (schemeEditor.dirty)
                parts.push(qsTr("„%1“ ist noch nicht gespeichert.").arg(schemeEditor.name))
            parts.push(qsTr("Übernehmen behält die Änderungen, Verwerfen setzt zurück."))
            return parts.join(" ")
        }
        function done() {
            if (!visible)
                return
            controlChanges.changes = []
            close()
            dialog.close()
        }
        function finish(apply) {
            // An unsaved colour scheme: if saving fails, the window stays open on
            // the page, which shows the error.
            if (apply && schemeEditor.dirty && !schemeEditor.save()) {
                close()
                tabs.currentIndex = tabs.schemesIndex
                return
            }
            if (!apply && schemeEditor.dirty)
                schemeEditor.discard()
            const field = pendingEdit.field
            if (field && apply) { // in the same order as for Enter
                field.accepted()
                field.editingFinished()
            } else if (field) {
                field.text = pendingEdit.startText
            }
            if (!apply)
                dialog.revertControls()
            pendingEdit.edited = false
            done()
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                objectName: "settingsCloseTitleBar"
                Layout.fillWidth: true
                Layout.margins: 2 // inside the frame
                Layout.bottomMargin: 0
                implicitHeight: 28
                color: Theme.shadow
                topLeftRadius: 4
                topRightRadius: 4
                Label {
                    objectName: "settingsCloseTitle"
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    font.bold: true
                    text: qsTr("Einstellungen schließen?")
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 12
                spacing: 10
                // Esc means Cancel. In here, because the modal popup blocks shortcuts
                // outside it.
                Shortcut {
                    sequence: "Esc"
                    enabled: closeQuestion.visible
                    onActivated: { dialog.reporterAfterClose = false; closeQuestion.close() }
                }
                Label {
                    objectName: "settingsCloseText"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.text
                    text: closeQuestion.question
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Item { Layout.fillWidth: true }
                    Button {
                        objectName: "settingsCloseApply"
                        text: qsTr("Übernehmen")
                        highlighted: true
                        focusPolicy: Qt.NoFocus
                        onClicked: closeQuestion.finish(true)
                    }
                    Button {
                        objectName: "settingsCloseDiscard"
                        text: qsTr("Verwerfen")
                        focusPolicy: Qt.NoFocus
                        onClicked: closeQuestion.finish(false)
                    }
                    Button {
                        objectName: "settingsCloseCancel"
                        text: qsTr("Abbrechen")
                        focusPolicy: Qt.NoFocus
                        onClicked: { dialog.reporterAfterClose = false; closeQuestion.close() }
                    }
                }
            }
        }
    }

    // A standard layout is fixed. A click on one of the controls it locks (pages
    // Darstellung and User-Btn) opens this note, built like the confirmation on
    // closing; "Kopie anlegen" leads to the name field under "Layout" (requested
    // by the author).
    function lockedAt(root, x, y) {
        let item = root
        let p = Qt.point(x, y)
        for (;;) {
            const child = item.childAt(p.x, p.y)
            if (!child)
                break
            p = item.mapToItem(child, p.x, p.y)
            item = child
        }
        // The outermost disabled item is the control itself; "Speichern" is only
        // disabled for want of a name.
        let control = null
        for (let it = item; it && it !== root; it = it.parent) {
            if (!it.enabled)
                control = it
        }
        return control !== null && control.objectName !== "layoutSave"
    }
    function startLayoutCopy() {
        layoutLockNote.close()
        tabs.currentIndex = 0
        Qt.callLater(() => {
            const flick = appearancePage.contentItem
            const y = layoutNameField.mapToItem(flick.contentItem, 0, 0).y
            flick.contentY = Math.max(0, Math.min(y - 60, flick.contentHeight - flick.height))
            layoutNameField.forceActiveFocus()
        })
    }
    // In the pages Darstellung and User-Btn: a tap that no enabled control takes
    // reaches this handler; on a locked control it opens the note.
    component LayoutLockTap: TapHandler {
        enabled: Theme.layoutLocked
        onTapped: point => {
            if (dialog.lockedAt(target, point.position.x, point.position.y))
                layoutLockNote.open()
        }
    }
    Popup {
        id: layoutLockNote
        objectName: "layoutLockNote"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 520
        modal: true
        closePolicy: Popup.CloseOnEscape
        padding: 0
        background: Rectangle { color: Theme.popup; border.color: Theme.highlight; border.width: 2; radius: 6 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                Layout.fillWidth: true
                Layout.margins: 2 // inside the frame
                Layout.bottomMargin: 0
                implicitHeight: 28
                color: Theme.shadow
                topLeftRadius: 4
                topRightRadius: 4
                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    font.bold: true
                    text: qsTr("Standard-Layout")
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 12
                spacing: 10
                Label {
                    objectName: "layoutLockText"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.text
                    text: qsTr("„%1“ ist ein Standard-Layout und lässt sich nicht ändern. Legen Sie zuerst eine eigene Kopie an: unter „Layout“ einen Namen eintippen und „Speichern“ klicken. Die Kopie können Sie dann nach Belieben anpassen.").arg(Theme.currentLayoutName)
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Item { Layout.fillWidth: true }
                    Button {
                        objectName: "layoutLockCopy"
                        text: qsTr("Kopie anlegen")
                        highlighted: true
                        onClicked: dialog.startLayoutCopy()
                    }
                    Button {
                        objectName: "layoutLockCancel"
                        text: qsTr("Abbrechen")
                        onClicked: layoutLockNote.close()
                    }
                }
            }
        }
    }

    // Before the first report: what becomes public. Built like the confirmation on closing.
    Popup {
        id: reporterNote
        objectName: "reporterNote"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 520
        modal: true
        closePolicy: Popup.CloseOnEscape
        padding: 0
        background: Rectangle { color: Theme.popup; border.color: Theme.highlight; border.width: 2; radius: 6 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                Layout.fillWidth: true
                Layout.margins: 2 // inside the frame
                Layout.bottomMargin: 0
                implicitHeight: 28
                color: Theme.shadow
                topLeftRadius: 4
                topRightRadius: 4
                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    font.bold: true
                    text: qsTr("Empfangsfrequenz veröffentlichen?")
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 12
                spacing: 10
                Label {
                    objectName: "reporterNoteText"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.text
                    text: qsTr("StyXmtr veröffentlicht dann Ihr Rufzeichen %1, Ihre Empfangsfrequenz und den Modus im Internet. Jeder kann sehen, wann Sie auf QO-100 hören. Der Eintrag verschwindet, wenn Sie die Funktion ausschalten, das Radio trennen oder StyXmtr beenden, ohne Internetverbindung spätestens nach 60 Minuten.").arg(dialog.radio.txCallsign)
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Item { Layout.fillWidth: true }
                    Button {
                        objectName: "reporterNoteAccept"
                        text: qsTr("Einschalten")
                        highlighted: true
                        onClicked: {
                            dialog.radio.reporter.noticed = true
                            dialog.radio.reporter.enabled = true
                            reporterNote.close()
                        }
                    }
                    Button {
                        objectName: "reporterNoteCancel"
                        text: qsTr("Abbrechen")
                        onClicked: reporterNote.close()
                    }
                }
            }
        }
    }

    // Every page scrolls, with the same bar as the main window: twice as wide
    // as the style's default, at the window edge, its space always kept free,
    // visible as soon as the page does not fit.
    // Fixed level of the data path in dB, field as under "Pegel ohne Bake"
    // (level without beacon). Replaces AF and the AF set's fader.
    // Sound card of a data path: as speaker or microphone, none, or one of the computer.
    component DataDeviceBox: ComboBox {
        id: deviceBox
        property var radio
        property string prop
        property string asBefore
        property var devices: []
        readonly property string chosen: radio[prop]
        Layout.preferredWidth: 360 // device names fit, the field does not fill the page
        // A chosen card that is not plugged in stays in the list.
        model: [asBefore, qsTr("kein Kabel")].concat(devices,
            chosen !== "" && chosen !== radio.noDevice && devices.indexOf(chosen) < 0 ? [chosen] : [])
        currentIndex: chosen === "" ? 0 : chosen === radio.noDevice ? 1 : model.indexOf(chosen, 2)
        onActivated: radio[prop] = currentIndex === 0 ? "" : currentIndex === 1 ? radio.noDevice : currentText
    }

    component DataLevelRow: RowLayout {
        id: levelRow
        property var radio
        property string prop
        property string fieldName
        property string label: qsTr("Pegel")
        spacing: 8
        opacity: enabled ? 1.0 : 0.55 // no cable: without effect
        Label { text: levelRow.label; color: Theme.dim }
        TextField {
            objectName: levelRow.fieldName
            implicitWidth: 120
            horizontalAlignment: Text.AlignRight
            text: Theme.num(levelRow.radio[levelRow.prop], 1)
            validator: RegularExpressionValidator { regularExpression: /^[-+]?\d{1,2}([.,]\d)?$/ }
            onEditingFinished: {
                const raw = text.trim().replace(",", ".")
                if (raw !== "")
                    levelRow.radio[levelRow.prop] = Number(raw)
                text = Qt.binding(() => Theme.num(levelRow.radio[levelRow.prop], 1))
            }
        }
        Label { text: "dB"; color: Theme.dim }
    }

    component SettingsPage: ScrollView {
        id: settingsPage
        clip: true
        contentWidth: availableWidth
        leftPadding: 16
        rightPadding: 16 + pageBar.width
        bottomPadding: 8
        ScrollBar.vertical: ScrollBar {
            id: pageBar
            parent: settingsPage
            x: settingsPage.width - width
            y: settingsPage.topPadding
            height: settingsPage.availableHeight
            active: settingsPage.ScrollBar.horizontal.active
            policy: size < 1.0 ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            Component.onCompleted: implicitWidth = 2 * implicitWidth
        }
    }

    // From the footer: straight to Radio with the connection on top.
    // The settings are modal: the list of the StyXmtr-Reporter opens once they are closed.
    signal reporterWindowWanted()
    property bool reporterAfterClose: false
    function openTrx() {
        tabs.currentIndex = 2
        open()
    }

    // From the "Neue Version" (new version) hint in the footer.
    function openAbout() {
        tabs.currentIndex = tabs.aboutIndex
        open()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // The pages as a button bar like the area buttons in the main window
        // (buttons 120 wide, spacing 6), selection like AF set (component K2).
        Flow {
            id: tabs
            objectName: "settingsTabs"
            property int currentIndex: 0
            readonly property var pages: [
                { key: "", text: qsTr("Darstellung") },
                { key: "", text: qsTr("Audio") },
                { key: "trxTab", text: qsTr("Radio") },
                { key: "pttTab", text: qsTr("IO-Steuerung") }, // "PTT-Steuerung" until 26 Dec 2026,
                { key: "", text: qsTr("Schnittstellen") },
                { key: "midiTab", text: qsTr("MIDI") },
                { key: "consoleTab", text: qsTr("Konsole") },
                { key: "", text: qsTr("Registrierung") },
                { key: "", text: qsTr("Über") },
                { key: "", text: qsTr("Fehlerbericht") },
                { key: "cwTab", text: qsTr("CW-Taste") },
                { key: "colorSchemesTab", text: qsTr("Farbschemata") },
                { key: "userTab", text: "User-Btn" }, // before "User" (until 18 Dec 2026)
                { key: "specialFrequenciesTab", text: qsTr("Frequenzlabels") },
                { key: "reporterTab", text: "StyXmtr-Reporter" }
            ]
            // Alphabetical in the selected language; "Registrierung" and "Über" at the
            // bottom right, "Fehlerbericht" to their left.
            // currentIndex = number in pages and in the StackLayout.
            readonly property int registrationIndex: 7
            readonly property int aboutIndex: 8
            readonly property int reportIndex: 9
            readonly property int schemesIndex: 11
            readonly property var sorted: {
                Translations.language
                return pages.map((page, i) => ({ key: page.key, text: page.text, page: i }))
                            .filter(entry => entry.page !== aboutIndex && entry.page !== registrationIndex
                                             && entry.page !== reportIndex
                                             && !(dialog.receiveOnly && entry.key === "cwTab"))
                            .sort((a, b) => a.text.localeCompare(b.text, Theme.locale.name))
            }
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 20
            Layout.topMargin: 8
            Layout.bottomMargin: 2
            spacing: 6
            Repeater {
                model: tabs.sorted
                delegate: Button {
                    required property var modelData
                    objectName: modelData.key
                    width: 120
                    text: modelData.text
                    font.pixelSize: 12
                    checked: tabs.currentIndex === modelData.page
                    highlighted: checked
                    onClicked: tabs.currentIndex = modelData.page
                }
            }
        }

        // Line and heading like an area in the main window (component K13, title only).
        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 20
            Layout.topMargin: 6
            implicitHeight: 1
            color: Theme.border
        }
        Label {
            id: pageTitle
            objectName: "settingsTitle"
            Layout.leftMargin: 16
            Layout.topMargin: 4
            Layout.bottomMargin: pageTitle.implicitHeight
            text: tabs.pages[tabs.currentIndex].text
            font.bold: true
            font.pixelSize: 13
            color: Theme.text
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            // -- Display --------------------------------------------------------
            SettingsPage {
                id: appearancePage
                objectName: "appearancePage"
                ColumnLayout {
                    id: appearanceColumn
                    LayoutLockTap {}
                    width: appearancePage.availableWidth
                    spacing: 8
                    // Sprache first, then Farbdesign (requested by the author, 12 Dec 2026).
                    Label { text: qsTr("Sprache"); color: Theme.text }
                    ComboBox {
                        objectName: "languageBox"
                        implicitWidth: 200 // as wide as Pegelanzeigen
                        // The languages in their own spelling - someone who cannot read the
                        // UI still finds their own language this way.
                        model: [
                            { value: "system", text: qsTr("Wie das System") },
                            { value: "de", text: "Deutsch" }, { value: "en", text: "English" },
                            { value: "es", text: "Español" }, { value: "fr", text: "Français" },
                            { value: "it", text: "Italiano" }, { value: "pt", text: "Português" }
                        ]
                        textRole: "text"
                        valueRole: "value"
                        currentIndex: Math.max(0, Translations.languages.indexOf(Translations.language))
                        onActivated: Translations.language = currentValue
                    }
                    HintRow {
                        hint: qsTr("Wasserfall bleibt dunkel (auch im hellen Design).")
                        Label { text: qsTr("Farbdesign"); color: Theme.text }
                        ComboBox {
                            objectName: "themeBox"
                            implicitWidth: 200
                            textRole: "text"
                            valueRole: "value"
                            model: [
                                { value: "dunkel", text: qsTr("Dunkel") },
                                { value: "hell", text: qsTr("Hell") },
                                { value: "system", text: qsTr("Wie das System") }
                            ]
                            currentIndex: dialog.indexIn(model, Theme.choice)
                            onActivated: Theme.choice = currentValue
                        }
                    }
                    Label { text: qsTr("Bandscope"); color: Theme.text; font.bold: true; topPadding: 8; objectName: "bandscopeHeading" }
                    Label { text: qsTr("Zeilen für DX-Spots"); color: Theme.dim }
                    ComboBox {
                        objectName: "spotRowsBox"
                        enabled: !Theme.layoutLocked
                        implicitWidth: 120
                        model: [1, 2, 3, 4, 5]
                        currentIndex: Math.max(0, model.indexOf(Theme.store.spotRows))
                        onActivated: Theme.store.spotRows = currentValue
                    }
                    Label { text: qsTr("Höhe des Bandscope"); color: Theme.dim }
                    RowLayout {
                        spacing: 8
                        Slider {
                            id: scopeHeightSlider
                            objectName: "scopeHeightSlider"
                            // A click gives the focus, for the arrow keys (macOS: Tab only otherwise).
                            focusPolicy: Qt.StrongFocus
                            enabled: !Theme.layoutLocked
                            Layout.preferredWidth: 200 // as wide as the combo boxes of the page
                            from: 200; to: 900; stepSize: 10
                            snapMode: Slider.SnapAlways
                            onMoved: Theme.store.scopeHeight = Math.round(value)
                            // Mouse wheel as with the controls under Gerät bedienen:
                            // one notch one step, with Shift ten.
                            StepWheel {
                                onSteps: function (count, modifiers) {
                                    if (Theme.layoutLocked)
                                        return
                                    const s = scopeHeightSlider
                                    const steps = (modifiers & Qt.ShiftModifier) ? 10 : 1
                                    Theme.store.scopeHeight = Math.max(s.from, Math.min(s.to,
                                        Math.round(s.value + count * steps * s.stepSize)))
                                }
                            }
                        }
                        Binding {
                            target: scopeHeightSlider
                            property: "value"
                            value: Theme.store.scopeHeight
                            when: !scopeHeightSlider.pressed
                            restoreMode: Binding.RestoreNone
                        }
                        Label { text: Theme.store.scopeHeight + " px"; color: Theme.text }
                    }
                    Label { text: qsTr("Frequenz am Mauszeiger"); color: Theme.dim }
                    // Off, or the step a click in the large band scope snaps to.
                    ComboBox {
                        objectName: "pointerStepBox"
                        enabled: !Theme.layoutLocked
                        implicitWidth: 200
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            { text: qsTr("Aus"), value: 0 },
                            { text: qsTr("Ein, 1 Hz genau"), value: 1 },
                            { text: qsTr("Ein, 10 Hz genau"), value: 10 },
                            { text: qsTr("Ein, 100 Hz genau"), value: 100 },
                            { text: qsTr("Ein, 1 kHz genau"), value: 1000 },
                            { text: qsTr("Ein, 10 kHz genau"), value: 10000 },
                            { text: qsTr("Ein, 100 kHz genau"), value: 100000 }
                        ]
                        currentIndex: dialog.indexIn(model, Theme.store.pointerStep)
                        onActivated: Theme.store.pointerStep = currentValue
                    }
                    // Status area above the large frequency display (requested by the
                    // author, 21 Dec 2026): off, „Status“ (a list) or „Interaktiv“ (tiles;
                    // names since 22 Dec 2026, before „Als Liste“ and „Als Kacheln“). Part
                    // of the layout, locked in the standard layouts like the boxes above.
                    Label { text: qsTr("Statusbereich"); color: Theme.dim }
                    ComboBox {
                        objectName: "statusLineBox"
                        enabled: !Theme.layoutLocked
                        implicitWidth: 200
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            { text: qsTr("Aus"), value: "off" },
                            { text: qsTr("Status"), value: "list" },
                            { text: qsTr("Interaktiv"), value: "tiles" }
                        ]
                        currentIndex: dialog.indexIn(model, Theme.store.statusLine)
                        onActivated: index => Theme.store.statusLine = model[index].value
                    }
                    // The fine tuning view under a heading of its own (requested by the
                    // author, 20 Dec 2026): shown while tuning with 100 Hz or less (19 Dec
                    // 2026, on by default), below it ref. level, range and split. Not
                    // part of a layout, so never locked, like language and colour design.
                    Label { text: qsTr("Feinansicht"); color: Theme.text; font.bold: true; topPadding: 8; objectName: "fineTuneHeading" }
                    CheckBox {
                        objectName: "fineTuneShownBox"
                        text: qsTr("Beim Abstimmen einblenden")
                        checked: Theme.store.fineTuneShown
                        onToggled: Theme.store.fineTuneShown = checked
                    }
                    // Ranges and steps as in the detail view. Moving one shows the fine
                    // tuning view on the band scope for 10 s, also without the tick, so
                    // the change can be checked (requested by the author).
                    Label { text: qsTr("Ref.-Pegel"); color: Theme.dim }
                    CtlSlider {
                        objectName: "fineTuneRefSlider"
                        label: ""
                        sliderWidth: 200 // as wide as the combo boxes of the page
                        from: -40; to: 40; stepSize: 1; signed: true; unit: " dB"
                        value: Theme.store.fineTuneRef
                        onMoved: v => { Theme.store.fineTuneRef = v; Theme.fineTunePreview() }
                    }
                    Label { text: qsTr("Umfang"); color: Theme.dim }
                    CtlSlider {
                        objectName: "fineTuneRangeSlider"
                        label: ""
                        sliderWidth: 200
                        from: 20; to: 120; stepSize: 5; unit: " dB"
                        value: Theme.store.fineTuneRange
                        onMoved: v => { Theme.store.fineTuneRange = v; Theme.fineTunePreview() }
                    }
                    Label { text: qsTr("Aufteilung Spektrum | Wasserfall"); color: Theme.dim }
                    // In percent of the height, 15 to 85 as the divider of the detail view.
                    CtlSlider {
                        objectName: "fineTuneSplitSlider"
                        label: ""
                        sliderWidth: 200
                        from: 15; to: 85; stepSize: 1
                        value: Math.round(Theme.store.fineTuneSplit * 100)
                        valueWidth: 80 // "50 | 50 %"
                        valueText: v => Math.round(v) + " | " + (100 - Math.round(v)) + " %"
                        onMoved: v => { Theme.store.fineTuneSplit = v / 100; Theme.fineTunePreview() }
                    }
                    Label { text: qsTr("Hauptfenster"); color: Theme.text; font.bold: true; topPadding: 8; objectName: "mainWindowHeading" }
                    // The layouts (requested by the author, 18 Dec 2026): the base forms
                // Layout 1 and Layout 2, fixed, then the own ones. Name, Speichern and
                // Löschen below as with the presets of the equalizer: Speichern keeps
                // what is set under the name and switches to it; an own layout keeps
                // every change at once.
                HintRow {
                    objectName: "layoutRow"
                    hint: qsTr("Def#1: alles untereinander. Def#2 und Def#3: oben eine Anzeige, darunter die Bereiche mit eigenem Scrollbereich. Die drei Standard-Layouts sind fest. Unter neuem Namen speichern, dann lässt sich alles auf dieser Seite ändern; ein eigenes Layout merkt sich jede Änderung sofort. Beim Start gilt das Layout vom Beenden.")
                    warning: Theme.layoutLocked ? qsTr("Standard-Layout, nicht änderbar. Zum Ändern unter neuem Namen speichern.") : ""
                    Label { text: qsTr("Layout"); color: Theme.dim }
                    ComboBox {
                        id: layoutBox
                        objectName: "layoutBox"
                        // Switches the layout; not a setting the window has to ask about.
                        readonly property bool appliedByButton: true
                        Layout.preferredWidth: 200 // as wide as Pegelanzeigen
                        model: Theme.layoutNames
                        currentIndex: Math.max(0, model.indexOf(Theme.currentLayoutName))
                        onActivated: index => {
                            Theme.selectLayout(model[index])
                            layoutNameField.text = Theme.layoutLocked ? "" : model[index]
                            currentIndex = Qt.binding(() => Math.max(0, model.indexOf(Theme.currentLayoutName)))
                        }
                    }
                    RowLayout {
                        objectName: "layoutNameRow"
                        spacing: 6
                        TextField {
                            id: layoutNameField
                            objectName: "layoutNameField"
                            // Saved by its button, not on closing the window.
                            readonly property bool appliedByButton: true
                            Layout.preferredWidth: 200
                            placeholderText: qsTr("Name des Layouts")
                            text: Theme.layoutLocked ? "" : Theme.currentLayoutName
                            onAccepted: layoutSaveButton.clicked()
                        }
                        Button {
                            id: layoutSaveButton
                            objectName: "layoutSave"
                            text: qsTr("Speichern")
                            // The base forms cannot be overwritten.
                            enabled: layoutNameField.text.trim() !== "" && !Theme.isBaseLayoutName(layoutNameField.text)
                            onClicked: Theme.saveLayoutAs(layoutNameField.text)
                        }
                        Button {
                            objectName: "layoutDelete"
                            text: qsTr("Löschen")
                            enabled: !Theme.layoutLocked
                            onClicked: {
                                Theme.deleteLayout(Theme.currentLayoutName)
                                layoutNameField.text = ""
                            }
                        }
                    }
                }
                    // Right column: in groups with headers to fold, since 18 Dec 2026 the
                    // only arrangement ("Aufteilung" Klassisch/Gruppen is gone).
                    Label { text: qsTr("Bedienspalte"); color: Theme.text; font.bold: true; topPadding: 8; objectName: "sidebarHeading" }
                    // Instruments: group names and RX/TX alternating with the PTT, each on
                    // its own, both together too (requested by the author, 12 Dec 2026;
                    // before one selection, where alternating hid the names).
                    Label { text: qsTr("Instrumente"); color: Theme.dim }
                    CheckBox {
                        objectName: "instrumentNamesBox"
                        enabled: !Theme.layoutLocked
                        text: qsTr("Gruppenname")
                        checked: Theme.store.instrumentNames
                        onToggled: Theme.store.instrumentNames = checked
                    }
                    CheckBox {
                        objectName: "instrumentSwitchBox"
                        enabled: !Theme.layoutLocked
                        text: qsTr("Gruppenwechsel RX/TX")
                        checked: Theme.store.instrumentSwitch
                        onToggled: Theme.store.instrumentSwitch = checked
                    }
                    // All level displays: instruments and the VU meter in Audio.
                    Label { text: qsTr("Pegelanzeigen"); color: Theme.dim }
                    ComboBox {
                        objectName: "meterStyleBox"
                        enabled: !Theme.layoutLocked
                        implicitWidth: 200
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            { text: qsTr("Segmente"), value: "fine" },
                            { text: qsTr("Durchgehend"), value: "continuous" },
                            { text: qsTr("Band", "meter style"), value: "band" }
                        ]
                        currentIndex: dialog.indexIn(model, Theme.store.meterStyle)
                        onActivated: Theme.store.meterStyle = currentValue
                    }
                    Label { text: qsTr("Trägheit der Pegelanzeigen"); color: Theme.dim }
                    ComboBox {
                        objectName: "meterInertiaBox"
                        enabled: !Theme.layoutLocked
                        implicitWidth: 200
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            { text: qsTr("Ohne"), value: "off" },
                            { text: qsTr("Mittel"), value: "mid" },
                            { text: qsTr("Stark"), value: "strong" }
                        ]
                        currentIndex: dialog.indexIn(model, Theme.store.meterInertia)
                        onActivated: Theme.store.meterInertia = currentValue
                    }
                // Start in full screen, each layout its own. Only the start: F11
                // switches for the running session and leaves the tick alone.
                HintRow {
                    hint: qsTr("Jedes Layout merkt sich Vollbild, Panel-Reihe 2, Reihenfolge, Clock und Mode-Betriebsarten selbst. Hier gilt das gewählte Layout.")
                    Label { text: qsTr("Vollbild"); color: Theme.dim }
                    CheckBox {
                        objectName: "fullScreenBox"
                        enabled: !Theme.layoutLocked
                        text: qsTr("StyXmtr startet mit Vollbild")
                        checked: Theme.startFullScreen
                        onToggled: Theme.setStartFullScreen(checked)
                    }
                }
                // Panel-Reihe 1 the same (requested by the author, 18 Dec 2026): without
                // the tick the displays stand one below the other.
                HintRow {
                    hint: qsTr("Panel-Reihe 1: ein Panel zugleich (Haken) oder beliebig viele untereinander (ohne Haken).")
                    Label { text: qsTr("Panel-Reihe 1"); color: Theme.dim }
                    CheckBox {
                        objectName: "panelRow1ExclusiveBox"
                        enabled: !Theme.layoutLocked
                        text: qsTr("Nur ein Panel zugleich")
                        checked: Theme.panelRow1Exclusive
                        onToggled: Theme.setPanelRow1Exclusive(checked)
                    }
                }
                // Panel-Reihe 2 like radio buttons (requested by the author, 12 Dec 2026).
                HintRow {
                    hint: qsTr("Panel-Reihe 2: ein Panel zugleich (Haken) oder beliebig viele (ohne Haken).")
                    Label { text: qsTr("Panel-Reihe 2"); color: Theme.dim }
                    CheckBox {
                        objectName: "panelRow2ExclusiveBox"
                        enabled: !Theme.layoutLocked
                        text: qsTr("Nur ein Panel zugleich")
                        checked: Theme.panelRow2Exclusive
                        onToggled: Theme.setPanelRow2Exclusive(checked)
                    }
                }
                // "Datum und Uhrzeit" (UTC or local time for the one group "Clock") is
                // gone since 18 Dec 2026: the places offer "Clock Local" and "Clock UTC".
                // The seven places of the left and the right column, each layout its own (requested by the author, 12 and 17
                // Dec 2026). The positions stand fixed on the left, each with a box of
                // the groups and "–" for an empty place. A group already in the same
                // column swaps; across the columns it may stand twice, the memory
                // receivers only once (Theme.setSidebarPlace).
                FontMetrics { id: orderMetrics }
                Repeater {
                    model: [
                        { side: "left", prefix: "sidebarLeft", title: qsTr("Reihenfolge linke Spalte"),
                          hint: qsTr("Sieben Plätze, „–“ lässt einen frei. Eine Gruppe darf links und rechts stehen, die Memory-Receiver nur einmal. Die Taste < links über dem Bandscope klappt die Spalte ein.") },
                        { side: "right", prefix: "sidebarOrder", title: qsTr("Reihenfolge rechte Spalte"),
                          hint: qsTr("Sieben Plätze, „–“ lässt einen frei. In einer Spalte steht jede Gruppe nur einmal, eine schon vergebene tauscht den Platz. Jedes Layout für sich.") }
                    ]
                    delegate: HintRow {
                        id: placeRow
                        required property var modelData
                        readonly property var places: modelData.side === "left" ? Theme.sidebarLeft : Theme.sidebarRight
                        objectName: modelData.prefix + "Row"
                        hint: modelData.hint
                        Label { text: placeRow.modelData.title; color: Theme.dim }
                        Repeater {
                            id: placeRepeater
                            readonly property var choices: [{ key: "", text: "–" }]
                                .concat(Theme.sidebarChoices.map(key => ({ key: key, text: dialog.groupNames[key] })))
                            model: Theme.sidebarPlaceCount
                            // The numbers as wide as the widest, so the boxes line up.
                            readonly property real numberWidth: Math.ceil(orderMetrics.advanceWidth("8"))
                            delegate: RowLayout {
                                id: orderRow
                                required property int index
                                spacing: 8
                                Label {
                                    objectName: placeRow.modelData.prefix + "Pos_" + (orderRow.index + 1)
                                    Layout.preferredWidth: placeRepeater.numberWidth
                                    horizontalAlignment: Text.AlignRight
                                    text: orderRow.index + 1
                                    color: Theme.text
                                }
                                ComboBox {
                                    objectName: placeRow.modelData.prefix + "_" + (orderRow.index + 1)
                                    enabled: !Theme.layoutLocked
                                    implicitWidth: 200 // as wide as the other boxes of the page
                                    textRole: "text"
                                    valueRole: "key"
                                    model: placeRepeater.choices
                                    onActivated: index => Theme.setSidebarPlace(placeRow.modelData.side, orderRow.index,
                                                                                placeRepeater.choices[index].key)
                                    // Follows a swap started by another box as well.
                                    Binding on currentIndex {
                                        value: Math.max(0, placeRepeater.choices.findIndex(
                                                            c => c.key === placeRow.places[orderRow.index]))
                                        restoreMode: Binding.RestoreNone
                                    }
                                }
                            }
                        }
                    }
                }
                // Which modes the Mode menu offers.
                    HintRow {
                        hint: qsTr("Nur im Menü Mode ausgeblendet (sonst weiter erreichbar).")
                        Label { text: qsTr("Betriebsarten im Menü Mode"); color: Theme.text }
                        Flow {
                            objectName: "modeShownFlow"
                            Layout.preferredWidth: 380
                            spacing: 4
                            Repeater {
                                model: ["LSB", "USB", "LSB-D", "USB-D", "CW", "CW-R", "CW-D", "CW-R-D", "AM", "FM", "WFM", "RADE", "RADE2"]
                                    .filter(m => dialog.radio.modes.indexOf(m) >= 0)
                                delegate: CheckBox {
                                    required property string modelData
                                    objectName: "modeShown_" + modelData
                                    enabled: !Theme.layoutLocked
                                    text: modelData === "FM" ? "N-FM" : modelData
                                    checked: Theme.hiddenModes.indexOf(modelData) < 0
                                    onToggled: Theme.setModeShown(modelData, checked)
                                }
                            }
                        }
                    }
                    // Part of no layout, so never locked (requested by the author, 2 Jan 2027).
                    HintRow {
                        objectName: "followBandplanRow"
                        hint: qsTr("Stellt die Betriebsart nach dem Bandplan ein, wenn der VFO in einen anderen Abschnitt kommt: auf QO-100, 2 m, 70 cm, 23 cm und 13 cm. Wo der Plan mehrere Betriebsarten erlaubt, bleibt Ihre Wahl. Von Hand gewählt, gilt eine Betriebsart bis zum nächsten Abschnitt.")
                        CheckBox {
                            objectName: "followBandplan"
                            text: "Mode Follow Bandplan"
                            checked: dialog.radio.followBandplan
                            onToggled: dialog.radio.followBandplan = checked
                        }
                    }
                    // Memory receivers under a heading of their own, at the bottom of the
                    // page (requested by the author, 20 Dec 2026).
                    Label { text: qsTr("Memory-Receiver"); color: Theme.text; font.bold: true; topPadding: 8; objectName: "memoryRxHeading"; visible: !dialog.web }
                    // How many memory receivers the left column shows (requested by the
                    // author, 17 Dec 2026).
                    HintRow {
                        visible: !dialog.web // needs I/Q
                        hint: qsTr("MR1 bis MR(Zahl) sichtbar. Ausgeblendete ruhen mit gespeicherter Frequenz und erscheinen unverändert wieder.")
                        Label { text: qsTr("Anzahl der Memory-Receiver"); color: Theme.text }
                        ComboBox {
                            objectName: "memoryReceiversBox"
                            enabled: !Theme.layoutLocked
                            implicitWidth: 120 // as wide as Zeilen für DX-Spots
                            model: [1, 2, 3, 4, 5, 6, 7, 8]
                            currentIndex: Math.max(0, model.indexOf(Theme.store.memoryReceivers))
                            onActivated: index => Theme.store.memoryReceivers = model[index]
                        }
                    }
                    // The sound card of each receiver shown, normally a virtual audio
                    // cable (requested by the author, 30 Dec 2026). Not part of a layout,
                    // so never locked; hidden receivers keep theirs.
                    HintRow {
                        visible: !dialog.web // needs I/Q
                        hint: qsTr("Der Empfänger spielt auf dieses Kabel, solange er an ist, unabhängig von Lautsprechertaste, AF und AF Mute. Jeder Empfänger braucht sein eigenes virtuelles Kabel (z. B. VB-Cable), im anderen Programm dasselbe als Eingang wählen.")
                        Label { text: qsTr("Virtuelles Audiokabel"); color: Theme.text }
                        Repeater {
                            model: 8
                            delegate: RowLayout {
                                id: cableRow
                                required property int index
                                readonly property string chosen: dialog.radio.memoryRxOutputs[index] || ""
                                objectName: "memoryRxCableRow_" + (index + 1)
                                visible: index < Theme.store.memoryReceivers
                                Layout.fillWidth: true
                                spacing: 8
                                // As wide as the widest number, so the boxes line up.
                                Label { id: widestCableName; visible: false; text: "MR8" }
                                Label {
                                    Layout.preferredWidth: Math.ceil(widestCableName.implicitWidth) + 1
                                    text: "MR" + (cableRow.index + 1); color: Theme.text
                                }
                                ComboBox {
                                    objectName: "memoryRxCable_" + (cableRow.index + 1)
                                    Layout.fillWidth: true
                                    // A chosen card that is not plugged in stays in the list.
                                    model: [qsTr("kein Kabel")].concat(dialog.radio.outputDevices,
                                        cableRow.chosen !== "" && dialog.radio.outputDevices.indexOf(cableRow.chosen) < 0
                                            ? [cableRow.chosen] : [])
                                    currentIndex: cableRow.chosen === "" ? 0 : Math.max(0, model.indexOf(cableRow.chosen))
                                    onActivated: dialog.radio.setMemoryRxOutput(cableRow.index, currentIndex === 0 ? "" : currentText)
                                }
                            }
                        }
                    }
                    // The TCI port of each receiver shown: receive only, the program may tune
                    // the receiver (requested by the author, 30 Dec 2026).
                    HintRow {
                        visible: !dialog.web // needs I/Q
                        id: memoryTciRow
                        readonly property var ports: dialog.radio.memoryRxTci
                        readonly property string failure: ports.slice(0, Theme.store.memoryReceivers)
                            .map((p, i) => p.error ? "MR" + (i + 1) + ": " + p.error : "").filter(t => t !== "").join(" ")
                        objectName: "memoryRxTciHint"
                        hintColor: failure !== "" ? Theme.warn : Theme.dim
                        hint: failure !== "" ? failure
                            : qsTr("Empfangston und Abstimmung ohne virtuelles Kabel, nur für Programme auf diesem PC. Das Programm darf Frequenz, Betriebsart, Filter, NR und Squelch dieses Empfängers ändern. Senden ist gesperrt.")
                        Label { text: qsTr("TCI-Server"); color: Theme.text }
                        Repeater {
                            model: 8
                            delegate: RowLayout {
                                id: portRow
                                required property int index
                                readonly property var entry: memoryTciRow.ports[index]
                                objectName: "memoryRxTciRow_" + (index + 1)
                                visible: index < Theme.store.memoryReceivers
                                spacing: 8
                                // As wide as the widest number, so the fields line up.
                                CheckBox { id: widestPortName; visible: false; text: "MR8" }
                                CheckBox {
                                    Layout.preferredWidth: Math.ceil(widestPortName.implicitWidth) + 1
                                    objectName: "memoryRxTci_" + (portRow.index + 1)
                                    text: "MR" + (portRow.index + 1)
                                    checked: portRow.entry.enabled
                                    onToggled: {
                                        dialog.radio.setMemoryRxTci(portRow.index, checked, portRow.entry.port)
                                        checked = Qt.binding(() => portRow.entry.enabled)
                                    }
                                }
                                Label { text: qsTr("Port"); color: Theme.dim }
                                TextField {
                                    objectName: "memoryRxTciPort_" + (portRow.index + 1)
                                    implicitWidth: 120
                                    horizontalAlignment: Text.AlignRight
                                    text: String(portRow.entry.port)
                                    validator: RegularExpressionValidator { regularExpression: /^\d{4,5}$/ }
                                    onEditingFinished: {
                                        const wanted = Number(text)
                                        if (wanted >= 1024 && wanted <= 65535 && wanted !== portRow.entry.port)
                                            dialog.radio.setMemoryRxTci(portRow.index, portRow.entry.enabled, wanted)
                                        text = Qt.binding(() => String(portRow.entry.port))
                                    }
                                }
                            }
                        }
                    }
                    // Ref. level, range and split of the small band scopes, for all
                    // receivers at once (requested by the author, 20 Dec 2026). Ranges and
                    // steps as in the detail view; not part of a layout, so never locked.
                    HintRow {
                        visible: !dialog.web // needs I/Q
                        hint: qsTr("Die drei Einsteller gelten für alle Memory-Receiver.")
                        Label { text: qsTr("Ref.-Pegel"); color: Theme.text }
                        CtlSlider {
                            objectName: "memoryRxRefSlider"
                            label: ""
                            sliderWidth: 200 // as wide as the combo boxes of the page
                            from: -40; to: 40; stepSize: 1; signed: true; unit: " dB"
                            value: Theme.store.memoryRxRef
                            onMoved: v => Theme.store.memoryRxRef = v
                        }
                        Label { text: qsTr("Umfang"); color: Theme.text }
                        CtlSlider {
                            objectName: "memoryRxRangeSlider"
                            label: ""
                            sliderWidth: 200
                            from: 20; to: 120; stepSize: 5; unit: " dB"
                            value: Theme.store.memoryRxRange
                            onMoved: v => Theme.store.memoryRxRange = v
                        }
                        Label { text: qsTr("Aufteilung Spektrum | Wasserfall"); color: Theme.text }
                        // In percent of the height, 15 to 85 as the divider of the detail view.
                        CtlSlider {
                            objectName: "memoryRxSplitSlider"
                            label: ""
                            sliderWidth: 200
                            from: 15; to: 85; stepSize: 1
                            value: Math.round(Theme.store.memoryRxSplit * 100)
                            valueWidth: 80 // "38 | 62 %"
                            valueText: v => Math.round(v) + " | " + (100 - Math.round(v)) + " %"
                            onMoved: v => Theme.store.memoryRxSplit = v / 100
                        }
                    }
                    // "Aufbau der Memory-Receiver" (MR oben / Eine Tastenreihe) is gone since
                    // 18 Dec 2026: only one row of buttons.
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Audio ---------------------------------------------------------
            SettingsPage {
                id: soundPage
                objectName: "soundPage"
                ColumnLayout {
                    width: soundPage.availableWidth
                    spacing: 8
                    // Two speaker/microphone sets. The buttons AF-Set 1 and AF-Set 2
                    // below AF switch between them.
                    Repeater {
                        model: [1, 2]
                        delegate: ColumnLayout {
                            id: afSetBox
                            required property int modelData
                            readonly property string outKey: "outputDevice" + modelData
                            readonly property string inKey: "inputDevice" + modelData
                            objectName: "afSetBox" + modelData
                            Layout.fillWidth: true
                            spacing: 8
                            Label {
                                text: (dialog.receiveOnly ? qsTr("AF-Set %1 (Lautsprecher)") : qsTr("AF-Set %1 (Lautsprecher/Mikrofon)")).arg(afSetBox.modelData)
                                color: Theme.text; font.bold: true
                                topPadding: afSetBox.modelData === 1 ? 0 : 6
                            }
                            Label { text: qsTr("Lautsprecher"); color: Theme.dim }
                            ComboBox {
                                objectName: "afSetOutput" + afSetBox.modelData
                                Layout.preferredWidth: 360 // device names fit, the field does not fill the page
                                model: [qsTr("Vorgabe des Systems")].concat(dialog.radio.outputDevices)
                                currentIndex: Math.max(0, model.indexOf(dialog.radio[afSetBox.outKey]))
                                onActivated: dialog.radio[afSetBox.outKey] = currentIndex === 0 ? "" : currentText
                            }
                            Label { visible: !dialog.receiveOnly; text: qsTr("Mikrofon"); color: Theme.dim }
                            ComboBox {
                                objectName: "afSetInput" + afSetBox.modelData
                                visible: !dialog.receiveOnly
                                Layout.preferredWidth: 360
                                model: [qsTr("Vorgabe des Systems")].concat(dialog.radio.inputDevices)
                                currentIndex: Math.max(0, model.indexOf(dialog.radio[afSetBox.inKey]))
                                onActivated: dialog.radio[afSetBox.inKey] = currentIndex === 0 ? "" : currentText
                            }
                        }
                    }
                    // Data operation: separate sound cards for USB-D and LSB-D,
                    // without EQ, gain, mute and compressor.
                    Label { text: qsTr("Daten (USB-D, LSB-D)"); color: Theme.text; font.bold: true; topPadding: 6 }
                    HintRow {
                        hint: qsTr("In USB-D/LSB-D ersetzt dieser Weg Mikrofon und Lautsprecher. Der Ton bleibt unbearbeitet: keine Mic-/AF-Regler, EQ, VOX, Kompressor oder Hochpass. Nur der feste Ein-/Ausgangspegel gilt (−30 bis +12 dB, Standard 0 dB). Für WSJT-X, FreeDV, fldigi: virtuelles Kabel (z. B. VB-Cable) wählen und dort dasselbe einstellen.")
                        Label { text: qsTr("Ausgang zum Datenprogramm"); color: Theme.dim }
                        DataDeviceBox {
                            objectName: "dataOutputBox"
                            radio: dialog.radio
                            prop: "dataOutputDevice"
                            asBefore: qsTr("wie Lautsprecher")
                            devices: dialog.radio.outputDevices
                        }
                        DataLevelRow { radio: dialog.radio; prop: "dataOutputDb"; fieldName: "dataOutputDb"; enabled: dialog.radio.dataOutputDevice !== dialog.radio.noDevice }
                        Label { visible: !dialog.receiveOnly; text: qsTr("Eingang vom Datenprogramm"); color: Theme.dim }
                        DataDeviceBox {
                            objectName: "dataInputBox"
                            visible: !dialog.receiveOnly
                            radio: dialog.radio
                            prop: "dataInputDevice"
                            asBefore: qsTr("wie Mikrofon")
                            devices: dialog.radio.inputDevices
                        }
                        DataLevelRow { visible: !dialog.receiveOnly; radio: dialog.radio; prop: "dataInputDb"; fieldName: "dataInputDb"; enabled: dialog.radio.dataInputDevice !== dialog.radio.noDevice }
                    }
                    // CW-D and CW-R-D with separate sound cards.
                    Label { text: qsTr("CW-Daten (CW-D, CW-R-D)"); color: Theme.text; font.bold: true; topPadding: 6 }
                    HintRow {
                        hint: qsTr("In CW-D/CW-R-D ersetzt dieser Weg Mikrofon und Lautsprecher (MorseKeyer, CW-Dekoder). Ton unverändert wie in USB-D, eigener fester Pegel (Standard 0 dB). Empfang wie CW/CW-R. Gesendet wird der Programmton, um die CW-Tonhöhe versetzt (gleiche Tonhöhe: Träger auf angezeigter Frequenz). PTT wie USB-D.")
                        Label { text: qsTr("Ausgang zum CW-Programm"); color: Theme.dim }
                        DataDeviceBox {
                            objectName: "cwDataOutputBox"
                            radio: dialog.radio
                            prop: "cwDataOutputDevice"
                            asBefore: qsTr("wie Lautsprecher")
                            devices: dialog.radio.outputDevices
                        }
                        DataLevelRow { radio: dialog.radio; prop: "cwDataOutputDb"; fieldName: "cwDataOutputDb"; enabled: dialog.radio.cwDataOutputDevice !== dialog.radio.noDevice }
                        Label { visible: !dialog.receiveOnly; text: qsTr("Eingang vom CW-Programm"); color: Theme.dim }
                        DataDeviceBox {
                            objectName: "cwDataInputBox"
                            visible: !dialog.receiveOnly
                            radio: dialog.radio
                            prop: "cwDataInputDevice"
                            asBefore: qsTr("wie Mikrofon")
                            devices: dialog.radio.inputDevices
                        }
                        DataLevelRow { visible: !dialog.receiveOnly; radio: dialog.radio; prop: "cwDataInputDb"; fieldName: "cwDataInputDb"; enabled: dialog.radio.cwDataInputDevice !== dialog.radio.noDevice }
                    }
                    // Recording: where to and in which format.
                    Label { text: qsTr("Aufnahmen (Recording)"); color: Theme.text; font.bold: true; topPadding: 6 }
                    HintRow {
                        hint: qsTr("Aufnahme wie empfangen, ohne Pegelanhebung. Dateiname mit UTC-Zeit und Frequenz (kHz). MP3 64 kbit/s mono. Play: sendet WAV/MP3 über den Voice-Keyer.")
                        Label { text: qsTr("Ordner"); color: Theme.dim }
                        RowLayout {
                            spacing: 6
                            TextField {
                                objectName: "recordingFolderField"
                                Layout.preferredWidth: 290
                                text: dialog.radio.recorder.folder
                                onEditingFinished: if (text !== dialog.radio.recorder.folder) dialog.radio.recorder.folder = text
                            }
                            Button {
                                text: qsTr("Wählen …")
                                onClicked: recordingFolderDialog.open()
                            }
                        }
                        Label { text: qsTr("Format"); color: Theme.dim }
                        ComboBox {
                            objectName: "recordingFormatBox"
                            Layout.preferredWidth: 160
                            textRole: "text"
                            valueRole: "value"
                            model: [{ value: "wav", text: "WAV" },
                                    { value: "mp3", text: dialog.radio.recorder.mp3Available ? "MP3" : qsTr("MP3 (LAME fehlt)") }]
                            currentIndex: dialog.radio.recorder.format === "mp3" ? 1 : 0
                            onActivated: dialog.radio.recorder.format = currentValue
                        }
                    }
                    HintRow {
                        visible: !dialog.web // needs I/Q
                        hint: qsTr("IQ Record: ganzes Spektrum als I/Q-WAV im selben Ordner (ab 4 GB RF64, Teile _001, _002 …). Bei 1,344 MS/s ca. 19 GB/h mit 16 Bit (32 Bit: doppelt). 16 Bit verliert nichts (Pluto: 12 Bit). IQ Play spielt Teile automatisch nacheinander ab, braucht Pluto und gleiche Abtastrate, sendet nicht.")
                        Label { text: qsTr("I/Q (IQ Record)"); color: Theme.dim }
                        RowLayout {
                            spacing: 6
                            ComboBox {
                                objectName: "iqBitsBox"
                                Layout.preferredWidth: 185
                                textRole: "text"
                                valueRole: "value"
                                model: [{ value: 16, text: qsTr("16 Bit (empfohlen)") },
                                        { value: 32, text: qsTr("32 Bit Gleitkomma") }]
                                currentIndex: dialog.radio.iqRecorder.bits === 32 ? 1 : 0
                                onActivated: dialog.radio.iqRecorder.bits = currentValue
                            }
                            ComboBox {
                                objectName: "iqSplitBox"
                                Layout.preferredWidth: 185
                                textRole: "text"
                                valueRole: "value"
                                model: [{ value: 0, text: qsTr("Eine Datei") },
                                        { value: 1024, text: qsTr("Teile zu 1 GB") },
                                        { value: 2048, text: qsTr("Teile zu 2 GB") }]
                                currentIndex: dialog.radio.iqRecorder.splitMb === 2048 ? 2 : dialog.radio.iqRecorder.splitMb === 1024 ? 1 : 0
                                onActivated: dialog.radio.iqRecorder.splitMb = currentValue
                            }
                        }
                    }
                    FolderDialog {
                        id: recordingFolderDialog
                        title: qsTr("Ordner für Aufnahmen")
                        currentFolder: dialog.radio.recorder.folderUrl
                        onAccepted: dialog.radio.recorder.setFolderUrl(selectedFolder)
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Radio (as in PlutoTRX) ----------------------------------
            // Bands and converters, then receive calibration. Both belong to the
            // station's hardware, not to a session, and take effect when connecting.
            SettingsPage {
                id: trxPage
                objectName: "trxPage"
                readonly property var cal: dialog.radio.calibration || ({})
                readonly property var report: cal.report || ({})
                readonly property bool hasReport: report.gain_db !== undefined
                // The notes of the measurement, built here so they are translated.
                readonly property var reportNotes: {
                    const out = []
                    if (report.headroom_miss === "weak")
                        out.push(qsTr("Signal schwach: Bei %1 dB Verstärkung bleiben %2 dB Luft (Ziel %3 dB). Empfang geht trotzdem.")
                                 .arg(Theme.num(report.gain_db || 0, 0)).arg(Theme.num(report.chosen_headroom_db || 0, 1))
                                 .arg(Theme.num(report.headroom_target_db || 0, 0)))
                    else if (report.headroom_miss === "strong")
                        out.push(qsTr("Signal stark: Schon bei %1 dB Verstärkung nur %2 dB Luft (Ziel %3 dB). Ein Dämpfungsglied hilft.")
                                 .arg(Theme.num(report.gain_db || 0, 0)).arg(Theme.num(report.chosen_headroom_db || 0, 1))
                                 .arg(Theme.num(report.headroom_target_db || 0, 0)))
                    if (report.usable === false)
                        out.push(qsTr("Messung unruhig: Die Läufe streuen um %1 dB (Grenze %2 dB). Besser später noch einmal kalibrieren.")
                                 .arg(Theme.num(report.scatter_db || 0, 2)).arg(Theme.num(report.scatter_limit_db || 0, 1)))
                    return out
                }
                // The noise floor is measured through the filters of one sample rate
                // and only holds for it.
                readonly property real rateNow: dialog.radio.sampleRateHz !== undefined
                    ? dialog.radio.sampleRateHz : dialog.radio.configSampleRateHz
                readonly property real rateSaved: cal.saved ? (cal.saved.rate_hz || 0) : 0
                readonly property bool rateMismatch: rateSaved > 0 && Math.abs(rateSaved - rateNow) >= 1

                ColumnLayout {
                    width: trxPage.availableWidth
                    spacing: 8

                    // The radio in use and its connection.
                    ConnectionPanel {
                        Layout.fillWidth: true
                        radio: dialog.radio
                        // Discard on closing must not bring back a value of the other radio.
                        onRadioSwitched: dialog.trackControls()
                    }

                    // Pluto: everything that is set in the device itself, one after the
                    // other under a heading of its own, right below the connection.
                    Label {
                        objectName: "plutoGroupHeading"
                        visible: !dialog.web // nothing of it can be set from here
                        text: dialog.usbReceiver ? dialog.radio.activeRadio.device_name : qsTr("Pluto")
                        color: Theme.text
                        font.bold: true
                        font.pixelSize: 13 // as the page title: above the 12 px subheadings
                        topPadding: 16
                    }

                    // Clock correction: the Pluto's reference clock in ppm. While
                    // connected the field shows what is in the Pluto, also when
                    // another program wrote it; entered values are written on the
                    // next open, with the check box on every open.
                    Label { visible: !dialog.web; text: qsTr("Taktkorrektur"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        id: xoHint
                        objectName: "xoRow"
                        visible: !dialog.web
                        hint: dialog.airspy
                              ? qsTr("Takt-Korrektur des Airspy (−100 bis +100 ppm), wirkt auf den Empfang. Der Airspy ist ab Werk abgeglichen, meist passt 0. Die Korrektur kommt zum Werkswert dazu. StyXmtr schreibt sie bei jedem Verbinden und ändert im Gerät nichts dauerhaft. Verbindet kurz neu.")
                              : dialog.usbReceiver
                              ? qsTr("Takt-Korrektur des Sticks (−100 bis +100 ppm), wirkt auf Empfang und Abtastrate. QO-100: 1 ppm ≈ 0,74 kHz. StyXmtr schreibt sie bei jedem Verbinden, denn der Stick merkt sie sich nicht. Einfache Sticks liegen oft um einige 10 ppm daneben. Für die Ablage des LNB ist der RX-Offset da. Verbindet kurz neu.")
                              : qsTr("Takt-Korrektur des Pluto (−100 bis +100 ppm), wirkt auf Empfang, Senden und Abtastrate. QO-100: 1 ppm ≈ 0,74 kHz (RX) bzw. 2,4 kHz (TX). Das Feld zeigt den Wert im Pluto. Der Pluto behält ihn bis zum Abschalten. Änderungen schreibt StyXmtr beim Verbinden (nie während einer Sendung). Mit Haken bei jedem Verbinden (auch 0). Anzeige auf ca. 0,025 ppm gerundet. Über 100 ppm neben 40 MHz: kein Senden. Mit GPS: 0. Anders als der RX-Offset (LNB-Ablage) verschiebt der Takt Empfang und Senden gemeinsam.")
                        ColumnLayout {
                            id: xoRow
                            spacing: 4
                            readonly property var xo: dialog.radio.xoState || ({})
                            readonly property real plutoPpm: xo.plutoPpm !== undefined ? xo.plutoPpm : 0
                            readonly property bool corrected: !!xo.known && Math.abs(plutoPpm) >= 0.0125
                            readonly property bool outside: !!xo.known && xo.external === false && Math.abs(plutoPpm) > 100
                            readonly property bool externalCorrected: corrected && xo.external === true
                            function ppmText(v) {
                                return v === undefined || v === null ? "" : (v > 0 ? "+" : "") + Theme.num(v, 3)
                            }
                            RowLayout {
                                spacing: 8
                                TextField {
                                    objectName: "xoPpmField"
                                    implicitWidth: 120
                                    horizontalAlignment: Text.AlignRight
                                    placeholderText: "0"
                                    text: xoRow.ppmText(dialog.radio.xoPpm)
                                    validator: RegularExpressionValidator { regularExpression: /^$|^[+\-−]?\d{1,3}([.,]\d{0,3})?$/ }
                                    onEditingFinished: {
                                        const raw = text.trim().replace("−", "-").replace("+", "").replace(",", ".")
                                        dialog.radio.xoPpm = raw === "" || raw === "-" ? "" : Number(raw)
                                        text = Qt.binding(() => xoRow.ppmText(dialog.radio.xoPpm))
                                    }
                                }
                                Label { text: "ppm"; color: Theme.dim }
                                CheckBox {
                                    objectName: "xoApply"
                                    visible: !dialog.usbReceiver // a stick gets it every time
                                    text: qsTr("Beim Verbinden anwenden")
                                    checked: dialog.radio.xoApply
                                    onToggled: dialog.radio.xoApply = checked
                                }
                            }
                            Label {
                                objectName: "xoStateText"
                                visible: text !== ""
                                // Wrap within the left column instead of pushing the explanation away.
                                Layout.preferredWidth: xoHint.leftWidth
                                Layout.maximumWidth: xoHint.leftWidth
                                wrapMode: Text.WordWrap
                                font.pixelSize: 12
                                color: xoRow.xo.pending || xoRow.outside || xoRow.externalCorrected ? Theme.warn : Theme.dim
                                text: {
                                    if (xoRow.xo.pending)
                                        return qsTr("wird beim nächsten Verbinden geschrieben")
                                    if (!xoRow.xo.known || dialog.usbReceiver)
                                        return ""
                                    let line = qsTr("im Pluto: %1 Hz, %2 ppm gegen %3 MHz")
                                        .arg(Theme.num(xoRow.xo.plutoHz, 0))
                                        .arg(xoRow.ppmText(xoRow.plutoPpm))
                                        .arg(Theme.num(xoRow.xo.nominalMhz, 0))
                                    if (xoRow.outside)
                                        line += " · " + qsTr("mehr als 100 ppm daneben, Senden gesperrt")
                                    else if (xoRow.externalCorrected)
                                        line += " · " + qsTr("Mit externer Referenz verstimmt die Korrektur den Takt")
                                    else if (xoRow.corrected && !dialog.radio.xoApply)
                                        line += " · " + qsTr("bleibt, bis der Pluto stromlos ist")
                                    return line
                                }
                            }
                        }
                    }

                    // Sample rate: four levels, plus "as in the configuration".
                    // Takes effect on the next connect.
                    Label { visible: !dialog.web; text: qsTr("Abtastrate"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        visible: !dialog.web
                        hint: dialog.airspy
                              ? qsTr("Der Airspy HF+ arbeitet hier mit 0,768 MS/s, der Wasserfall zeigt davon ca. 80 %.")
                              : dialog.usbReceiver
                              ? qsTr("Abtastrate des Sticks. Wasserfall: ca. 80 %. Sparsam: weniger Last, auf QO-100 nicht der ganze Transponder. Breit: mehr Spektrum, aber mehr Rechenleistung. Ändern verbindet kurz neu.")
                              : qsTr("Abtastrate des Pluto. Wasserfall: ca. 80 %. Sparsam: weniger Last, auf QO-100 nicht der ganze Transponder. Breit/Sehr breit: mehr von 2 m, 70 cm und höheren Bändern, aber viel Rechenleistung (Raspberry Pi: oft zu viel). Ändern verbindet kurz neu.")
                        ComboBox {
                            id: sampleRateBox
                            objectName: "sampleRateChoice"
                            implicitWidth: 300
                            readonly property var rates: dialog.radio.sampleRateChoices
                            function msps(hz) { return Theme.num(hz / 1e6, 3) }
                            function nameOf(hz) {
                                const kind = ({ 768000: qsTr("sparsam"), 1344000: qsTr("Standard"),
                                                2304000: qsTr("breit"), 3072000: qsTr("sehr breit") })[hz] || ""
                                return qsTr("%1 MS/s, %2").arg(msps(hz)).arg(kind)
                            }
                            model: [qsTr("Wie in der Konfiguration (%1 MS/s)").arg(msps(dialog.radio.configSampleRateHz))]
                                   .concat(rates.map(hz => nameOf(hz)))
                            currentIndex: {
                                const wanted = dialog.radio.sampleRateHz
                                return wanted === undefined || wanted === null ? 0 : rates.indexOf(Number(wanted)) + 1
                            }
                            onActivated: index => dialog.radio.sampleRateHz = index === 0 ? Number.NaN : rates[index - 1]
                        }
                    }

                    // Maximum power (moved here from the Transmit area): the limit of
                    // the TX guard, set when connecting.
                    Label { visible: !dialog.receiveOnly; text: qsTr("Höchstleistung"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        visible: !dialog.receiveOnly
                        hint: qsTr("Pluto-Ausgangsleistung bei 100 % Leistung/Tune-PWR, −35 bis 0 dBm. Leer = 0 dBm. Änderung verbindet kurz neu.")
                        RowLayout {
                            id: powerMaxRow
                            spacing: 8
                            readonly property var applied: dialog.radio.transmit && dialog.radio.transmit.meter
                                                           ? dialog.radio.transmit.meter.power_max_dbm : undefined
                            readonly property var wanted: dialog.radio.powerMaxDbm
                            readonly property bool pending: wanted !== undefined && wanted !== null && applied !== undefined
                                                            && Math.abs(wanted - applied) > 0.05
                            function dbmText(v) { return Theme.num(v, 1) }
                            TextField {
                                objectName: "powerMaxField"
                                implicitWidth: 120
                                horizontalAlignment: Text.AlignRight
                                placeholderText: powerMaxRow.applied !== undefined ? powerMaxRow.dbmText(powerMaxRow.applied) : "–"
                                text: powerMaxRow.wanted !== undefined && powerMaxRow.wanted !== null ? powerMaxRow.dbmText(powerMaxRow.wanted) : ""
                                validator: RegularExpressionValidator { regularExpression: /^$|^-?\d{1,2}([.,]\d)?$/ }
                                onEditingFinished: {
                                    const raw = text.trim().replace(",", ".")
                                    dialog.radio.powerMaxDbm = raw === "" ? Number.NaN : Number(raw) // NaN = empty
                                    text = Qt.binding(() => powerMaxRow.wanted !== undefined && powerMaxRow.wanted !== null
                                                            ? powerMaxRow.dbmText(powerMaxRow.wanted) : "")
                                }
                            }
                            Label { text: "dBm"; color: Theme.dim }
                            Label {
                                objectName: "powerMaxState"
                                color: powerMaxRow.pending ? Theme.warn : Theme.dim
                                font.pixelSize: 12
                                text: powerMaxRow.applied === undefined ? ""
                                      : powerMaxRow.pending ? qsTr("neu ab dem nächsten Verbinden")
                                      : qsTr("gilt jetzt: %1 dBm").arg(powerMaxRow.dbmText(powerMaxRow.applied))
                            }
                        }
                    }

                    // 2R2T mode: only with it is there an antenna selection in the
                    // sidebar. Off by default, then RX1 and TX1.
                    Label { visible: !dialog.usbReceiver && !dialog.web; text: qsTr("2R2T-Modus"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        objectName: "mode2r2tRow"
                        visible: !dialog.usbReceiver && !dialog.web
                        hint: qsTr("Nur für Pluto mit 2r2t-Firmware (fw_setenv mode 2r2t, Neustart). Haken: Antennenwahl RX1/RX2, TX1/TX2 je Band in der Seitenleiste. Ohne: RX1/TX1. Verbindet kurz neu.")
                        CheckBox {
                            objectName: "mode2r2t"
                            text: qsTr("2R2T-Modus")
                            checked: dialog.radio.mode2r2t
                            onToggled: dialog.radio.mode2r2t = checked
                        }
                    }

                    Label { visible: !dialog.web; text: qsTr("Empfang kalibrieren"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        id: calHint
                        objectName: "calibrationRow"
                        visible: !dialog.web
                        hint: qsTr("Misst Verstärkung und Rauschboden (Schüssel ausgerichtet, Baken sichtbar). Dauert ca. 30 s und unterbricht die Verbindung. Wirkt auf S/N, Rauschsperre und Tonregelung. Gilt nur für die Abtastrate, mit der kalibriert wurde. Sendet nicht.")
                        RowLayout {
                            spacing: 8
                            Button {
                                objectName: "calibrateButton"
                                text: qsTr("Empfang kalibrieren")
                                enabled: !trxPage.cal.running && !dialog.radio.busy
                                onClicked: dialog.radio.startCalibration()
                            }
                            Button {
                                objectName: "calibrateApplyButton"
                                visible: trxPage.hasReport && !trxPage.cal.running
                                enabled: !trxPage.cal.applied
                                highlighted: true
                                text: qsTr("Messung übernehmen")
                                onClicked: dialog.radio.applyCalibration()
                            }
                            Label {
                                visible: !!trxPage.cal.running
                                color: Theme.dim
                                font.pixelSize: 12
                                text: qsTr("läuft, etwa eine halbe Minute")
                            }
                        }
                        Label {
                            objectName: "calibrationError"
                            visible: !!trxPage.cal.error
                            Layout.fillWidth: true
                            Layout.preferredWidth: calHint.leftWidth
                            Layout.maximumWidth: calHint.leftWidth
                            wrapMode: Text.WordWrap
                            color: Theme.warn
                            font.pixelSize: 12
                            text: trxPage.cal.error || ""
                        }
                        Label {
                            visible: !!trxPage.cal.running && !!trxPage.cal.progress
                            color: Theme.dim
                            font.pixelSize: 12
                            text: trxPage.cal.progress || ""
                        }
                        GridLayout {
                            objectName: "calibrationReport"
                            visible: trxPage.hasReport
                            columns: 2
                            columnSpacing: 12
                            rowSpacing: 2
                            Label { text: qsTr("Verstärkung"); color: Theme.dim; font.pixelSize: 12 }
                            Label { text: Theme.num(trxPage.report.gain_db || 0, 1) + " dB"; color: Theme.text; font.pixelSize: 12 }
                            Label { text: qsTr("Rauschboden"); color: Theme.dim; font.pixelSize: 12 }
                            Label { text: Theme.num(trxPage.report.noise_dbfs_per_hz || 0, 2) + " dBFS/Hz"; color: Theme.text; font.pixelSize: 12 }
                            Label { text: qsTr("Streuung"); color: Theme.dim; font.pixelSize: 12 }
                            Label { text: Theme.num(trxPage.report.scatter_db || 0, 2) + " dB"; color: Theme.text; font.pixelSize: 12 }
                        }
                        Repeater {
                            model: trxPage.reportNotes
                            delegate: Label {
                                required property string modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: calHint.leftWidth
                                Layout.maximumWidth: calHint.leftWidth
                                wrapMode: Text.WordWrap
                                color: Theme.warn
                                font.pixelSize: 12
                                text: modelData
                            }
                        }
                        Label {
                            visible: !!trxPage.cal.applied
                            color: Theme.good
                            font.pixelSize: 12
                            text: qsTr("Übernommen. Gilt ab jetzt bei jedem Verbinden.")
                        }
                        Label {
                            objectName: "calibrationSaved"
                            visible: !!trxPage.cal.saved && !trxPage.cal.applied
                            Layout.fillWidth: true
                            Layout.preferredWidth: calHint.leftWidth
                            Layout.maximumWidth: calHint.leftWidth
                            wrapMode: Text.WordWrap
                            color: Theme.dim
                            font.pixelSize: 12
                            readonly property var s: trxPage.cal.saved || ({})
                            text: qsTr("Zuletzt übernommen: %1 dB, %2 dBFS/Hz (%3)")
                                  .arg(Theme.num(s.gain_db || 0, 1))
                                  .arg(Theme.num(s.noise_dbfs_per_hz || 0, 2))
                                  .arg(s.when ? new Date(s.when).toLocaleString(Theme.locale, Locale.ShortFormat) : "–")
                        }
                        Label {
                            objectName: "calibrationRateMismatch"
                            visible: trxPage.rateMismatch && !trxPage.cal.running
                            Layout.fillWidth: true
                            Layout.preferredWidth: calHint.leftWidth
                            Layout.maximumWidth: calHint.leftWidth
                            wrapMode: Text.WordWrap
                            color: Theme.warn
                            font.pixelSize: 12
                            text: qsTr("Kalibriert bei %1 MS/s, eingestellt sind %2 MS/s. Die Kalibrierung gilt nur für ihre Abtastrate: bitte neu kalibrieren.")
                                  .arg(Theme.num(trxPage.rateSaved / 1e6, 3))
                                  .arg(Theme.num(trxPage.rateNow / 1e6, 3))
                        }
                    }

                    // Transmit buffer (against a distorted transmit signal over WLAN,
                    // tx_underflows in the error report).
                    Label { visible: !dialog.receiveOnly; text: qsTr("Sendepuffer"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        visible: !dialog.receiveOnly
                        hint: qsTr("Sendepuffer zum Pluto, 60–500 ms. Bei verzerrtem oder abgehacktem Signal (z. B. WLAN) erhöhen, z. B. 300 ms. Mehr Puffer = mehr Latenz. Leer = %1 ms (Konfiguration). Verbindet kurz neu.")
                            .arg(String(Math.round(dialog.radio.configTxBufferMs)))
                        RowLayout {
                            id: txBufferRow
                            spacing: 8
                            readonly property var wanted: dialog.radio.txBufferMs
                            TextField {
                                objectName: "txBufferField"
                                implicitWidth: 120
                                horizontalAlignment: Text.AlignRight
                                placeholderText: String(Math.round(dialog.radio.configTxBufferMs))
                                text: txBufferRow.wanted !== undefined && txBufferRow.wanted !== null ? String(Math.round(txBufferRow.wanted)) : ""
                                validator: RegularExpressionValidator { regularExpression: /^$|^\d{1,3}$/ }
                                onEditingFinished: {
                                    const raw = text.trim()
                                    dialog.radio.txBufferMs = raw === "" ? Number.NaN : Number(raw) // NaN = empty
                                    text = Qt.binding(() => txBufferRow.wanted !== undefined && txBufferRow.wanted !== null
                                                            ? String(Math.round(txBufferRow.wanted)) : "")
                                }
                            }
                            Label { text: "ms"; color: Theme.dim }
                        }
                    }

                    // StyXmtr: what each radio keeps too, but works only in StyXmtr or through the
                    // LO frequency it gives the Pluto, under a heading of its own like the Pluto group.
                    Label {
                        objectName: "styxmtrGroupHeading"
                        text: qsTr("StyXmtr")
                        color: Theme.text
                        font.bold: true
                        font.pixelSize: 13 // as the page title: above the 12 px subheadings
                        topPadding: 16
                    }
                    Label { visible: !dialog.web; text: qsTr("Bänder und Konverter"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        objectName: "band"
                        visible: !dialog.web // it says its frequencies itself
                        hint: qsTr("Konverter-LO: leer = kein Konverter. QO-100-LNB: Oszillator wie aufgedruckt (meist 9750, auch 10000 oder 10600 MHz). Leer = %1 MHz (Konfiguration). Bakensuche nur ±600 kHz, anderer LO-Typ hier eintragen. QO-100-TX: Oszillator eines Aufwärtsmischers für 2 m oder 70 cm (z. B. 1968 MHz), leer = Pluto sendet auf 2400 MHz. Verbindet kurz neu.")
                              .arg(String(Math.round(dialog.radio.configLnbMhz)))
                        GridLayout {
                            objectName: "bandTable"
                            columns: 3
                            columnSpacing: 14
                            rowSpacing: 4
                            Label { text: qsTr("Band"); color: Theme.dim; font.pixelSize: 12 }
                            Label { visible: !dialog.receiveOnly; text: qsTr("TX-Konverter (MHz)"); color: Theme.dim; font.pixelSize: 12 }
                            Label { text: qsTr("RX-Konverter (MHz)"); color: Theme.dim; font.pixelSize: 12 }
                            Repeater {
                                model: ["2m", "70cm", "23cm", "13cm"]
                                delegate: Label {
                                    required property string modelData
                                    required property int index
                                    Layout.row: index + 1
                                    Layout.column: 0
                                    text: modelData
                                    color: Theme.text
                                }
                            }
                            Repeater {
                                model: 8
                                delegate: TextField {
                                    required property int index
                                    visible: index % 2 === 1 || !dialog.receiveOnly
                                    Layout.row: Math.floor(index / 2) + 1
                                    Layout.column: index % 2 + 1
                                    implicitWidth: 120
                                    enabled: false
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Pluto empfängt und sendet direkt (ohne Konverter). Transverter folgen später")
                                }
                            }
                            Label { Layout.row: 5; Layout.column: 0; text: qsTr("13cm/3cm (QO-100)"); color: Theme.text }
                            TextField {
                                objectName: "txConverterField"
                                visible: !dialog.receiveOnly
                                Layout.row: 5
                                Layout.column: 1
                                implicitWidth: 120
                                horizontalAlignment: Text.AlignRight
                                text: dialog.radio.txConverterMhz !== undefined && dialog.radio.txConverterMhz !== null
                                      ? String(Number(dialog.radio.txConverterMhz)).replace(".", Theme.locale.decimalPoint) : ""
                                validator: RegularExpressionValidator { regularExpression: /^$|^\d{4}([.,]\d{1,6})?$/ }
                                onEditingFinished: {
                                    const raw = text.trim().replace(",", ".")
                                    dialog.radio.txConverterMhz = raw === "" ? "" : Number(raw)
                                }
                            }
                            TextField {
                                id: lnbField
                                objectName: "lnbField"
                                Layout.row: 5
                                Layout.column: 2
                                implicitWidth: 120
                                horizontalAlignment: Text.AlignRight
                                placeholderText: String(Math.round(dialog.radio.configLnbMhz))
                                text: dialog.radio.lnbMhz !== undefined && dialog.radio.lnbMhz !== null
                                      ? String(Number(dialog.radio.lnbMhz)).replace(".", Theme.locale.decimalPoint) : ""
                                validator: RegularExpressionValidator { regularExpression: /^$|^\d{4,5}([.,]\d{1,6})?$/ }
                                onEditingFinished: {
                                    const raw = text.trim().replace(",", ".")
                                    dialog.radio.lnbMhz = raw === "" ? "" : Number(raw)
                                }
                            }
                        }
                    }

                    // Offset compensation (as in SDR Console): fixed correction for
                    // receive and transmit, each with a check box.
                    Label { visible: !dialog.web; text: qsTr("Offset-Kompensation"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        visible: !dialog.web
                        hint: qsTr("Ausgleich fester Frequenzfehler (−100000 bis +100000 Hz). RX-Offset: Bake 500 Hz zu tief = +500. TX-Offset: Signal 300 Hz zu hoch = −300. TX sofort wirksam, RX verbindet kurz neu.")
                        GridLayout {
                            columns: 3
                            columnSpacing: 8
                            rowSpacing: 4
                            Repeater {
                                model: [
                                    { key: "rx", text: qsTr("RX-Offset") },
                                    { key: "tx", text: qsTr("TX-Offset") }
                                ]
                                delegate: RowLayout {
                                    id: offsetRow
                                    required property var modelData
                                    readonly property string onKey: modelData.key + "OffsetOn"
                                    readonly property string hzKey: modelData.key + "OffsetHz"
                                    visible: modelData.key === "rx" || !dialog.receiveOnly
                                    Layout.columnSpan: 3
                                    spacing: 8
                                    CheckBox {
                                        objectName: offsetRow.modelData.key + "OffsetOn"
                                        text: offsetRow.modelData.text
                                        Layout.preferredWidth: 110
                                        checked: !!dialog.radio[offsetRow.onKey]
                                        onToggled: dialog.radio[offsetRow.onKey] = checked
                                    }
                                    TextField {
                                        objectName: offsetRow.modelData.key + "OffsetHz"
                                        implicitWidth: 120
                                        horizontalAlignment: Text.AlignRight
                                        placeholderText: "0"
                                        readonly property int stored: dialog.radio[offsetRow.hzKey] || 0
                                        text: stored === 0 ? "" : (stored > 0 ? "+" : "") + String(stored)
                                        validator: RegularExpressionValidator { regularExpression: /^$|^[+\-−]?\d{1,6}$/ }
                                        onEditingFinished: {
                                            const raw = text.trim().replace("−", "-").replace("+", "")
                                            dialog.radio[offsetRow.hzKey] = raw === "" || raw === "-" ? 0 : Number(raw)
                                            text = Qt.binding(() => stored === 0 ? "" : (stored > 0 ? "+" : "") + String(stored))
                                        }
                                    }
                                    Label { text: "Hz"; color: Theme.dim }
                                }
                            }
                        }
                    }

                    // Beacon correction: for stations whose Pluto and LNB are locked
                    // to a GPS reference. On by default.
                    Label { visible: !dialog.web; text: qsTr("Bakenkorrektur"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        objectName: "beaconCorrectionRow"
                        visible: !dialog.web
                        hint: qsTr("Ab Werk an: gleicht die LNB-Drift per Bakenmessung aus (Empfang und Wasserfall). Mit GPS-Referenz nicht nötig. Ohne Haken keine Frequenzverschiebung durch Fehlrastung. Baken-Sync. zeigt den Versatz weiter, S9-Bezug und MM-Bake bleiben. Gilt sofort.")
                        CheckBox {
                            objectName: "beaconCorrection"
                            text: qsTr("Bakenkorrektur")
                            checked: dialog.radio.beaconCorrection
                            onToggled: dialog.radio.beaconCorrection = checked
                        }
                    }

                    // Level reference without a beacon: S9 = -93 dBm per IARU Region 1
                    // from 144 MHz, the Pluto level via an unverified nominal value; the
                    // correction compensates for the individual device.
                    Label { text: qsTr("Pegel ohne Bake"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        hint: dialog.web
                              ? qsTr("S-Meter-Korrektur für den Web-SDR. KiwiSDR und UberSDR melden ihren Pegel in dBm, StyXmtr rechnet ihn nach IARU Region 1 in S-Stufen um. OpenWebRX ist nicht geeicht, dort ist die Anzeige nur ein Anhalt. Zeigt es bei bekanntem Signal zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.")
                              : dialog.airspy
                              ? qsTr("S-Meter-Korrektur für alles ohne Bake. Nach IARU Region 1 ist S9 bis 30 MHz −73 dBm, ab 144 MHz −93 dBm. Der Bezug stammt vom Pluto, beim Airspy ist die Anzeige deshalb nur ein Anhalt. Mit einem bekannten Signal einstellen. Zeigt es zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.")
                              : dialog.usbReceiver
                              ? qsTr("S-Meter-Korrektur für alles ohne Bake (S9 = −93 dBm nach IARU Region 1). Der Bezug stammt vom Pluto, beim Stick ist die Anzeige deshalb nur ein Anhalt. Mit einem bekannten Signal einstellen. Zeigt es zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.")
                              : qsTr("S-Meter-Korrektur für 2 m bis 13 cm (keine Bake, S9 = −93 dBm nach IARU Region 1). Der Pegel wird aus HF-Verstärkung und einem Pluto-Nennwert geschätzt (nicht nachgemessen). Zeigt es bei bekanntem Signal zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.")
                        RowLayout {
                            id: levelOffsetRow
                            spacing: 8
                            readonly property var current: dialog.radio.rx ? dialog.radio.rx.level_offset_db : undefined
                            TextField {
                                objectName: "levelOffsetField"
                                implicitWidth: 120
                                horizontalAlignment: Text.AlignRight
                                enabled: dialog.radio.connected && levelOffsetRow.current !== undefined
                                text: levelOffsetRow.current !== undefined
                                      ? Theme.num(levelOffsetRow.current, 1) : ""
                                validator: RegularExpressionValidator { regularExpression: /^[-+]?\d{1,2}([.,]\d)?$/ }
                                onEditingFinished: {
                                    const raw = text.trim().replace(",", ".")
                                    if (raw !== "")
                                        dialog.radio.setRx("level_offset_db", Number(raw))
                                    text = Qt.binding(() => levelOffsetRow.current !== undefined
                                                            ? Theme.num(levelOffsetRow.current, 1) : "")
                                }
                            }
                            Label { text: "dB"; color: Theme.dim }
                        }
                    }

                    // All radios: what is the same for every radio, at the end of the page.
                    Label {
                        objectName: "allRadiosGroupHeading"
                        text: qsTr("Radio-Übergreifend")
                        color: Theme.text
                        font.bold: true
                        font.pixelSize: 13 // as the group headings above
                        topPadding: 16
                    }
                    // Weak computers: one button that sets the least load. The label
                    // "Preset" is the same in every language.
                    Label { text: qsTr("Leistungsschwache Rechner"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        objectName: "lowLoadRow"
                        hint: qsTr("Stellt StyXmtr auf die geringste Rechenlast: Abtastrate 0,768 MS/s, Resolution coarse, alle Memory-Receiver aus, QTOC-Decode aus, Transcription, CW Decoder, HamDRM, ALT-Modem und Mic NR aus, Sendepuffer 500 ms (mehr Verzögerung beim Senden). Verbindet kurz neu. Zurück: die Werte von Hand wieder einstellen. RADE braucht zusätzlich Rechenleistung.")
                        Button {
                            objectName: "lowLoadPreset"
                            text: "Preset"
                            onClicked: dialog.radio.applyLowLoadPreset()
                        }
                    }

                    // The station's callsign: the measuring frame of QTOC carries it.
                    // Empty: the registered callsign serves, if there is one.
                    Label { text: qsTr("Rufzeichen"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        hint: qsTr("Rufzeichen (3–10 Zeichen: A–Z, 0–9, / und -). Wird im QTOC-Messsignal mitgesendet, damit StyXmtr das eigene Echo erkennt. Leer = registriertes Rufzeichen.")
                        ColumnLayout {
                            spacing: 4
                            TextField {
                                id: callsignField
                                objectName: "stationCallsignField"
                                implicitWidth: 150
                                placeholderText: dialog.radio.txCallsign
                                text: dialog.radio.stationCallsign
                                font.capitalization: Font.AllUppercase
                                validator: RegularExpressionValidator { regularExpression: /^$|^[A-Za-z0-9\/-]{3,10}$/ }
                                onEditingFinished: {
                                    callsignError.text = dialog.radio.setStationCallsign(text)
                                    text = Qt.binding(() => dialog.radio.stationCallsign)
                                }
                            }
                            Label {
                                id: callsignError
                                visible: text !== ""
                                color: Theme.warn
                            }
                        }
                    }

                    // PTT timer: one limit for every transmission. 0 = no limit at all.
                    Label { visible: !dialog.receiveOnly; text: qsTr("PTT-Timer"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        visible: !dialog.receiveOnly
                        objectName: "pttMaxRow"
                        hint: qsTr("PTT-Timer: max. Sendedauer am Stück (Standard 5 min, höchstens 15), gilt für alle PTT-Quellen. Restzeit im Balken PTT unter Instrumente. 0 = aus, dann keine Überwachung mehr. Gilt sofort.")
                        RowLayout {
                            spacing: 8
                            SpinBox {
                                objectName: "pttMaxMinutes"
                                from: 0
                                to: 15
                                value: dialog.radio.pttMaxMinutes
                                onValueModified: dialog.radio.pttMaxMinutes = value
                            }
                            Label { text: "min"; color: Theme.dim }
                        }
                    }

                    // FM deviation for transmit and receive, here rather than in the
                    // Receive area: +-2.5 kHz in the 12.5 kHz raster according to the
                    // DARC band plan, +-5 kHz for 16K0F3E.
                    Label { text: qsTr("FM-Hub"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        hint: qsTr("N-FM-Hub: ±2,5 kHz (12,5-kHz-Raster, Bandplan) oder ±5 kHz (16K0F3E). Gilt sofort.")
                        ComboBox {
                            objectName: "fmDeviationChoice"
                            implicitWidth: 120
                            readonly property var keys: [2500, 5000]
                            model: ["±2,5 kHz", "±5 kHz"]
                            currentIndex: dialog.radio.rx ? keys.indexOf(Number(dialog.radio.rx.fm_deviation)) : -1
                            enabled: dialog.radio.connected && !!dialog.radio.rx && dialog.radio.rx.fm_deviation !== undefined
                            onActivated: index => dialog.radio.setRx("fm_deviation", keys[index])
                        }
                    }

                    // FreeDV across the whole NB transponder: at the very bottom, off by
                    // default.
                    Label { objectName: "freedvHeading"; visible: !dialog.web; text: qsTr("FreeDV"); color: Theme.text; font.bold: true; topPadding: 8 }
                    HintRow {
                        visible: !dialog.web // needs I/Q
                        objectName: "radeWholeNbRow"
                        hint: qsTr("RADE/RADE V2: FreeDV nur im DIGI-Bereich (10489,580–10489,650 MHz), sonst USB. Mit Haken im ganzen NB-Transponder (10489,500–10490,000 MHz), ohne Sprung auf die Anruffrequenz 10489,640 MHz. Ab Werk aus.")
                        CheckBox {
                            objectName: "radeWholeNb"
                            text: qsTr("FreeDV auf dem ganzen NB-Transponder")
                            checked: dialog.radio.radeWholeNb
                            onToggled: dialog.radio.radeWholeNb = checked
                        }
                    }
                }
            }

            // -- IO control ------------------------------------------------------
            // The relays of the USB modules with a CH340 or an ATtiny45 follow the PTT, the
            // connection to the Pluto or a GPO button, any number of modules in one table. Without a
            // relay the PlutoDVB2 firmware keys based on the power, as before.
            SettingsPage {
                id: pttPage
                objectName: "pttPage"
                // In a narrow window the table scrolls sideways instead of being cut off.
                contentWidth: Math.max(availableWidth, relayTable.tableWidth)
                function refresh() {
                    relayTable.search()
                    dialog.radio.footSwitch.refreshPorts()
                }
                onVisibleChanged: if (visible) refresh()

                ColumnLayout {
                    width: pttPage.contentWidth
                    spacing: 8
                    Label { text: qsTr("USB-Relais (CH340, TINY45)"); color: Theme.text; font.bold: true }
                    Label {
                        objectName: "relayHint"
                        Layout.fillWidth: true
                        Layout.maximumWidth: 900
                        wrapMode: Text.WordWrap
                        color: Theme.dim
                        font.pixelSize: 12
                        text: qsTr("Haken bei „Aktiv“: StyXmtr schaltet das Modul, auch mehrere zugleich. Jedes Relais folgt PTT, CONNECT oder einer Taste GPO 1 bis GPO 8, mit eigener Verzögerung. PTT: Zeit vom Anzug bis zur Leistung, mindestens 30 ms, Abfall nach dem Senden, nie unter HF. CONNECT: Zeit vom Verbinden mit dem Pluto bis zum Anzug, Abfall beim Trennen. GPO: Zeit vom Tastendruck bis zum Anzug, auch ohne Pluto; die Gruppe GPO legen Sie unter Darstellung oder User-Btn in eine Spalte. Fehlt ein Modul mit PTT-Relais, sendet StyXmtr nicht. „Prüfen“: 0,5 s Anzug ohne Senden, nur Relais, die gerade nicht in Betrieb sind. Im Netz (StyXmtr-Bridge) gilt eine eigene Liste mit den Modulen am Rechner des Dienstes, etwa am Raspberry Pi. Dort schalten sie PTT, CONNECT und GPO; die GPO-Tasten schalten dann nur Module am Rechner des Dienstes, und die fallen ab, wenn die Verbindung endet.")
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 900
                        wrapMode: Text.WordWrap
                        color: Theme.warn
                        font.pixelSize: 12
                        text: qsTr("Nach einem Absturz bleiben angezogene Relais bis zum USB-Trennen angezogen, Pluto stumm.")
                    }
                    RelayTable {
                        id: relayTable
                        objectName: "relayTable"
                        Layout.fillWidth: true
                        Layout.maximumWidth: 900
                        radio: dialog.radio
                        onRowsBuilt: dialog.watchControls()
                    }

                    // -- Foot switch ---------------------------------------------
                    // CTS, DSR or DCD of an FTDI adapter as PTT input.
                    Label {
                        visible: !dialog.receiveOnly
                        text: qsTr("Fußschalter (serieller Eingang)")
                        color: Theme.text; font.bold: true
                        topPadding: 8
                    }
                    HintRow {
                        id: footRow
                        visible: !dialog.receiveOnly
                        readonly property var foot: dialog.radio.footSwitch
                        hint: qsTr("Fußschalter (FTDI-Adapter) wie PTT. Anschluss: RTS–CTS (Pin 7/8) oder DTR–DSR (Pin 4/6), TTL: CTS auf Masse. RTS/DTR sind Ausgänge, beide auf „an“. Halten = sendet solange gedrückt, Rastend = Umschalten pro Tritt. Ende spätestens mit PTT-Timer (Radio). Beim Start erst nach Loslassen. Auch bei RemoteRig.")
                        CheckBox {
                            objectName: "footSwitchEnabled"
                            text: qsTr("PTT über Fußschalter")
                            checked: footRow.foot.port !== ""
                            onToggled: footRow.foot.port = checked ? "auto" : ""
                        }
                        GridLayout {
                            columns: 3
                            columnSpacing: 10
                            enabled: footRow.foot.port !== ""
                            Label { text: qsTr("Schnittstelle"); color: Theme.dim }
                            ComboBox {
                                objectName: "footSwitchPort"
                                Layout.preferredWidth: 200
                                editable: true
                                model: [qsTr("Automatisch")].concat(footRow.foot.ports)
                                currentIndex: footRow.foot.port === "auto" || footRow.foot.port === "" ? 0
                                              : footRow.foot.ports.indexOf(footRow.foot.port) + 1
                                Component.onCompleted: if (currentIndex < 0) editText = footRow.foot.port
                                onActivated: index => footRow.foot.port = index === 0 ? "auto" : footRow.foot.ports[index - 1]
                                onAccepted: {
                                    const text = editText.trim()
                                    footRow.foot.port = text === "" || text === qsTr("Automatisch") ? "auto" : text
                                }
                            }
                            Button {
                                text: qsTr("Suchen")
                                onClicked: footRow.foot.refreshPorts()
                            }
                            Label { text: qsTr("Leitung"); color: Theme.dim }
                            ComboBox {
                                objectName: "footSwitchLine"
                                Layout.preferredWidth: 200
                                model: [{ value: "cts", text: "CTS" }, { value: "dsr", text: "DSR" },
                                        { value: "dcd", text: "DCD" }]
                                textRole: "text"
                                valueRole: "value"
                                currentIndex: dialog.indexIn(model, footRow.foot.line)
                                onActivated: footRow.foot.line = currentValue
                            }
                            Item { width: 1; height: 1 }
                            Label { text: qsTr("Verhalten"); color: Theme.dim }
                            ComboBox {
                                objectName: "footSwitchMode"
                                Layout.preferredWidth: 200
                                model: [{ value: "hold", text: qsTr("Halten") }, { value: "toggle", text: qsTr("Rastend") }]
                                textRole: "text"
                                valueRole: "value"
                                currentIndex: dialog.indexIn(model, footRow.foot.mode)
                                onActivated: footRow.foot.mode = currentValue
                            }
                            Item { width: 1; height: 1 }
                        }
                        CheckBox {
                            objectName: "footSwitchInverted"
                            enabled: footRow.foot.port !== ""
                            text: qsTr("Umkehren (Schalter mit Öffner)")
                            checked: footRow.foot.inverted
                            onToggled: footRow.foot.inverted = checked
                        }
                        // Live, so that the wiring can be checked without a Pluto.
                        Label {
                            objectName: "footSwitchState"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: footRow.foot.port !== ""
                            font.pixelSize: 12
                            color: !footRow.foot.present ? Theme.warn
                                   : footRow.foot.pressed ? Theme.good : Theme.dim
                            text: !footRow.foot.present
                                  ? (footRow.foot.problem !== "" ? footRow.foot.problem : qsTr("Suche den Adapter …"))
                                  : qsTr("%1: Schalter %2").arg(footRow.foot.openedPort)
                                        .arg(footRow.foot.pressed ? qsTr("gedrückt") : qsTr("offen"))
                                    + (footRow.foot.waitingForRelease ? "  ·  " + qsTr("erst loslassen") : "")
                                    + (footRow.foot.timedOut ? "  ·  " + qsTr("vom PTT-Timer zurückgenommen") : "")
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: footRow.foot.port !== ""
                            color: Theme.dim
                            font.pixelSize: 12
                            text: footRow.foot.ftdiPorts.length === 0 ? qsTr("Kein FTDI-Adapter gefunden.")
                                  : qsTr("FTDI: %1").arg(footRow.foot.ftdiPorts.join(", "))
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Interfaces ----------------------------------------------------
            SettingsPage {
                id: interfacesPage
                objectName: "interfacesPage"
                ColumnLayout {
                    width: interfacesPage.availableWidth
                    spacing: 8
                    HintRow {
                        hintColor: dialog.cat.error ? Theme.warn : Theme.dim
                        hint: dialog.cat.error ? dialog.cat.error
                            : qsTr("WSJT-X-Einstellung: Hamlib NET rigctl, 127.0.0.1:%1, PTT CAT, Mode Data/Pkt, Split None.").arg(dialog.cat.port || 4532)
                        CheckBox {
                            text: qsTr("rigctld-Ausgang auf Port %1").arg(dialog.cat.port || 4532)
                            checked: !!dialog.cat.running
                            onToggled: dialog.radio.setRigctld(checked, dialog.cat.port || 4532)
                        }
                    }
                    HintRow {
                        id: tciRow
                        readonly property int port: dialog.tci.port || 50001
                        hintColor: dialog.tci.error ? Theme.warn : Theme.dim
                        hint: dialog.tci.error ? dialog.tci.error
                            : qsTr("Steuerung und Ton ohne virtuelle Soundkarte, nur für Programme auf diesem PC. WSJT-X-Einstellung: TCI Client RX1, 127.0.0.1:%1, PTT CAT, Mode Data/Pkt, Split None, Use TCI Audio.").arg(port)
                        CheckBox {
                            objectName: "tciEnabled"
                            text: qsTr("TCI-Server")
                            checked: !!dialog.tci.running
                            onToggled: {
                                dialog.radio.setTci(checked, tciRow.port)
                                // The port may be taken: show what is, not what was clicked.
                                checked = Qt.binding(() => !!dialog.tci.running)
                            }
                        }
                        RowLayout {
                            spacing: 8
                            Label { text: qsTr("Port"); color: Theme.dim }
                            TextField {
                                objectName: "tciPortField"
                                implicitWidth: 120
                                horizontalAlignment: Text.AlignRight
                                text: String(tciRow.port)
                                validator: RegularExpressionValidator { regularExpression: /^\d{4,5}$/ }
                                onEditingFinished: {
                                    const wanted = Number(text)
                                    if (wanted >= 1024 && wanted <= 65535 && wanted !== tciRow.port)
                                        dialog.radio.setTci(!!dialog.tci.running || !!dialog.tci.error, wanted)
                                    text = Qt.binding(() => String(tciRow.port))
                                }
                            }
                        }
                    }
                    // Levels of the TCI audio; above 0 dB on transmit the hint becomes a warning.
                    HintRow {
                        objectName: "tciLevelRow"
                        hintColor: dialog.radio.tciTxDb > 0 ? Theme.warn : Theme.dim
                        hint: qsTr("Pegel des Tons über TCI: RX zum Programm, TX vom Programm (−30 bis +12 dB, Standard 0 dB). Über Vollausschlag wird begrenzt. TX über 0 dB verzerrt schnell und macht das Signal breit: nur anheben, wenn das Programm zu leise liefert.")
                        DataLevelRow { radio: dialog.radio; prop: "tciRxDb"; fieldName: "tciRxDb"; label: qsTr("RX-Pegel") }
                        DataLevelRow { radio: dialog.radio; prop: "tciTxDb"; fieldName: "tciTxDb"; label: qsTr("TX-Pegel") }
                    }
                    HintRow {
                        id: shareHint
                        objectName: "shareRow"
                        hintColor: dialog.share.error ? Theme.warn : Theme.dim
                        hint: dialog.share.error ? dialog.share.error
                            : qsTr("LogRunner: TRX-Steuerung Pluto (PlutoTRX rechnet im Netz), Adresse und Schlüssel von hier, zuletzt tastende Station hat die PTT.")
                        CheckBox {
                            text: qsTr("Rig für LogRunner freigeben")
                            checked: !!dialog.share.enabled
                            onToggled: dialog.radio.setShare(checked)
                        }
                        GridLayout {
                            columns: 2
                            columnSpacing: 10
                            visible: !!dialog.share.running
                            // Within the left column, so that the explanation lines up with the others.
                            Layout.preferredWidth: shareHint.leftWidth
                            Layout.maximumWidth: shareHint.leftWidth
                            Label { text: qsTr("Adresse"); color: Theme.dim }
                            TextField {
                                readOnly: true
                                selectByMouse: true
                                Layout.fillWidth: true
                                text: (dialog.share.host || "127.0.0.1") + ":" + (dialog.share.port || 52100)
                            }
                            Label { text: qsTr("Schlüssel"); color: Theme.dim }
                            TextField {
                                objectName: "shareToken"
                                readOnly: true
                                selectByMouse: true
                                Layout.fillWidth: true
                                text: dialog.share.token || ""
                            }
                        }
                    }
                    // RigMirror: the state of the rig, public on the web. What becomes public
                    // stands next to the switch, before anything is switched on.
                    HintRow {
                        id: mirrorRow
                        objectName: "rigMirrorRow"
                        readonly property var mirror: dialog.radio.rigMirror
                        visible: mirror.available
                        readonly property string stateText: {
                            switch (mirror.state) {
                            case "unpaired": return qsTr("Nicht gekoppelt")
                            case "off": return qsTr("Gekoppelt, ausgeschaltet")
                            case "starting": return qsTr("Verbindet …")
                            case "online": return qsTr("Verbunden, das Gerät ist öffentlich sichtbar")
                            case "disconnected": return qsTr("Offline: kein Radio verbunden")
                            case "simulated": return qsTr("Offline: simulierter Transponder")
                            case "playback": return qsTr("Offline: I/Q-Wiedergabe")
                            case "band": return qsTr("Offline: außerhalb der gezeigten Bänder oder WFM")
                            case "waiting": return qsTr("Wartet: ein anderes StyXmtr meldet dieses Gerät gerade")
                            case "rejected": return qsTr("Fehler: RigMirror nimmt die Meldung nicht an")
                            case "key": return qsTr("Angehalten: Schlüssel ungültig oder gesperrt, bitte neu koppeln")
                            case "deleted": return qsTr("Angehalten: das Gerät ist im RigMirror-Konto gelöscht, bitte neu koppeln")
                            case "rate": return qsTr("Pause: zu viele Meldungen")
                            case "offline": return qsTr("Fehler: rigmirror.de ist nicht erreichbar, neuer Versuch folgt")
                            case "http": return qsTr("Fehler: rigmirror.de antwortet nicht wie erwartet, neuer Versuch folgt")
                            default: return ""
                            }
                        }
                        readonly property bool stateBad: ["rejected", "key", "deleted", "rate", "offline", "http"]
                                                         .indexOf(mirror.state) >= 0
                        readonly property bool needsCode: !mirror.paired || mirror.state === "key" || mirror.state === "deleted"
                        hint: qsTr("Zeigt Ihr Funkgerät live und für alle sichtbar auf rigmirror.de. Öffentlich werden das Rufzeichen Ihres RigMirror-Kontos, Frequenz, Band, Betriebsart, Senden oder Empfang, VFO, Split, RIT, XIT, Filter, AGC, NR, Notch, S-Meter, S/N und Bake. Daran sieht jeder auch, wann Sie an der Station sind. RigMirror kann nichts bedienen. Gezeigt werden nur QO-100, 2 m, 70 cm, 23 cm und 13 cm, WFM nie.")
                        warning: {
                            if (mirror.revokeByHand)
                                return qsTr("Getrennt, aber rigmirror.de hat das nicht bestätigt. Sperren Sie den Schlüssel bitte in Ihrem RigMirror-Konto.")
                            switch (mirror.pairError) {
                            case "code": return qsTr("Der Code hat sechs Zeichen, Buchstaben und Ziffern ohne I, O, 0 und 1.")
                            case "unknown": return qsTr("Der Code ist falsch oder abgelaufen.")
                            case "rate": return qsTr("Zu viele Versuche. Bitte warten Sie eine Minute.")
                            case "offline": return qsTr("rigmirror.de ist nicht erreichbar.")
                            case "http": return qsTr("rigmirror.de antwortet nicht wie erwartet.")
                            case "file": return qsTr("Der Schlüssel ließ sich nicht speichern.")
                            default: return ""
                            }
                        }
                        CheckBox {
                            objectName: "rigMirrorEnabled"
                            text: "RigMirror"
                            enabled: mirrorRow.mirror.paired
                            checked: mirrorRow.mirror.enabled
                            onToggled: mirrorRow.mirror.enabled = checked
                        }
                        Label {
                            objectName: "rigMirrorState"
                            Layout.fillWidth: true
                            Layout.maximumWidth: mirrorRow.leftWidth
                            wrapMode: Text.WordWrap
                            font.pixelSize: 12
                            color: mirrorRow.stateBad ? Theme.warn : Theme.dim
                            text: mirrorRow.stateText
                        }
                        GridLayout {
                            columns: 3
                            columnSpacing: 10
                            Label { visible: mirrorRow.needsCode; text: qsTr("Name im Konto"); color: Theme.dim }
                            TextField {
                                id: mirrorName
                                objectName: "rigMirrorName"
                                // Goes along with "Koppeln".
                                readonly property bool appliedByButton: true
                                visible: mirrorRow.needsCode
                                Layout.columnSpan: 2
                                implicitWidth: 160
                                maximumLength: 40
                                text: mirrorRow.mirror.deviceName
                            }
                            Label { visible: mirrorRow.needsCode; text: qsTr("Code"); color: Theme.dim }
                            TextField {
                                id: mirrorCode
                                objectName: "rigMirrorCode"
                                readonly property bool appliedByButton: true
                                visible: mirrorRow.needsCode
                                implicitWidth: 160
                                maximumLength: 12
                                onAccepted: if (mirrorPair.enabled) mirrorPair.clicked()
                            }
                            Button {
                                id: mirrorPair
                                objectName: "rigMirrorPair"
                                visible: mirrorRow.needsCode
                                enabled: !mirrorRow.mirror.pairing && mirrorCode.text.trim() !== ""
                                text: qsTr("Koppeln")
                                onClicked: {
                                    mirrorRow.mirror.deviceName = mirrorName.text
                                    mirrorRow.mirror.pair(mirrorCode.text)
                                }
                            }
                            Label { visible: mirrorRow.mirror.paired; text: qsTr("Konto"); color: Theme.dim }
                            Label {
                                objectName: "rigMirrorCallsign"
                                visible: mirrorRow.mirror.paired
                                Layout.preferredWidth: 160
                                textFormat: Text.PlainText
                                color: Theme.text
                                text: mirrorRow.mirror.callsign || "–"
                            }
                            Button {
                                objectName: "rigMirrorUnpair"
                                visible: mirrorRow.mirror.paired
                                text: qsTr("Trennen")
                                onClicked: mirrorRow.mirror.unpair()
                            }
                        }
                        Connections {
                            target: mirrorRow.mirror
                            function onChanged() {
                                if (!mirrorRow.needsCode)
                                    mirrorCode.clear() // it is used up
                            }
                        }
                    }
                    HintRow {
                        objectName: "rigMirrorShareRow"
                        visible: dialog.radio.rigMirror.available
                        hint: qsTr("Nur mit Haken öffentlich. Die Leistung ist die am Pluto eingestellte, nicht die hinter der Endstufe. Ohne den zweiten VFO fehlt bei Split auch die Sendefrequenz. Den Code erhalten Sie auf rigmirror.de, wenn Sie dort das Gerät StyXmtr anlegen. Er gilt zehn Minuten.")
                        CheckBox {
                            objectName: "rigMirrorPower"
                            visible: !dialog.receiveOnly
                            text: qsTr("RigMirror: Leistung zeigen")
                            checked: dialog.radio.rigMirror.sharePower
                            onToggled: dialog.radio.rigMirror.sharePower = checked
                        }
                        CheckBox {
                            objectName: "rigMirrorTemperatures"
                            text: qsTr("RigMirror: Temperaturen zeigen")
                            checked: dialog.radio.rigMirror.shareTemperatures
                            onToggled: dialog.radio.rigMirror.shareTemperatures = checked
                        }
                        CheckBox {
                            objectName: "rigMirrorOtherVfo"
                            text: qsTr("RigMirror: zweiten VFO zeigen")
                            checked: dialog.radio.rigMirror.shareOtherVfo
                            onToggled: dialog.radio.rigMirror.shareOtherVfo = checked
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- MIDI ----------------------------------------------------------
            // Choose the input, choose the function, "Lernen" (learn), press or turn
            // on the controller. Assignments are listed below, the counting is switchable.
            SettingsPage {
                id: midiPage
                objectName: "midiPage"
                readonly property var midi: dialog.radio.midi
                onVisibleChanged: if (visible) midi.refreshInputs()
                function modeText(mode) {
                    switch (mode) {
                    case "button": return qsTr("Taste")
                    case "absolute": return qsTr("Regler (absolut)")
                    case "twos": return qsTr("Drehgeber 1/127")
                    case "offset64": return qsTr("Drehgeber 65/63")
                    case "signbit": return qsTr("Drehgeber 1/65")
                    default: return mode
                    }
                }

                ColumnLayout {
                    width: midiPage.availableWidth
                    spacing: 8
                    GridLayout {
                        columns: 2
                        columnSpacing: 10
                        Label { text: qsTr("Eingang"); color: Theme.dim }
                        ComboBox {
                            objectName: "midiInput"
                            Layout.preferredWidth: 375 // like the address fields under Radio
                            // A remembered input that is not plugged in right now stays visible.
                            model: {
                                const m = midiPage.midi
                                const list = [qsTr("Aus")].concat(m.inputs)
                                if (m.input !== "" && m.inputs.indexOf(m.input) < 0) {
                                    list.push(m.input)
                                }
                                return list
                            }
                            currentIndex: midiPage.midi.input === "" ? 0 : Math.max(0, model.indexOf(midiPage.midi.input))
                            onActivated: midiPage.midi.input = currentIndex === 0 ? "" : currentText
                        }
                        Label { text: qsTr("Ausgang"); color: Theme.dim }
                        ComboBox {
                            // For LEDs and light rings on the controller; control works without it too.
                            objectName: "midiOutput"
                            Layout.preferredWidth: 375
                            model: {
                                const m = midiPage.midi
                                const list = [qsTr("Aus")].concat(m.outputs)
                                if (m.output !== "" && m.outputs.indexOf(m.output) < 0) {
                                    list.push(m.output)
                                }
                                return list
                            }
                            currentIndex: midiPage.midi.output === "" ? 0 : Math.max(0, model.indexOf(midiPage.midi.output))
                            onActivated: midiPage.midi.output = currentIndex === 0 ? "" : currentText
                        }
                        Label { text: qsTr("Zuletzt"); color: Theme.dim }
                        Label {
                            objectName: "midiLast"
                            text: midiPage.midi.lastMessage || "–"
                            color: Theme.text
                        }
                    }
                    Label {
                        visible: midiPage.midi.problem !== ""
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.warn
                        font.pixelSize: 12
                        text: midiPage.midi.problem
                    }
                    Label {
                        visible: midiPage.midi.outputProblem !== ""
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.warn
                        font.pixelSize: 12
                        text: midiPage.midi.outputProblem
                    }

                    // Templates: a ready-made assignment with one click; your own are in
                    // ~/StyXmtr/midi. A template replaces the whole assignment.
                    Label { text: qsTr("Vorlage"); color: Theme.dim; Layout.topMargin: 6 }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        ComboBox {
                            id: templateBox
                            objectName: "midiTemplate"
                            readonly property bool appliedByButton: true // applied by the button next to it
                            Layout.fillWidth: true
                            model: [qsTr("Keine")].concat(midiPage.midi.templates)
                            currentIndex: Math.max(0, model.indexOf(midiPage.midi.templateName))
                        }
                        Button {
                            objectName: "midiApplyTemplate"
                            Layout.preferredWidth: 110
                            text: qsTr("Übernehmen")
                            enabled: templateBox.currentIndex > 0
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Belegung auf Vorlage zurücksetzen")
                            onClicked: midiPage.midi.applyTemplate(templateBox.currentText)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        TextField {
                            id: templateNameField
                            objectName: "midiTemplateName"
                            readonly property bool appliedByButton: true // applied by the button next to it, no confirmation prompt on close
                            Layout.fillWidth: true
                            placeholderText: qsTr("Name der eigenen Vorlage")
                        }
                        Button {
                            objectName: "midiSaveTemplate"
                            Layout.preferredWidth: 110
                            text: qsTr("Speichern")
                            enabled: templateNameField.text.trim() !== "" && midiPage.midi.bindings.length > 0
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Belegung als Vorlage speichern (%1)").arg(midiPage.midi.templateFolder)
                            onClicked: {
                                templateNote.text = midiPage.midi.saveTemplate(templateNameField.text)
                                if (templateNote.text === "") {
                                    templateNameField.text = ""
                                }
                            }
                        }
                    }
                    Label {
                        id: templateNote
                        objectName: "midiTemplateNote"
                        visible: text !== ""
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.warn
                        font.pixelSize: 12
                    }

                    HintRow {
                        hint: midiPage.midi.learning !== ""
                            ? qsTr("Am Controller: Taste drücken oder Regler nach rechts drehen …")
                            : qsTr("1. Funktion wählen. 2. „Lernen“. 3. Taste drücken oder Regler nach rechts drehen (ohne Wirkung auf StyXmtr).")
                        hintColor: midiPage.midi.learning !== "" ? Theme.accent : Theme.dim
                        Label { text: qsTr("Neue Belegung"); color: Theme.dim; Layout.topMargin: 6 }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ComboBox {
                                id: functionBox
                                objectName: "midiFunction"
                                readonly property bool appliedByButton: true // applied by the button next to it
                                Layout.fillWidth: true
                                textRole: "text"
                                valueRole: "id"
                                model: midiPage.midi.functions.map(f => ({ id: f.id, text: f.group + ": " + f.label }))
                            }
                            Button {
                                objectName: "midiLearn"
                                Layout.preferredWidth: 110 // the label changes, the width does not
                                text: midiPage.midi.learning !== "" ? qsTr("Abbrechen") : qsTr("Lernen")
                                onClicked: {
                                    if (midiPage.midi.learning !== "") {
                                        midiPage.midi.cancelLearn()
                                    } else {
                                        midiPage.midi.learn(functionBox.currentValue)
                                    }
                                }
                            }
                        }
                    }

                    Label { text: qsTr("Belegungen"); color: Theme.dim; Layout.topMargin: 6 }
                    Label {
                        visible: midiPage.midi.bindings.length === 0
                        text: qsTr("Noch nichts belegt.")
                        color: Theme.dim
                        font.pixelSize: 12
                    }
                    Repeater {
                        model: midiPage.midi.bindings
                        delegate: RowLayout {
                            id: row
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 6
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                color: Theme.text
                                text: row.modelData.label
                            }
                            Label {
                                Layout.preferredWidth: 120
                                color: Theme.dim
                                text: row.modelData.element
                            }
                            ComboBox {
                                Layout.preferredWidth: 170
                                textRole: "text"
                                valueRole: "value"
                                model: row.modelData.modes.map(m => ({ value: m, text: midiPage.modeText(m) }))
                                currentIndex: row.modelData.modes.indexOf(row.modelData.mode)
                                onActivated: i => midiPage.midi.setMode(row.index, valueAt(i))
                            }
                            Button {
                                text: qsTr("Entfernen")
                                onClicked: midiPage.midi.remove(row.index)
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Console -------------------------------------------------------
            // MX Creative Console without Logitech software: the nine image keys of
            // the page with the same images as on the keypad, the dialpad next to it.
            // Click an element, choose a function, "Zuweisen" (assign) - or "Lernen"
            // (learn) and press or turn on the device.
            SettingsPage {
                id: consolePage
                objectName: "consolePage"
                readonly property var con: dialog.radio.console
                onVisibleChanged: if (con) con.setViewing(visible)
                property int selected: 1 // the selected element (console::kKey1 ...)
                // Name, function and kind of the selected element.
                readonly property var picked: {
                    const keys = con.keys
                    for (let i = 0; i < keys.length; ++i) {
                        if (keys[i].element === selected) {
                            return { name: qsTr("Bildtaste %1, Seite %2").arg(i + 1).arg(con.page),
                                     fn: keys[i].function, encoder: false }
                        }
                    }
                    const dial = con.dial
                    for (let j = 0; j < dial.length; ++j) {
                        if (dial[j].element === selected) {
                            return { name: qsTr("Dialpad: %1").arg(dial[j].name), fn: dial[j].function,
                                     encoder: dial[j].encoder }
                        }
                    }
                    return { name: "", fn: "", encoder: false }
                }
                // What was last pressed or turned on the device (lights up briefly).
                property int flashed: 0
                Timer {
                    id: flashTimer
                    interval: 700
                    onTriggered: consolePage.flashed = 0
                }
                Connections {
                    target: consolePage.con
                    function onTouched(element) {
                        consolePage.flashed = element
                        flashTimer.restart()
                        // Do not change the selection while learning; the page keys cannot be assigned.
                        if (consolePage.con.learning === "" && element !== 10 && element !== 11) {
                            consolePage.selected = element
                        }
                    }
                }
                // The function that "Zuweisen" or "Lernen" takes.
                property string chosen: ""
                // Set later: otherwise "enabled" of the assign button creates a binding loop.
                onPickedChanged: Qt.callLater(() => chosen = picked.fn)
                // What fits the selected element: rotary functions for encoders, key functions for keys.
                readonly property var offered: con.functions.filter(f => picked.encoder ? f.relative : f.button)
                // In the submenu without the group name: "Betriebsart USB" becomes "USB".
                function shortLabel(f) {
                    return f.label.startsWith(f.group + " ") ? f.label.substring(f.group.length + 1) : f.label
                }
                function chosenText() {
                    const f = offered.find(x => x.id === chosen)
                    return f ? f.group + " › " + shortLabel(f) : qsTr("– frei –")
                }

                ColumnLayout {
                    width: consolePage.availableWidth
                    spacing: 8
                    CheckBox {
                        objectName: "consoleEnabled"
                        text: qsTr("Direktanbindung MX Creative Console (ohne Logi Options+)")
                        checked: consolePage.con.enabled
                        onToggled: consolePage.con.enabled = checked
                    }
                    GridLayout {
                        columns: 2
                        columnSpacing: 10
                        Label { text: qsTr("Keypad"); color: Theme.dim }
                        Label {
                            objectName: "consoleKeypad"
                            color: consolePage.con.keypad ? Theme.text : Theme.dim
                            text: consolePage.con.keypad ? qsTr("● verbunden") : qsTr("○ nicht gefunden")
                        }
                        Label { text: qsTr("Dialpad"); color: Theme.dim }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: consolePage.con.dialpad ? Theme.text : Theme.dim
                            text: consolePage.con.dialpad ? qsTr("● verbunden")
                                  : qsTr("○ Nicht gefunden. Einmal über Bluetooth-Einstellungen koppeln")
                        }
                        Label { text: qsTr("Zuletzt"); color: Theme.dim }
                        Label {
                            objectName: "consoleLast"
                            text: consolePage.con.lastEvent || "–"
                            color: Theme.text
                        }
                    }
                    // Options+ and StyXmtr never on the device at the same time.
                    RowLayout {
                        visible: consolePage.con.enabled && consolePage.con.optionsPlus
                        Layout.fillWidth: true
                        spacing: 10
                        Label {
                            objectName: "consoleOptionsPlus"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.warn
                            font.pixelSize: 12
                            text: qsTr("Options+ läuft im Hintergrund weiter und blockiert die Konsole für StyXmtr. Entweder Options+ anhalten (StyXmtr übernimmt) oder den Haken oben abnehmen. Nach einem Neustart startet Options+ wieder.")
                        }
                        Button {
                            objectName: "consoleStopOptionsPlus"
                            text: qsTr("Options+ anhalten")
                            onClicked: consolePage.con.stopOptionsPlus()
                        }
                    }
                    Label {
                        visible: consolePage.con.problem !== ""
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.warn
                        font.pixelSize: 12
                        text: consolePage.con.problem
                    }

                    // Templates: factory defaults and your own from ~/StyXmtr/console.
                    Label { text: qsTr("Vorlage"); color: Theme.dim; Layout.topMargin: 6 }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        ComboBox {
                            id: consoleTemplateBox
                            objectName: "consoleTemplate"
                            readonly property bool appliedByButton: true // applied by the button next to it
                            Layout.fillWidth: true
                            model: consolePage.con.templates
                            currentIndex: Math.max(0, model.indexOf(consolePage.con.templateName))
                        }
                        Button {
                            objectName: "consoleApplyTemplate"
                            Layout.preferredWidth: 110
                            text: qsTr("Übernehmen")
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Vorlage laden (ersetzt alles)")
                            onClicked: consolePage.con.applyTemplate(consoleTemplateBox.currentText)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        TextField {
                            id: consoleTemplateName
                            objectName: "consoleTemplateName"
                            readonly property bool appliedByButton: true // applied by the button next to it, no confirmation prompt on close
                            Layout.fillWidth: true
                            placeholderText: qsTr("Name der eigenen Vorlage")
                            // Prefilled with the applied own template: change it, then
                            // "Speichern" (save) is enough. The factory assignment cannot
                            // be overwritten, there the field stays empty.
                            function prefill() {
                                const name = consolePage.con.templateName
                                text = name === consolePage.con.templates[0] ? "" : name
                            }
                            Component.onCompleted: prefill()
                            Connections {
                                target: consolePage.con
                                function onTemplateNameChanged() { consoleTemplateName.prefill() }
                            }
                        }
                        Button {
                            objectName: "consoleSaveTemplate"
                            Layout.preferredWidth: 110
                            text: qsTr("Speichern")
                            enabled: consoleTemplateName.text.trim() !== ""
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Belegung als Vorlage speichern (%1)").arg(consolePage.con.templateFolder)
                            onClicked: {
                                consoleTemplateNote.text = consolePage.con.saveTemplate(consoleTemplateName.text)
                            }
                        }
                    }
                    Label {
                        id: consoleTemplateNote
                        visible: text !== ""
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.warn
                        font.pixelSize: 12
                    }

                    RowLayout {
                        Layout.topMargin: 6
                        spacing: 6
                        Label { text: qsTr("Seite"); color: Theme.dim }
                        ComboBox {
                            objectName: "consolePageBox"
                            Layout.preferredWidth: 80
                            model: Array.from({ length: consolePage.con.pagesOffered }, (_, i) => i + 1)
                            currentIndex: consolePage.con.page - 1
                            onActivated: i => consolePage.con.setPage(i + 1)
                        }
                        Label {
                            color: Theme.dim
                            font.pixelSize: 12
                            text: qsTr("Letzte Seite ist leer, jede Belegung erzeugt eine neue.")
                        }
                    }
                    // The two devices seen from above, as they lie on the desk. What is
                    // pressed or turned on the device lights up here and is selected
                    // right away for assignment.
                    // Both the same height, together scaled down to 73 % (three times 10 % smaller).
                    Item {
                        implicitWidth: devices.width * devices.scale
                        implicitHeight: devices.height * devices.scale
                    Row {
                        id: devices
                        spacing: 18
                        scale: 0.73
                        transformOrigin: Item.TopLeft
                        // The keypad: 3 x 3 image keys, below them on the left the page keys.
                        Rectangle {
                            objectName: "consoleKeypadPicture"
                            width: 300
                            height: 340
                            radius: 16
                            color: "#202024"
                            border.color: "#3a3a42"
                            border.width: 2
                            Grid {
                                x: 16
                                y: 16
                                columns: 3
                                spacing: 6
                                Repeater {
                                    model: consolePage.con.keys
                                    delegate: Rectangle {
                                        id: keyCell
                                        required property var modelData
                                        objectName: "consoleKey" + modelData.element
                                        width: 85
                                        height: 85
                                        radius: 6
                                        color: "black"
                                        border.width: 3
                                        border.color: consolePage.flashed === modelData.element ? Theme.frequency
                                                      : consolePage.selected === modelData.element ? Theme.accent : "#101012"
                                        Image {
                                            anchors.fill: parent
                                            anchors.margins: 4
                                            source: keyCell.modelData.image
                                            cache: false
                                            smooth: true
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: consolePage.selected = keyCell.modelData.element
                                        }
                                    }
                                }
                            }
                            // Page keys: they belong to the console, and page here as well.
                            Row {
                                x: 16
                                y: 296
                                spacing: 8
                                Repeater {
                                    model: [{ element: 10, text: "◀", step: -1 }, { element: 11, text: "▶", step: 1 }]
                                    delegate: AbstractButton {
                                        id: pageKey
                                        required property var modelData
                                        objectName: "consolePageKey" + modelData.element
                                        width: 40
                                        height: 30
                                        ToolTip.visible: hovered
                                        ToolTip.text: qsTr("Nächste Seite")
                                        background: Rectangle {
                                            radius: 8
                                            color: consolePage.flashed === pageKey.modelData.element ? Theme.frequency : "#2c2c33"
                                            border.color: "#4a4a55"
                                        }
                                        contentItem: Label {
                                            text: pageKey.modelData.text
                                            color: "#d0d0d8"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        onClicked: consolePage.con.setPage(consolePage.con.page + modelData.step)
                                    }
                                }
                            }
                            Label {
                                anchors.right: parent.right
                                anchors.rightMargin: 18
                                y: 302
                                color: "#9a9aa6"
                                font.pixelSize: 12
                                text: qsTr("Seite %1 von %2").arg(consolePage.con.page).arg(consolePage.con.pageCount)
                            }
                        }

                        // The dialpad: large knob in the middle, roller, four keys.
                        // Applies on all pages.
                        Rectangle {
                            id: dialPicture
                            objectName: "consoleDialpadPicture"
                            width: 340
                            height: 340
                            radius: 34
                            color: "#202024"
                            border.color: "#3a3a42"
                            border.width: 2
                            // Position per element (console::kKnob, kRoller, kDialKey1 ... 4) as
                            // on the device: keys 1 and 2 at the top left close together,
                            // the flat wheel at the top right, the large knob at the bottom
                            // centre, keys 3 and 4 in the bottom corners.
                            // lw: width of the label, right: right-aligned.
                            readonly property var spots: ({
                                20: { x: 72, y: 110, w: 192, h: 192, round: true, lw: 0, right: false },
                                21: { x: 212, y: 30, w: 92, h: 48, round: false, lw: 110, right: true },
                                31: { x: 26, y: 30, w: 44, h: 44, round: true, lw: 54, right: false },
                                32: { x: 82, y: 30, w: 44, h: 44, round: true, lw: 54, right: false },
                                33: { x: 26, y: 271, w: 40, h: 40, round: true, lw: 56, right: false },
                                34: { x: 274, y: 271, w: 40, h: 40, round: true, lw: 56, right: true }
                            })
                            Repeater {
                                model: consolePage.con.dial
                                delegate: AbstractButton {
                                    id: dialElement
                                    required property var modelData
                                    readonly property var spot: dialPicture.spots[modelData.element]
                                    readonly property bool knob: modelData.element === 20
                                    readonly property bool roller: modelData.element === 21
                                    objectName: "consoleDial" + modelData.element
                                    x: spot.x
                                    y: spot.y
                                    width: spot.w
                                    height: spot.h
                                    ToolTip.visible: hovered
                                    ToolTip.text: modelData.name + ": " + (modelData.label || qsTr("frei"))
                                    background: Rectangle {
                                        radius: dialElement.spot.round ? width / 2 : 8
                                        color: dialElement.knob ? "#2a2a30" : "#33333b"
                                        border.width: 3
                                        border.color: consolePage.flashed === dialElement.modelData.element ? Theme.frequency
                                                      : consolePage.selected === dialElement.modelData.element ? Theme.accent
                                                      : "#4a4a55"
                                        // The wheel: a roller across the full width, ribbed horizontally.
                                        Rectangle {
                                            id: rollerDrum
                                            visible: dialElement.roller
                                            readonly property int ribs: Math.max(0, Math.floor((height - 6) / 5))
                                            x: 6
                                            y: 6
                                            width: parent.width - 12
                                            height: parent.height - 12
                                            radius: 5
                                            color: "#26262c"
                                            Repeater {
                                                model: dialElement.roller ? rollerDrum.ribs : 0
                                                delegate: Rectangle {
                                                    required property int index
                                                    x: 4
                                                    y: (rollerDrum.height - rollerDrum.ribs * 5 + 3) / 2 + index * 5
                                                    width: rollerDrum.width - 8
                                                    height: 2
                                                    color: "#4a4a55"
                                                }
                                            }
                                        }
                                        // The dimple in the large knob.
                                        Rectangle {
                                            visible: dialElement.knob
                                            anchors.centerIn: parent
                                            width: parent.width - 34
                                            height: width
                                            radius: width / 2
                                            color: "#232328"
                                            border.color: "#3a3a42"
                                        }
                                    }
                                    contentItem: Label {
                                        visible: dialElement.knob
                                        text: dialElement.modelData.label || qsTr("frei")
                                        color: "#d0d0d8"
                                        font.pixelSize: 12
                                        wrapMode: Text.WordWrap
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        leftPadding: 30
                                        rightPadding: 30
                                    }
                                    onClicked: consolePage.selected = modelData.element
                                    // Next to the keys and the roller it says what they do.
                                    Label {
                                        visible: !dialElement.knob
                                        x: dialElement.spot.right ? dialElement.width - width : 0
                                        y: dialElement.y < 150 ? dialElement.height + 3 : -height - 3
                                        width: dialElement.spot.lw
                                        horizontalAlignment: dialElement.spot.right ? Text.AlignRight : Text.AlignLeft
                                        text: dialElement.modelData.label || qsTr("frei")
                                        color: "#9a9aa6"
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 3
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                            Label {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: parent.height - height - 10
                                color: "#9a9aa6"
                                font.pixelSize: 11
                                text: qsTr("auf allen Seiten")
                            }
                        }
                    }
                    }

                    // What goes on the selected element.
                    Label {
                        objectName: "consolePicked"
                        Layout.topMargin: 6
                        color: Theme.dim
                        text: consolePage.picked.name
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        // One menu per group, containing the functions:
                        // "Betriebsart" (mode) and to its right USB, LSB, CW ...
                        Button {
                            id: consoleFunction
                            objectName: "consoleFunction"
                            Layout.fillWidth: true
                            readonly property string currentValue: consolePage.chosen
                            contentItem: Label {
                                text: consolePage.chosenText() + "  ▾"
                                elide: Text.ElideRight
                                color: Theme.text
                            }
                            onClicked: {
                                consoleMenu.build()
                                consoleMenu.popup(consoleFunction, 0, consoleFunction.height)
                            }
                        }
                        Component { id: consoleSubMenu; Menu {} }
                        Component {
                            id: consoleMenuItem
                            MenuItem {
                                property string fn: ""
                                checkable: true
                                checked: fn === consolePage.chosen
                                onTriggered: consolePage.chosen = fn
                            }
                        }
                        Menu {
                            id: consoleMenu
                            objectName: "consoleMenu"
                            property var made: []
                            function add(menu, f, text) {
                                const item = consoleMenuItem.createObject(consolePage, { fn: f, text: text })
                                menu.addItem(item)
                                made.push(item)
                            }
                            function sub(menu, title) {
                                const m = consoleSubMenu.createObject(menu, { title: title })
                                menu.addMenu(m)
                                made.push(m)
                                return m
                            }
                            // Fresh every time: the list depends on the selected element and on the language.
                            function build() {
                                while (count > 0) {
                                    takeItem(0)
                                }
                                for (const o of made) {
                                    o.destroy()
                                }
                                made = []
                                add(consoleMenu, "", qsTr("– frei –"))
                                const groups = []
                                for (const f of consolePage.offered) {
                                    if (!groups.includes(f.group)) {
                                        groups.push(f.group)
                                    }
                                }
                                for (const g of groups) {
                                    const m = sub(consoleMenu, g)
                                    let steps = null
                                    for (const f of consolePage.offered.filter(x => x.group === g)) {
                                        if (f.id.startsWith("step:")) {
                                            // The fixed steps 1 Hz to 100 MHz in a menu of their own.
                                            if (!steps) {
                                                steps = sub(m, qsTr("Schritt"))
                                            }
                                            add(steps, f.id, f.label.substring(f.label.indexOf(" ") + 1))
                                        } else {
                                            add(m, f.id, consolePage.shortLabel(f))
                                        }
                                    }
                                }
                            }
                        }
                        Button {
                            objectName: "consoleAssign"
                            Layout.preferredWidth: 110
                            text: qsTr("Zuweisen")
                            enabled: consoleFunction.currentValue !== consolePage.picked.fn
                            onClicked: consolePage.con.assign(consolePage.selected, consoleFunction.currentValue)
                        }
                        Button {
                            objectName: "consoleLearn"
                            Layout.preferredWidth: 110 // the label changes, the width does not
                            text: consolePage.con.learning !== "" ? qsTr("Abbrechen") : qsTr("Lernen")
                            enabled: consolePage.con.learning !== "" || consoleFunction.currentValue !== ""
                            onClicked: {
                                if (consolePage.con.learning !== "") {
                                    consolePage.con.cancelLearn()
                                } else {
                                    consolePage.con.learn(consoleFunction.currentValue)
                                }
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: consolePage.con.learning !== "" ? Theme.accent : Theme.dim
                        font.pixelSize: 12
                        text: consolePage.con.learning !== ""
                              ? qsTr("Taste oder Knopf an der Konsole betätigen …")
                              : qsTr("Auswählen (Klick im Bild oder am Gerät), Funktion wählen, „Zuweisen“. Oder „Lernen“, dann an der Konsole betätigen.")
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Registration --------------------------------------------------
            SettingsPage {
                id: registrationPage
                objectName: "registrationPage"
                ColumnLayout {
                    width: registrationPage.availableWidth
                    spacing: 8
                    // Why to register, above the state.
                    Label {
                        objectName: "registrationWhy"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.text
                        text: qsTr("Bitte einmalig registrieren, um StyXmtr dauerhaft zu nutzen. Kostenlos, unverbindlich, nur damit wir wissen, wer StyXmtr nutzt. Danke!")
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.text
                        text: {
                            const r = dialog.reg
                            switch (r.mode) {
                            case "registered": return qsTr("Registriert für %1%2.").arg(r.callsign).arg(r.holder ? " (" + r.holder + ")" : "")
                            case "beta": return qsTr("Beta, frei bis %1.").arg(r.expires || "–")
                            case "trial": return qsTr("Ohne Registrierung noch %1 Tage, bis %2.").arg(r.days_left).arg(r.expires)
                            case "beta_expired": return qsTr("Diese Beta ist abgelaufen.")
                            default: return qsTr("Nicht registriert.")
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        KeyField {
                            id: keyField
                            objectName: "settingsKeyField"
                            readonly property bool appliedByButton: true // applied by the button next to it, no confirmation prompt on close
                            Layout.fillWidth: true
                        }
                        Button {
                            objectName: "settingsKeyApply"
                            text: qsTr("Übernehmen")
                            enabled: keyField.text.length > 10
                            onClicked: {
                                const error = dialog.radio.installKey(keyField.text)
                                keyResult.accepted = error === ""
                                // Success says so in words, also when the key was already there
                                // and nothing else on the page changes.
                                keyResult.text = error !== "" ? error
                                               : qsTr("Schlüssel angenommen. Registriert für %1%2.")
                                                     .arg(dialog.reg.callsign || "")
                                                     .arg(dialog.reg.holder ? " (" + dialog.reg.holder + ")" : "")
                                if (keyResult.accepted) {
                                    keyField.text = ""
                                }
                            }
                        }
                    }
                    Label {
                        id: keyResult
                        objectName: "settingsKeyResult"
                        property bool accepted: false
                        visible: text !== ""
                        color: accepted ? Theme.good : Theme.warn
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                    }
                    Button {
                        text: qsTr("Registrieren (Website)")
                        onClicked: Qt.openUrlExternally(dialog.reg.register_url)
                    }
                    // Support (requested by the author, 16 Dec 2026): below registering, two
                    // buttons and both addresses in plain text, so one sees where a click leads.
                    // They open in the system's browser, where login and payment belong.
                    Label {
                        objectName: "supportHeading"
                        text: qsTr("Unterstützung")
                        color: Theme.text
                        font.bold: true
                        topPadding: 8
                    }
                    Label {
                        objectName: "supportHint"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.text
                        text: qsTr("Gefällt Dir StyXmtr? Ein virtueller Kaffee unterstützt Weiterentwicklung, neue Funktionen und Prototypen.")
                    }
                    RowLayout {
                        spacing: 6
                        Button {
                            objectName: "supportKofi"
                            text: qsTr("Kaffee spendieren (Ko-fi)")
                            onClicked: Qt.openUrlExternally(dialog.supportUrls.kofi)
                        }
                        Button {
                            objectName: "supportPaypal"
                            text: qsTr("Über PayPal unterstützen")
                            onClicked: Qt.openUrlExternally(dialog.supportUrls.paypal)
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WrapAnywhere
                        color: Theme.dim
                        text: dialog.supportUrls.kofi + "\n" + dialog.supportUrls.paypal
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- About (like LogRunner's info box) -----------------------------
            // Logo, version and one sentence; where the data is stored; what is
            // bundled; and a system report to copy for bug reports. Only what the
            // program really knows (Radio::aboutFacts).
            SettingsPage {
                id: aboutPage
                objectName: "aboutPage"
                property var facts: ({})
                function refresh() { facts = dialog.radio.aboutFacts() }
                onVisibleChanged: if (visible) refresh()
                Component.onCompleted: refresh()
                function or(v) { return v === undefined || v === null || v === "" ? "–" : v }

                ColumnLayout {
                    width: aboutPage.availableWidth
                    spacing: 14

                    // The logo already carries the name; next to it is what it cannot say.
                    RowLayout {
                        spacing: 16
                        Image {
                            objectName: "aboutLogo"
                            source: Theme.dark ? "qrc:/images/logo_dark.png" : "qrc:/images/logo_light.png"
                            // 20 % smaller than the original size
                            Layout.preferredWidth: 128
                            Layout.preferredHeight: 112
                            Layout.alignment: Qt.AlignTop
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignTop
                            spacing: 4
                            Label { objectName: "aboutVersion"; text: aboutPage.or(aboutPage.facts.version); color: Theme.dim }
                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: Theme.text
                                text: qsTr("ADALM-Pluto-Transceiver für QO-100 und 2 m bis 13 cm.")
                            }

                            // New version on GitHub, to the right of the logo: check, download,
                            // and on Windows and Linux install right away (app/update_check.h).
                            ColumnLayout {
                                id: updateBox
                                objectName: "aboutUpdate"
                                spacing: 6
                                Layout.fillWidth: true
                                readonly property var updates: dialog.radio.updates
                                readonly property var u: updates.state
                                function megabytes(bytes) {
                                    return Theme.num(bytes / 1048576, 1)
                                }
                                function errorText() {
                                    const detail = u.error_detail || ""
                                    switch (u.error) {
                                    case "offline": return qsTr("GitHub nicht erreichbar, Internetverbindung prüfen.")
                                    case "http": return qsTr("GitHub hat nicht geantwortet: %1").arg(detail)
                                    case "parse": return qsTr("Antwort von GitHub nicht lesbar.")
                                    case "no_asset": return qsTr("Für Version %1 gibt es auf GitHub keine Datei für dieses System.").arg(u.latest)
                                    case "write": return qsTr("Die Datei ließ sich nicht speichern: %1").arg(detail)
                                    case "checksum": return qsTr("Download unvollständig oder fehlerhaft, bitte wiederholen.")
                                    case "start": return qsTr("Der Installer ließ sich nicht starten: %1").arg(detail)
                                    case "unpack": return qsTr("Das Archiv ließ sich nicht entpacken: %1").arg(detail)
                                    }
                                    return ""
                                }
                                function statusText() {
                                    if (u.checking)
                                        return qsTr("StyXmtr sieht auf GitHub nach …")
                                    if (u.available)
                                        return qsTr("Neue Version %1 (installiert: %2).").arg(u.latest).arg(u.current)
                                    if (u.checked)
                                        return qsTr("Sie haben die neueste Version.")
                                    return qsTr("Noch nicht nachgesehen.")
                                }
                                function installHint() {
                                    if (u.unpacking)
                                        return qsTr("Archiv wird entpackt, StyXmtr beendet sich …")
                                    if (u.can_install && Qt.platform.os === "linux")
                                        return qsTr("„Installieren“: entpackt, beendet StyXmtr, installiert die neue Fassung und startet sie. Bei fehlenden Systempaketen fragt ein Terminal nach dem sudo-Passwort. Einstellungen bleiben.")
                                    if (u.can_install)
                                        return qsTr("„Installieren“: Installer starten, StyXmtr beenden (Einstellungen bleiben).")
                                    if (Qt.platform.os === "osx")
                                        return qsTr("ZIP entpacken, StyXmtr.app in „Programme“ ziehen, alte Fassung ersetzen.")
                                    return qsTr("Installation: Archiv entpacken, bash StyXmtr/install.sh ausführen.")
                                }

                                Label { text: qsTr("Neue Version"); color: Theme.text; font.bold: true; topPadding: 8 }
                                Label {
                                    objectName: "updateStatus"
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    color: updateBox.u.available ? Theme.good : Theme.dim
                                    font.bold: !!updateBox.u.available
                                    text: updateBox.statusText()
                                }
                                Label {
                                    objectName: "updateError"
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    visible: text !== ""
                                    color: Theme.warnStrong
                                    font.pixelSize: 12
                                    text: updateBox.errorText()
                                }
                                RowLayout {
                                    spacing: 8
                                    Button {
                                        objectName: "updateCheck"
                                        text: qsTr("Jetzt nachsehen")
                                        enabled: !updateBox.u.checking && !updateBox.u.downloading
                                        onClicked: updateBox.updates.check()
                                    }
                                    Button {
                                        objectName: "updateDownload"
                                        visible: !!updateBox.u.available && updateBox.u.asset_name !== ""
                                                 && !updateBox.u.downloading && updateBox.u.saved_path === ""
                                        text: updateBox.u.asset_size > 0
                                              ? qsTr("Herunterladen (%1 MB)").arg(updateBox.megabytes(updateBox.u.asset_size))
                                              : qsTr("Herunterladen")
                                        onClicked: updateBox.updates.download()
                                    }
                                    Button {
                                        objectName: "updateInstall"
                                        visible: !!updateBox.u.can_install
                                        text: qsTr("Installieren")
                                        onClicked: updateBox.updates.install()
                                    }
                                    Button {
                                        objectName: "updateFolder"
                                        visible: updateBox.u.saved_path !== ""
                                        text: qsTr("Im Ordner zeigen")
                                        onClicked: updateBox.updates.showFolder()
                                    }
                                    Button {
                                        objectName: "updatePage"
                                        visible: !!updateBox.u.available
                                        text: qsTr("Auf GitHub ansehen")
                                        onClicked: Qt.openUrlExternally(updateBox.u.page_url)
                                    }
                                }
                                RowLayout {
                                    visible: !!updateBox.u.downloading
                                    spacing: 8
                                    Layout.fillWidth: true
                                    ProgressBar {
                                        objectName: "updateProgress"
                                        Layout.fillWidth: true
                                        from: 0
                                        to: Math.max(1, updateBox.u.asset_size)
                                        value: updateBox.u.received
                                        indeterminate: !(updateBox.u.asset_size > 0)
                                    }
                                    Label {
                                        color: Theme.dim
                                        font.pixelSize: 12
                                        text: qsTr("%1 von %2 MB").arg(updateBox.megabytes(updateBox.u.received))
                                                                 .arg(updateBox.megabytes(updateBox.u.asset_size))
                                    }
                                    Button {
                                        text: qsTr("Abbrechen")
                                        onClicked: updateBox.updates.cancelDownload()
                                    }
                                }
                                Label {
                                    objectName: "updateSaved"
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    visible: updateBox.u.saved_path !== ""
                                    color: Theme.dim
                                    font.pixelSize: 12
                                    text: visible ? qsTr("Gespeichert unter %1").arg(updateBox.u.saved_path) + "\n" + updateBox.installHint() : ""
                                }
                                CheckBox {
                                    objectName: "updateAutoCheck"
                                    text: qsTr("Beim Start nach einer neuen Version sehen")
                                    checked: updateBox.updates.autoCheck
                                    onToggled: updateBox.updates.autoCheck = checked
                                }
                            }
                        }
                    }

                    // Where the data is stored: the most important information for anyone who wants to back up or move.
                    ColumnLayout {
                        spacing: 4
                        Layout.fillWidth: true
                        Label { text: qsTr("Wo die Daten liegen"); color: Theme.text; font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.dim
                            font.pixelSize: 12
                            text: qsTr("Gemeinsame Konfiguration mit LogRunner (nur lesen), eigene Einstellungen getrennt.")
                        }
                        ColumnLayout {
                            objectName: "aboutPaths"
                            spacing: 3
                            Layout.fillWidth: true
                            Repeater {
                                model: [
                                    [qsTr("Datenordner"), "data_dir"], [qsTr("Konfiguration"), "config_path"],
                                    [qsTr("Multimedia-Bake"), "mmbeacon_dir"], [qsTr("Voice-Keyer"), "voicekeyer_dir"],
                                    [qsTr("Einstellungen von StyXmtr"), "settings"]
                                ]
                                delegate: Item {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    implicitHeight: pathRow.implicitHeight
                                    RowLayout {
                                        id: pathRow
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        spacing: 14
                                        Label { text: modelData[0]; color: Theme.dim; Layout.preferredWidth: 170 }
                                        TextEdit {
                                            Layout.fillWidth: true
                                            readOnly: true
                                            selectByMouse: true
                                            wrapMode: TextEdit.WrapAnywhere
                                            color: Theme.text
                                            font.family: Fonts.mono
                                            font.pixelSize: 11
                                            text: aboutPage.or(aboutPage.facts[modelData[1]])
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // The program's own license and where its source is (GPL section 5 d).
                    ColumnLayout {
                        spacing: 4
                        Layout.fillWidth: true
                        Label { text: qsTr("Lizenz"); color: Theme.text; font.bold: true }
                        Label {
                            objectName: "aboutLicense"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.dim
                            font.pixelSize: 12
                            text: qsTr("StyXmtr: GNU GPL v3+, © 2026 DL1EGL, ohne Gewährleistung. Quelltext: %1.").arg("github.com/DL1EGL/StyXmtr")
                        }
                    }

                    // What is bundled and who owns it.
                    ColumnLayout {
                        spacing: 4
                        Layout.fillWidth: true
                        Label { text: qsTr("Mitgeliefert"); color: Theme.text; font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.dim
                            font.pixelSize: 12
                            text: qsTr("Bibliotheken: Qt 6, Qt WebEngine (LGPL), miniaudio, pocketfft, RtMidi, RADE (FreeDV). Lizenztexte unter „licenses“.")
                        }
                        // Required word for word by third_party/onair_hamdrm/ADDITIONAL-TERMS.md:
                        // not translated, not shortened, always visible.
                        Label {
                            objectName: "aboutOnAir"
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            color: Theme.dim
                            font.pixelSize: 12
                            text: "Based on OnAir by Kristijonas Adomaitis - https://on-air.dev\nOnAir contributors: https://github.com/adswill/OnAir-SDR/blob/main/CONTRIBUTORS.md"
                        }
                    }

                    // Bug reports have a tab of their own.
                    ColumnLayout {
                        spacing: 4
                        Layout.fillWidth: true
                        Label { text: qsTr("Fehlermeldungen"); color: Theme.text; font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.dim
                            font.pixelSize: 12
                            text: qsTr("Fehler? Der „Fehlerbericht“ liefert alles zur Fehlersuche.")
                        }
                        Button {
                            objectName: "aboutToReport"
                            text: qsTr("Zum Fehlerbericht")
                            onClicked: tabs.currentIndex = 9
                        }
                    }
                }
            }

            // -- Error report --------------------------------------------------
            // The whole report from app/diagnostics.h to copy into an e-mail. It is
            // created the first time the tab is opened, in a thread of its own
            // (libiio searches USB and queries the remembered address).
            // No scroll area, but the same margins as the other pages.
            Item {
            ColumnLayout {
                id: reportPage
                x: 16
                width: parent.width - 16 - 16 - 20
                height: parent.height - 8
                objectName: "reportPage"
                spacing: 8
                property string text: ""
                property bool collecting: false
                property string savedText: ""
                property bool savedOk: true
                function collect() {
                    collecting = true
                    savedText = ""
                    dialog.radio.collectDiagnostics()
                }
                onVisibleChanged: if (visible && text === "" && !collecting) collect()
                Connections {
                    target: dialog.radio
                    function onDiagnosticsReady(report) {
                        reportPage.text = report
                        reportPage.collecting = false
                    }
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.text
                    text: qsTr("Probleme mit StyXmtr? Dieser Bericht (System, Verbindung, Ton, Einstellungen, Protokollende; ohne Schlüssel und Kennwörter) hilft bei der Fehlersuche. In die E-Mail einfügen und kurz schildern, was passiert ist.")
                }
                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    background: Rectangle { color: Theme.field; border.color: Theme.border; radius: 3 }
                    TextArea {
                        id: reportArea
                        objectName: "reportText"
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.NoWrap
                        color: Theme.text
                        font.family: Fonts.mono
                        font.pixelSize: 11
                        background: null
                        text: reportPage.collecting ? qsTr("Wird zusammengestellt …") : reportPage.text
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Button {
                        id: reportCopy
                        objectName: "reportCopy"
                        property bool copied: false
                        enabled: !reportPage.collecting && reportPage.text !== ""
                        text: copied ? qsTr("Kopiert") : qsTr("In die Zwischenablage kopieren")
                        onClicked: {
                            reportArea.selectAll()
                            reportArea.copy()
                            reportArea.deselect()
                            copied = true
                            reportCopiedTimer.restart()
                        }
                        Timer { id: reportCopiedTimer; interval: 2000; onTriggered: reportCopy.copied = false }
                    }
                    Button {
                        objectName: "reportSave"
                        enabled: !reportPage.collecting && reportPage.text !== ""
                        text: qsTr("Als Datei speichern")
                        onClicked: {
                            const error = dialog.radio.saveDiagnostics(reportPage.text)
                            reportPage.savedOk = error === ""
                            reportPage.savedText = error === "" ? qsTr("Gespeichert: %1").arg(dialog.radio.diagnosticsPath())
                                                                : qsTr("Nicht gespeichert: %1").arg(error)
                        }
                    }
                    Button {
                        objectName: "reportRefresh"
                        enabled: !reportPage.collecting
                        text: qsTr("Neu erstellen")
                        onClicked: reportPage.collect()
                    }
                    Item { Layout.fillWidth: true }
                }
                Label {
                    objectName: "reportSaved"
                    visible: reportPage.savedText !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WrapAnywhere
                    color: reportPage.savedOk ? Theme.dim : Theme.warn
                    font.pixelSize: 12
                    text: reportPage.savedText
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.dim
                    font.pixelSize: 12
                    text: qsTr("Startet StyXmtr gar nicht: „StyXmtr Fehlerbericht“ (Startmenü, Windows) oder „styxmtr --diagnose“ erstellt denselben Bericht als Datei und öffnet ihn im Editor.")
                }
            }
            }

            // -- CW key ----------------------------------------------------------
            // The ESP32 CW keyer and its settings. Page 10, so that the numbers of
            // the other pages stay the same; the display order is alphabetical.
            SettingsPage {
                id: cwPage
                objectName: "cwPage"
                readonly property var keyer: dialog.radio.cwKeyer
                readonly property var paddle: dialog.radio.cwPaddle
                // One source at a time: "" off, "esp32", "ftdi".
                readonly property string source: keyer.port !== "" ? "esp32" : paddle.port !== "" ? "ftdi" : ""
                function choose(wanted) {
                    keyer.port = wanted === "esp32" ? (keyer.port !== "" ? keyer.port : "auto") : ""
                    paddle.port = wanted === "ftdi" ? (paddle.port !== "" ? paddle.port : "auto") : ""
                }
                onVisibleChanged: if (visible) {
                    keyer.refreshPorts()
                    paddle.refreshPorts()
                }

                ColumnLayout {
                    width: cwPage.availableWidth
                    spacing: 8
                    Label { text: qsTr("Quelle"); color: Theme.text; font.bold: true }
                    HintRow {
                        hint: cwPage.source === "ftdi"
                              ? qsTr("Handtaste/Paddles am FTDI-Adapter. Handtaste: RTS–CTS (Pin 7/8). Paddles: gemeinsam RTS (7), Punkt CTS (8), Strich DSR (6); TTL-Kabel: gemeinsam an GND. Betrieb, WPM, Gewicht, Vertauschen und Iambic wie beim ESP32-Keyer. Kein Mithörton (Übungsoszillator), Fußschalter: eigener Adapter. Windows: Latenz auf 1 ms (Geräte-Manager), sonst Flankenzittern bis 16 ms.")
                              : qsTr("ESP32-S3-Keyer für CW/CW-R: Taste, Paddles, Iambic, Bug und Mithörton laufen im ESP32. Sendet ab dem ersten Zeichen, 0,8 s nach dem letzten Empfang. Verzögerung ca. 130 ms. Nur CW/CW-R, nicht QO-100. Auch über RemoteRig.")
                        warning: cwPage.source === "ftdi"
                                 ? qsTr("Nach 10 s Dauerdruck gibt StyXmtr die Taste frei.")
                                 : qsTr("Taste wird losgelassen: nach 10 s Dauerdruck oder wenn der Keyer 0,5 s nichts meldet.")
                        RowLayout {
                            spacing: 6
                            Repeater {
                                model: [["", qsTr("Aus")], ["esp32", qsTr("ESP32-Keyer")], ["ftdi", qsTr("FTDI-Adapter")]]
                                delegate: RadioButton {
                                    required property var modelData
                                    objectName: "cwSource_" + (modelData[0] === "" ? "off" : modelData[0])
                                    text: modelData[1]
                                    checked: cwPage.source === modelData[0]
                                    onClicked: cwPage.choose(modelData[0])
                                }
                            }
                        }
                        // -- ESP32-Keyer -------------------------------------------------
                        GridLayout {
                            visible: cwPage.source === "esp32"
                            columns: 3
                            columnSpacing: 10
                            Label { text: qsTr("Schnittstelle"); color: Theme.dim }
                            ComboBox {
                                objectName: "cwKeyerPort"
                                Layout.preferredWidth: 200
                                editable: true
                                model: [qsTr("Automatisch")].concat(cwPage.keyer.ports)
                                currentIndex: cwPage.keyer.port === "auto" || cwPage.keyer.port === "" ? 0
                                              : cwPage.keyer.ports.indexOf(cwPage.keyer.port) + 1
                                Component.onCompleted: if (currentIndex < 0) editText = cwPage.keyer.port
                                onActivated: index => cwPage.keyer.port = index === 0 ? "auto" : cwPage.keyer.ports[index - 1]
                                onAccepted: {
                                    const text = editText.trim()
                                    cwPage.keyer.port = text === "" || text === qsTr("Automatisch") ? "auto" : text
                                }
                            }
                            Button {
                                text: qsTr("Suchen")
                                onClicked: cwPage.keyer.refreshPorts()
                            }
                        }
                        // Live, so that keyer and key can be checked without a Pluto.
                        Label {
                            objectName: "cwKeyerState"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: cwPage.source === "esp32"
                            font.pixelSize: 12
                            color: !cwPage.keyer.alive ? Theme.warn
                                   : cwPage.keyer.down ? Theme.good : Theme.dim
                            text: !cwPage.keyer.alive
                                  ? (cwPage.keyer.problem !== "" ? cwPage.keyer.problem : qsTr("Suche den Keyer …"))
                                  : qsTr("%1: Firmware %2, Taste %3").arg(cwPage.keyer.openedPort)
                                        .arg(cwPage.keyer.firmware !== "" ? cwPage.keyer.firmware : "–")
                                        .arg(cwPage.keyer.down ? qsTr("gedrückt") : qsTr("offen"))
                                    + (cwPage.keyer.configApplied ? "" : "  ·  " + qsTr("Einstellung wird übertragen …"))
                                    + (cwPage.keyer.problem !== "" ? "  ·  " + cwPage.keyer.problem : "")
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: cwPage.source === "esp32"
                            color: Theme.dim
                            font.pixelSize: 12
                            text: cwPage.keyer.ports.length === 0 ? qsTr("Kein Keyer (USB 303A:1001) gefunden.")
                                  : qsTr("Gefunden: %1").arg(cwPage.keyer.ports.join(", "))
                        }
                        // -- FTDI adapter ------------------------------------------------
                        GridLayout {
                            visible: cwPage.source === "ftdi"
                            columns: 3
                            columnSpacing: 10
                            Label { text: qsTr("Schnittstelle"); color: Theme.dim }
                            ComboBox {
                                objectName: "cwPaddlePort"
                                Layout.preferredWidth: 200
                                editable: true
                                model: [qsTr("Automatisch")].concat(cwPage.paddle.ports)
                                currentIndex: cwPage.paddle.port === "auto" || cwPage.paddle.port === "" ? 0
                                              : cwPage.paddle.ports.indexOf(cwPage.paddle.port) + 1
                                Component.onCompleted: if (currentIndex < 0) editText = cwPage.paddle.port
                                onActivated: index => cwPage.paddle.port = index === 0 ? "auto" : cwPage.paddle.ports[index - 1]
                                onAccepted: {
                                    const text = editText.trim()
                                    cwPage.paddle.port = text === "" || text === qsTr("Automatisch") ? "auto" : text
                                }
                            }
                            Button {
                                text: qsTr("Suchen")
                                onClicked: cwPage.paddle.refreshPorts()
                            }
                        }
                        Label {
                            objectName: "cwPaddleState"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: cwPage.source === "ftdi"
                            font.pixelSize: 12
                            color: cwPage.paddle.openedPort === "" ? Theme.warn
                                   : cwPage.paddle.down ? Theme.good : Theme.dim
                            text: cwPage.paddle.openedPort === ""
                                  ? (cwPage.paddle.problem !== "" ? cwPage.paddle.problem : qsTr("Suche den Adapter …"))
                                  : qsTr("%1: Punkt (CTS) %2, Strich (DSR) %3, Taste %4").arg(cwPage.paddle.openedPort)
                                        .arg(cwPage.paddle.dit ? qsTr("gedrückt") : qsTr("offen"))
                                        .arg(cwPage.paddle.dah ? qsTr("gedrückt") : qsTr("offen"))
                                        .arg(cwPage.paddle.down ? qsTr("gedrückt") : qsTr("offen"))
                                    + (cwPage.paddle.problem !== "" ? "  ·  " + cwPage.paddle.problem : "")
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: cwPage.source === "ftdi"
                            color: Theme.dim
                            font.pixelSize: 12
                            text: cwPage.paddle.ports.length === 0 ? qsTr("Kein FTDI-Adapter gefunden.")
                                  : qsTr("FTDI: %1").arg(cwPage.paddle.ports.join(", "))
                        }
                    }

                    Label {
                        text: qsTr("Geben")
                        color: Theme.text; font.bold: true
                        topPadding: 8
                    }
                    HintRow {
                        hint: qsTr("Wert in StyXmtr und ESP32. Beim Verbinden gelten die von StyXmtr. Gewicht 50 = 1:1 (Punkt zu Pause). Tempo auch im Bereich Senden.")
                        RowLayout {
                            spacing: 6
                            Label { text: qsTr("Betrieb"); color: Theme.dim; Layout.preferredWidth: 128 }
                            ComboBox {
                                objectName: "cwKeyerMode"
                                Layout.preferredWidth: 200
                                model: [{ value: "iambic_b", text: "Iambic B" }, { value: "iambic_a", text: "Iambic A" },
                                        { value: "straight", text: qsTr("Handtaste") }, { value: "bug", text: qsTr("Bug") }]
                                textRole: "text"
                                valueRole: "value"
                                currentIndex: dialog.indexIn(model, cwPage.keyer.mode)
                                onActivated: cwPage.keyer.mode = currentValue
                            }
                        }
                        CtlSlider {
                            objectName: "cwKeyerWpm"
                            label: "WPM"
                            from: 5; to: 60
                            value: cwPage.keyer.wpm
                            onMoved: v => cwPage.keyer.wpm = Math.round(v)
                        }
                        CtlSlider {
                            objectName: "cwKeyerWeight"
                            label: qsTr("Gewicht")
                            from: 25; to: 75
                            value: cwPage.keyer.weight
                            onMoved: v => cwPage.keyer.weight = Math.round(v)
                        }
                        CheckBox {
                            objectName: "cwKeyerReverse"
                            text: qsTr("Paddles vertauschen")
                            checked: cwPage.keyer.reverse
                            onToggled: cwPage.keyer.reverse = checked
                        }
                    }

                    // Only the ESP32 has a sidetone; the FTDI has none.
                    Label {
                        visible: cwPage.source !== "ftdi"
                        text: qsTr("Mithörton")
                        color: Theme.text; font.bold: true
                        topPadding: 8
                    }
                    HintRow {
                        visible: cwPage.source !== "ftdi"
                        hint: qsTr("Ton kommt verzögerungsfrei vom ESP32-Lautsprecher, auch wenn der Pluto nicht sendet (Üben).")
                        CheckBox {
                            objectName: "cwKeyerSidetone"
                            text: qsTr("Mithörton im ESP32")
                            checked: cwPage.keyer.sidetone
                            onToggled: cwPage.keyer.sidetone = checked
                        }
                        CtlSlider {
                            objectName: "cwKeyerTone"
                            enabled: cwPage.keyer.sidetone
                            label: qsTr("Tonhöhe")
                            from: 300; to: 1200; stepSize: 10; unit: " Hz"
                            value: cwPage.keyer.toneHz
                            onMoved: v => cwPage.keyer.toneHz = Math.round(v)
                        }
                        CtlSlider {
                            objectName: "cwKeyerVolume"
                            enabled: cwPage.keyer.sidetone
                            label: qsTr("Lautstärke")
                            from: 0; to: 100; unit: "%"
                            value: cwPage.keyer.volume
                            onMoved: v => cwPage.keyer.volume = Math.round(v)
                        }
                    }

                    // Key on the computer running the UI, Pluto at the service on the network.
                    Label {
                        text: qsTr("Im Netz")
                        color: Theme.text; font.bold: true
                        topPadding: 8
                    }
                    HintRow {
                        hint: qsTr("Nur für RemoteRig. Der Dienst tastet die Flanken um den Puffer verzögert nach; ist der Puffer größer als das Leitungszittern, bleiben die Zeichen unverzerrt. Richtwerte: Internet 150 ms, eigenes Netz 50 ms.")
                        CtlSlider {
                            objectName: "cwNetBuffer"
                            label: qsTr("Netzpuffer")
                            from: 0; to: 500; stepSize: 10; unit: " ms"
                            value: cwPage.keyer.netBufferMs
                            onMoved: v => cwPage.keyer.netBufferMs = Math.round(v)
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Colour schemes ----------------------------------------------------
            // Own colour schemes for the band scope displays. Page 11, so that the
            // numbers of the other pages stay the same.
            SettingsPage {
                id: colorSchemesPage
                objectName: "colorSchemesPage"
                ColorSchemeEditor {
                    id: schemeEditor
                    width: colorSchemesPage.availableWidth
                }
            }

            // -- User ----------------------------------------------------------------
            // The columns of the area User-Btn (requested by the author, 18 Dec
            // 2026). Page 12, so that the numbers of the other pages stay the same.
            // Each column three boxes like the places of the columns (Darstellung): the
            // groups of both columns and "–" for an empty one; the same group may be
            // chosen for several columns. Each layout its own.
            SettingsPage {
                id: userPage
                objectName: "userPage"
                ColumnLayout {
                    id: userColumn
                    LayoutLockTap {}
                    width: userPage.availableWidth
                    spacing: 8
                    Label { text: qsTr("Bereich User-Btn"); color: Theme.text; font.bold: true }
                    // How many columns, 1 to 5 (requested by the author, 18 Dec 2026).
                    HintRow {
                        objectName: "userColumnCountRow"
                        hint: qsTr("Wie viele Spalten User-Btn nebeneinander zeigt, gleich breit. Jedes Layout für sich.")
                        Label { text: qsTr("Anzahl der Spalten"); color: Theme.dim }
                        ComboBox {
                            objectName: "userColumnCountBox"
                            enabled: !Theme.layoutLocked
                            implicitWidth: 200 // as wide as the other boxes of the dialog
                            model: [1, 2, 3, 4, 5]
                            onActivated: index => Theme.setUserColumnCount(index + 1)
                            Binding on currentIndex {
                                value: Theme.userColumnCount - 1
                                restoreMode: Binding.RestoreNone
                            }
                        }
                    }
                    // Standard width instead of an equal share (requested by the author,
                    // 21 Dec 2026), each layout its own.
                    HintRow {
                        objectName: "userFixedWidthRow"
                        hint: qsTr("Aus: Die Spalten teilen sich die Breite gleichmäßig. Ein: Jede Spalte ist so breit wie die Bedienspalte, mit einem Memory-Receiver so breit wie die linke Spalte; der Platz rechts davon bleibt frei. Jedes Layout für sich.")
                        Label { text: qsTr("Breite"); color: Theme.dim }
                        CheckBox {
                            objectName: "userFixedWidthBox"
                            enabled: !Theme.layoutLocked
                            text: qsTr("Bedienelemente behalten ihre Standardbreite")
                            checked: Theme.userFixedWidth
                            onToggled: Theme.setUserFixedWidth(checked)
                        }
                    }
                    // Each column with three places like the order of the columns under
                    // Darstellung (requested by the author, 21 Dec 2026; before one box
                    // per column): number in text, right-aligned, then the box. A group
                    // already in the same column swaps places (Theme.setUserColumn).
                    FontMetrics { id: userMetrics }
                    Repeater {
                        id: userRepeater
                        readonly property var choices: [{ key: "", text: "–" }]
                            .concat(Theme.userChoices.map(key => ({ key: key, text: dialog.userChoiceName(key) })))
                        readonly property real numberWidth: Math.ceil(userMetrics.advanceWidth("8"))
                        model: Theme.userColumnCount
                        delegate: HintRow {
                            id: userRow
                            required property int index
                            objectName: "userColumnRow_" + (index + 1)
                            warning: index === 0 && Theme.layoutLocked ? qsTr("Standard-Layout, nicht änderbar. Zum Ändern unter Darstellung ein Layout unter neuem Namen speichern.") : ""
                            hint: index === 0 ? qsTr("User-Btn (Panel-Reihe 2) klappt die Spalten auf. Je Spalte bis zu drei Gruppen der linken oder rechten Spalte oder einzelne Memory-Receiver untereinander, „–“ lässt einen Platz frei. In einer Spalte steht jede Gruppe nur einmal, eine schon vergebene tauscht den Platz; in mehreren Spalten darf dieselbe Gruppe stehen. Jedes Layout für sich.") : ""
                            Label {
                                objectName: "userColumnPos_" + (userRow.index + 1)
                                text: qsTr("Spalte %1").arg(userRow.index + 1)
                                color: Theme.dim
                            }
                            Repeater {
                                model: Theme.userColumnPlaces
                                delegate: RowLayout {
                                    id: userPlaceRow
                                    required property int index
                                    spacing: 8
                                    Label {
                                        Layout.preferredWidth: userRepeater.numberWidth
                                        horizontalAlignment: Text.AlignRight
                                        text: userPlaceRow.index + 1
                                        color: Theme.text
                                    }
                                    ComboBox {
                                        // The first place keeps the name of the single box from before.
                                        objectName: "userColumnBox_" + (userRow.index + 1)
                                                    + (userPlaceRow.index > 0 ? "_" + (userPlaceRow.index + 1) : "")
                                        enabled: !Theme.layoutLocked
                                        implicitWidth: 200 // as wide as the other boxes of the dialog
                                        textRole: "text"
                                        valueRole: "key"
                                        model: userRepeater.choices
                                        onActivated: index => Theme.setUserPlace(userRow.index, userPlaceRow.index,
                                                                                 userRepeater.choices[index].key)
                                        // Follows a swap started by another box as well.
                                        Binding on currentIndex {
                                            value: Math.max(0, userRepeater.choices.findIndex(
                                                                c => c.key === Theme.userColumns[userRow.index][userPlaceRow.index]))
                                            restoreMode: Binding.RestoreNone
                                        }
                                    }
                                }
                            }
                        }
                    }
                    // The names of the buttons of the group GPO (requested by the author,
                    // 26 Dec 2026). For every layout, so not locked with a standard one.
                    Label {
                        text: qsTr("Tasten der Gruppe GPO"); color: Theme.text; font.bold: true
                        topPadding: 8
                    }
                    HintRow {
                        objectName: "gpoNameRow"
                        hint: qsTr("Eigene Bezeichnung der Tasten, leer = GPO 1 bis GPO 8. Gilt für alle Layouts. Welches Relais eine Taste schaltet, steht unter IO-Steuerung.")
                        Repeater {
                            model: dialog.radio.gpos.length
                            delegate: RowLayout {
                                id: gpoRow
                                required property int index
                                spacing: 8
                                Label {
                                    Layout.preferredWidth: userRepeater.numberWidth
                                    horizontalAlignment: Text.AlignRight
                                    text: gpoRow.index + 1
                                    color: Theme.text
                                }
                                TextField {
                                    objectName: "gpoName_" + (gpoRow.index + 1)
                                    readonly property string stored: dialog.radio.gpos[gpoRow.index]?.name ?? ""
                                    implicitWidth: 200 // as wide as the boxes above
                                    maximumLength: 30
                                    placeholderText: "GPO " + (gpoRow.index + 1)
                                    text: stored
                                    onEditingFinished: {
                                        dialog.radio.setGpoName(gpoRow.index + 1, text)
                                        text = Qt.binding(() => stored)
                                    }
                                }
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- Special frequencies ---------------------------------------------------
            // The table of the tags above the waterfall (requested by the author, 23 Dec
            // 2026): the ones StyXmtr starts with, to be overridden, and own ones. Page
            // 13, so that the numbers of the other pages stay the same. For every layout.
            SettingsPage {
                id: specialFrequenciesPage
                // In a narrow window the table scrolls sideways instead of being cut off.
                contentWidth: Math.max(availableWidth, 680)
                objectName: "specialFrequenciesPage"
                ColumnLayout {
                    id: specialColumn
                    objectName: "specialFrequenciesTable"
                    readonly property int shownWidth: 54
                    readonly property int khzWidth: 96
                    readonly property int modeWidth: 80
                    readonly property int filterWidth: 66
                    readonly property int nrWidth: 84
                    readonly property int flagWidth: 80
                    width: specialFrequenciesPage.contentWidth
                    spacing: 8
                    Label {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 900
                        wrapMode: Text.WordWrap
                        color: Theme.dim
                        font.pixelSize: 12
                        text: qsTr("Die angehakten Frequenzen stehen als grüne Marke über dem Wasserfall. Ein Klick auf die Marke stimmt dorthin ab und stellt Mode, Filter und NR ein. Bei „–“ bleibt die Einstellung, wie sie ist. In USB-D, LSB-D, CW-D, CW-R-D und RADE regelt StyXmtr Filter und NR selbst. Gilt für alle Layouts.")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 900
                        spacing: 8
                        Label { Layout.preferredWidth: specialColumn.shownWidth; text: qsTr("Anzeige"); color: Theme.dim; font.pixelSize: 12 }
                        Label { Layout.preferredWidth: specialColumn.khzWidth; text: qsTr("Frequenz (kHz)"); color: Theme.dim; font.pixelSize: 12 }
                        Label { Layout.preferredWidth: specialColumn.modeWidth; text: qsTr("Mode"); color: Theme.dim; font.pixelSize: 12 }
                        Label { Layout.preferredWidth: specialColumn.filterWidth; text: qsTr("Filter"); color: Theme.dim; font.pixelSize: 12 }
                        Label { Layout.preferredWidth: specialColumn.nrWidth; text: qsTr("NR"); color: Theme.dim; font.pixelSize: 12 }
                        Label { Layout.preferredWidth: specialColumn.flagWidth; text: qsTr("Marke"); color: Theme.dim; font.pixelSize: 12 }
                        Label { Layout.fillWidth: true; text: qsTr("Beschreibung"); color: Theme.dim; font.pixelSize: 12 }
                    }
                    Repeater {
                        id: specialRows
                        // A number, so that an edit does not build the rows anew.
                        model: Theme.specialFrequencies.length
                        delegate: RowLayout {
                            id: specialRow
                            required property int index
                            readonly property var entry: Theme.specialFrequencies[index]
                                || { key: "", shown: false, hz: 0, mode: "", filter: "", nr: "", flag: "", description: "" }
                            readonly property string khzText: String(entry.hz / 1000).replace(".", Theme.locale.decimalPoint)
                            // There the rig manages filter and NR itself (Main.qml recallMark).
                            readonly property bool dataMode: Choices.dataModes.indexOf(entry.mode) >= 0
                            function editFlag() { flagField.forceActiveFocus() }
                            Layout.fillWidth: true
                            Layout.maximumWidth: 900
                            spacing: 8
                            CheckBox {
                                objectName: "specialShown_" + specialRow.index
                                Layout.preferredWidth: specialColumn.shownWidth
                                Accessible.name: specialRow.entry.flag
                                checked: specialRow.entry.shown
                                onToggled: Theme.setSpecialFrequency(specialRow.index, "shown", checked)
                            }
                            TextField {
                                objectName: "specialKhz_" + specialRow.index
                                Layout.preferredWidth: specialColumn.khzWidth
                                horizontalAlignment: Text.AlignRight
                                text: specialRow.khzText
                                // From 70 MHz, what the Pluto receives, to 99 GHz.
                                validator: RegularExpressionValidator { regularExpression: /^([7-9]\d{4}|[1-9]\d{5,7})([.,]\d{1,3})?$/ }
                                onEditingFinished: {
                                    Theme.setSpecialFrequency(specialRow.index, "hz", Math.round(Number(text.replace(",", ".")) * 1000))
                                    text = Qt.binding(() => specialRow.khzText)
                                }
                                // Left with an invalid number: back to the stored one.
                                onActiveFocusChanged: if (!activeFocus) text = Qt.binding(() => specialRow.khzText)
                            }
                            ComboBox {
                                objectName: "specialMode_" + specialRow.index
                                Layout.preferredWidth: specialColumn.modeWidth
                                // RADE and RADE2 always, also without their library: a click
                                // on the tag then only tunes.
                                readonly property var keys: ["", ...new Set(dialog.radio.modes.concat("RADE", "RADE2"))].sort()
                                model: keys.map(k => k === "" ? "–" : k)
                                currentIndex: Math.max(0, keys.indexOf(specialRow.entry.mode))
                                onActivated: index => Theme.setSpecialFrequency(specialRow.index, "mode", keys[index])
                            }
                            ComboBox {
                                objectName: "specialFilter_" + specialRow.index
                                Layout.preferredWidth: specialColumn.filterWidth
                                readonly property var keys: ["", "fil0", "fil1", "fil2", "fil3"]
                                model: ["–", "FIL 0", "FIL 1", "FIL 2", "FIL 3"]
                                enabled: !specialRow.dataMode
                                currentIndex: Math.max(0, keys.indexOf(specialRow.entry.filter))
                                onActivated: index => Theme.setSpecialFrequency(specialRow.index, "filter", keys[index])
                            }
                            ComboBox {
                                objectName: "specialNr_" + specialRow.index
                                Layout.preferredWidth: specialColumn.nrWidth
                                readonly property var keys: ["", "off", "omlsa"]
                                model: ["–", "Off", "OM-LSA"]
                                enabled: !specialRow.dataMode
                                currentIndex: Math.max(0, keys.indexOf(specialRow.entry.nr))
                                onActivated: index => Theme.setSpecialFrequency(specialRow.index, "nr", keys[index])
                            }
                            TextField {
                                id: flagField
                                objectName: "specialFlag_" + specialRow.index
                                Layout.preferredWidth: specialColumn.flagWidth
                                maximumLength: 12
                                text: specialRow.entry.flag
                                onEditingFinished: {
                                    Theme.setSpecialFrequency(specialRow.index, "flag", text.trim())
                                    text = Qt.binding(() => specialRow.entry.flag)
                                }
                            }
                            TextField {
                                objectName: "specialDescription_" + specialRow.index
                                Layout.fillWidth: true
                                maximumLength: 60
                                text: specialRow.entry.description
                                // A long text shows its beginning, not its end.
                                onTextChanged: if (!activeFocus) cursorPosition = 0
                                onEditingFinished: {
                                    Theme.setSpecialFrequency(specialRow.index, "description", text.trim())
                                    text = Qt.binding(() => specialRow.entry.description)
                                }
                            }
                            Button {
                                objectName: "specialRemove_" + specialRow.index
                                text: qsTr("Löschen")
                                onClicked: {
                                    // An open input is applied to its own row before the rows move.
                                    forceActiveFocus()
                                    Theme.removeSpecialFrequency(specialRow.index)
                                }
                            }
                        }
                    }
                    RowLayout {
                        spacing: 6
                        Button {
                            objectName: "specialAdd"
                            text: qsTr("Hinzufügen")
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Neue Zeile mit der Frequenz des VFO")
                            onClicked: {
                                forceActiveFocus()
                                Theme.addSpecialFrequency(Math.round(dialog.radio.frequencyHz))
                                Qt.callLater(() => {
                                    const row = specialRows.itemAt(specialRows.count - 1)
                                    if (row)
                                        row.editFlag()
                                })
                            }
                        }
                        Button {
                            objectName: "specialReset"
                            text: qsTr("Standardwerte")
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Die fünf vorgegebenen Zeilen wie ab Werk, eigene Zeilen bleiben")
                            onClicked: {
                                forceActiveFocus()
                                Theme.resetSpecialFrequencies()
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // -- StyXmtr-Reporter ------------------------------------------------------
            // Who listens where on QO-100. Page 14, so that the numbers of the other
            // pages stay the same. For every radio and every layout.
            SettingsPage {
                id: reporterPage
                objectName: "reporterPage"
                readonly property var reporter: dialog.radio.reporter
                readonly property string stateText: {
                    switch (reporter.state) {
                    case "off": return qsTr("Ausgeschaltet")
                    case "starting": return qsTr("Meldung folgt in Kürze …")
                    case "online": return qsTr("Gemeldet um %1 UTC").arg(reporter.reportedAt.toISOString().slice(11, 16))
                    case "disconnected": return qsTr("Keine Meldung: kein Radio verbunden")
                    case "simulated": return qsTr("Keine Meldung: nachgebauter Transponder")
                    case "websdr": return qsTr("Keine Meldung: Web-SDR, nicht Ihr eigener Empfänger")
                    case "playback": return qsTr("Keine Meldung: I/Q-Wiedergabe")
                    case "band": return qsTr("Keine Meldung: außerhalb des QO-100-Schmalbandtransponders")
                    case "callsign": return qsTr("Keine Meldung: Rufzeichen fehlt oder ist ungültig")
                    case "blocked": return qsTr("Der Server nimmt dieses Rufzeichen nicht an")
                    case "rejected": return qsTr("Der Server nimmt die Meldung nicht an")
                    case "rate": return qsTr("Pause: zu viele Meldungen")
                    case "offline": return qsTr("Keine Verbindung zum Server, neuer Versuch folgt")
                    case "http": return qsTr("Der Server antwortet nicht wie erwartet, neuer Versuch folgt")
                    default: return ""
                    }
                }
                readonly property bool stateBad: ["callsign", "blocked", "rejected", "rate", "offline", "http"]
                                                 .indexOf(reporter.state) >= 0
                ColumnLayout {
                    width: reporterPage.availableWidth
                    spacing: 8
                    HintRow {
                        id: reporterRow
                        objectName: "reporterRow"
                        hint: qsTr("Zeigt anderen Stationen, auf welcher QO-100-Frequenz Sie hören. Rufzeichen, Empfangsfrequenz und Modus stehen dann für alle sichtbar im Internet, unter logrunner.dl1egl.de/StyXmtr-Reporter. StyXmtr meldet alle 5 Minuten und nach einem Frequenzwechsel, höchstens einmal je Minute. Beim Ausschalten verschwindet der Eintrag sofort.")
                        warning: dialog.radio.txCallsign === ""
                                 ? qsTr("Tragen Sie zuerst auf der Seite „Radio“ Ihr Rufzeichen ein.") : ""
                        CheckBox {
                            id: reporterBox
                            objectName: "reporterEnabled"
                            text: qsTr("Empfangsfrequenz melden")
                            // Switched on, it can be switched off in any case.
                            enabled: checked || dialog.radio.txCallsign !== ""
                            checked: reporterPage.reporter.enabled
                            onToggled: {
                                if (checked && !reporterPage.reporter.noticed) {
                                    checked = Qt.binding(() => reporterPage.reporter.enabled) // off until confirmed
                                    reporterNote.open()
                                } else {
                                    reporterPage.reporter.enabled = checked
                                }
                            }
                        }
                        Label {
                            objectName: "reporterState"
                            Layout.fillWidth: true
                            Layout.maximumWidth: reporterRow.leftWidth
                            wrapMode: Text.WordWrap
                            font.pixelSize: 12
                            color: reporterPage.stateBad ? Theme.warn : Theme.dim
                            text: reporterPage.stateText
                        }
                    }
                    HintRow {
                        hint: qsTr("Die Liste zeigt, wer gerade wo hört. Ein Doppelklick auf eine Zeile stimmt dorthin ab. Mitlesen können Sie auch, ohne selbst zu melden. Die Einstellungen schließen sich dabei.")
                        Button {
                            objectName: "reporterShowList"
                            text: qsTr("Liste anzeigen")
                            onClicked: {
                                dialog.reporterAfterClose = true
                                dialog.close()
                            }
                        }
                    }
                    HintRow {
                        hint: qsTr("Zeigt die Rufzeichen über dem Wasserfall, auf der Frequenz, auf der die Station hört. Ein Klick stellt Frequenz und Modus ein. Hören mehrere dort, steht die Anzahl dahinter, und der Hinweis unter der Maus nennt alle. Ihre anderen Marken haben Vorrang. Die Zeitspanne gilt auch für die Liste.")
                        CheckBox {
                            objectName: "reporterLabels"
                            text: qsTr("StyXmtr-Reporter-Label anzeigen")
                            checked: reporterPage.reporter.labels
                            onToggled: reporterPage.reporter.labels = checked
                        }
                        Label { text: qsTr("Meldungen der letzten"); color: Theme.text }
                        ComboBox {
                            objectName: "reporterSpan"
                            implicitWidth: 200
                            readonly property var values: [5, 10, 15, 30, 60]
                            model: values.map(m => qsTr("%1 min").arg(m))
                            currentIndex: values.indexOf(reporterPage.reporter.minutes)
                            onActivated: index => reporterPage.reporter.minutes = values[index]
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }
        }

        // "Fehlerbericht", "Registrierung" and "Über" at the bottom right, margins and spacing like the button bar on top.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 20
            Layout.topMargin: 6
            Layout.bottomMargin: 8
            spacing: 6
            Item { Layout.fillWidth: true }
            Button {
                objectName: "reportTab"
                implicitWidth: 120
                text: tabs.pages[tabs.reportIndex].text
                font.pixelSize: 12
                checked: tabs.currentIndex === tabs.reportIndex
                highlighted: checked
                onClicked: tabs.currentIndex = tabs.reportIndex
            }
            Button {
                objectName: "registrationTab"
                implicitWidth: 120
                text: tabs.pages[tabs.registrationIndex].text
                font.pixelSize: 12
                checked: tabs.currentIndex === tabs.registrationIndex
                highlighted: checked
                onClicked: tabs.currentIndex = tabs.registrationIndex
            }
            Button {
                objectName: "aboutTab"
                implicitWidth: 120
                text: tabs.pages[tabs.aboutIndex].text
                font.pixelSize: 12
                checked: tabs.currentIndex === tabs.aboutIndex
                highlighted: checked
                onClicked: tabs.currentIndex = tabs.aboutIndex
            }
        }
    }
}
