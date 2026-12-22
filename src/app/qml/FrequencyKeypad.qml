// Ten-key pad for the frequency, opened by a long press on the large
// frequency display (requested by the author, 21 Dec 2026). It opens with the
// frequency of the VFO in the entry, selected: the first digit replaces it
// (requested by the author, 22 Dec 2026). The entry is a text field with a
// cursor (since 22 Dec 2026, reported by the author: the frequency could not be
// edited): a click or the arrow keys place the cursor, digits go in there, ⌫ and
// Del remove before and after it. „Kopieren“ and „Einfügen“ (and Ctrl+C, Ctrl+V)
// use the clipboard; a pasted frequency may carry spaces and its unit. The right
// mouse button on the entry opens a menu with Cut, Copy, Paste and Select all
// (reported by the author, 22 Dec 2026: copy and paste did not go with the mouse;
// Qt 6.8 gives a text field no menu of its own).
// MHz, kHz and Hz choose the unit, also before the first digit; the entry is
// rewritten in the new unit, so the frequency stays. Enter on the keyboard and
// the Enter button right of „Abbrechen“ (for a touch screen) apply it; the unit
// is remembered like the one next to the entry field of the VFO group (same
// setting, ui/frequencyEntry). Built like the confirmation K21: a small window
// inside the window with a title bar, which moves the pad when dragged
// (requested by the author, 22 Dec 2026).
import QtQuick
import QtCore
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

Popup {
    id: root
    objectName: "frequencyKeypad"
    parent: Overlay.overlay
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: Theme.popup; border.color: Theme.highlight; border.width: 2; radius: 6 }

    // The frequency to tune to, in Hz.
    signal entered(double hz)

    // The entry: the text of the field.
    property alias entry: input.text
    property string message: ""
    // The frequency of the VFO, in Hz: the entry when the pad opens.
    property double vfoHz: 0
    // The unit chosen on the pad.
    property string unit: "mhz"
    readonly property var unitScale: ({ hz: 1, khz: 1e3, mhz: 1e6 })
    readonly property int maxLength: 14
    // The decimal separator of the language, as Theme.num writes it.
    readonly property string separator: Theme.num(1.5, 1).charAt(1)

    Settings {
        id: entryStore
        category: "ui/frequencyEntry"
        property string unit: "mhz"
    }

    // In the middle of the window every time it opens.
    onAboutToShow: {
        unit = entryStore.unit in unitScale ? entryStore.unit : "mhz"
        entry = format(vfoHz, unit)
        input.selectAll()
        message = ""
        x = Math.max(0, Math.round((parent.width - implicitWidth) / 2))
        y = Math.max(0, Math.round((parent.height - implicitHeight) / 2))
    }
    onOpened: {
        input.forceActiveFocus()
        input.selectAll()
    }

    // A frequency as the entry in a unit: without grouping, the decimals
    // down to the hertz, trailing zeros left out.
    function format(hz, unit) {
        if (!(hz > 0))
            return ""
        let text = Theme.freq(hz / unitScale[unit], ({ hz: 0, khz: 3, mhz: 6 })[unit]).split(Theme.groupSpace).join("")
        if (text.indexOf(separator) >= 0)
            text = text.replace(/0+$/, "").replace(new RegExp("\\" + separator + "$"), "")
        return text
    }
    function valueHz() {
        const value = Number(entry.replace(separator, "."))
        return entry === "" || !isFinite(value) ? 0 : Math.round(value * unitScale[unit])
    }
    // Another unit: the entry is rewritten in it, so the frequency stays.
    function choose(newUnit) {
        message = ""
        const hz = valueHz()
        const allSelected = entry !== "" && input.selectedText === entry
        unit = newUnit
        if (hz > 0) {
            entry = format(hz, newUnit)
            if (allSelected)
                input.selectAll()
            else
                input.cursorPosition = entry.length
        }
    }

    // What the Pluto receives directly and the QO-100 downlink via the LNB,
    // as for the entry field of the VFO group (VfoBlock.reachableHz).
    function reachableHz(hz) {
        return (hz >= 70e6 && hz <= 6e9) || (hz >= 10.45e9 && hz <= 10.5e9)
    }
    // Text in place of the selection, or at the cursor.
    function put(text) {
        const from = input.selectionStart, to = input.selectionEnd
        entry = entry.slice(0, from) + text + entry.slice(to)
        input.cursorPosition = from + text.length
    }
    // A digit or the separator ("sep") at the cursor, in place of the selection.
    function type(key) {
        message = ""
        const rest = entry.slice(0, input.selectionStart) + entry.slice(input.selectionEnd)
        if (key === "sep") {
            if (rest.indexOf(separator) >= 0)
                return
            put(input.selectionStart === 0 ? "0" + separator : separator)
        } else if (rest.length < maxLength) {
            put(key)
        }
    }
    // ⌫: the selection, or the character before the cursor.
    function erase() {
        message = ""
        if (input.selectedText === "" && input.cursorPosition > 0)
            input.select(input.cursorPosition - 1, input.cursorPosition)
        put("")
    }
    function clear() {
        message = ""
        entry = ""
    }
    // „Kopieren“: the selection, or the whole entry.
    function copy() {
        message = ""
        if (input.selectedText !== "") {
            input.copy()
            return
        }
        input.selectAll()
        input.copy()
        input.deselect()
        input.cursorPosition = entry.length
    }
    // „Ausschneiden“ in the menu: the selection into the clipboard and out of the entry.
    function cut() {
        if (input.selectedText === "")
            return
        copy()
        put("")
    }
    // „Einfügen“: the clipboard, read through a hidden field. Spaces go (also the
    // narrow ones of the frequency display), „.“ and „,“ become the separator; a
    // unit at the end (Hz, kHz, MHz) is chosen. Anything else, or more than one
    // separator, is no frequency: the entry stays and the pad says so.
    function paste() {
        clipboardProbe.text = ""
        clipboardProbe.paste()
        let text = clipboardProbe.text.replace(/[\s\u00a0\u202f]+/g, "")
        clipboardProbe.text = ""
        const unitMatch = /(mhz|khz|hz)$/i.exec(text)
        if (unitMatch)
            text = text.slice(0, -unitMatch[1].length)
        text = text.replace(/[.,]/g, separator)
        const rest = entry.slice(0, input.selectionStart) + entry.slice(input.selectionEnd)
        if (!/^[0-9]*$/.test(text.replace(separator, "")) || text.split(separator).length > 2 || text === ""
                || (text.indexOf(separator) >= 0 && rest.indexOf(separator) >= 0)
                || rest.length + text.length > maxLength) {
            message = qsTr("In der Zwischenablage steht keine Frequenz.")
            return
        }
        message = ""
        if (unitMatch) {
            entry = ""
            unit = unitMatch[1].toLowerCase()
        }
        put(text.charAt(0) === separator && input.selectionStart === 0 ? "0" + text : text)
    }
    function apply() {
        const hz = valueHz()
        if (hz <= 0)
            return
        entryStore.unit = unit
        if (!reachableHz(hz)) {
            message = qsTr("%1 MHz liegt außerhalb dessen, was StyXmtr empfangen kann.").arg(Theme.num(hz / 1e6, 6))
            return
        }
        entered(hz)
        close()
    }

    // Keys in the field: digits and the separator through type(), Backspace
    // through erase(), Enter applies, Ctrl+C and Ctrl+V like the two buttons.
    // Cursor keys, Del, Home, End, Shift for selecting and Ctrl+X, Ctrl+A stay
    // with the field; other characters are dropped.
    function key(event) {
        if (event.matches(StandardKey.Paste)) {
            paste()
        } else if (event.matches(StandardKey.Copy)) {
            copy()
        } else if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9 && !(event.modifiers & Qt.ControlModifier)) {
            type(String(event.key - Qt.Key_0))
        } else if (event.key === Qt.Key_Comma || event.key === Qt.Key_Period) {
            type("sep")
        } else if (event.key === Qt.Key_Backspace) {
            erase()
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            apply()
        } else if (event.text.length === 1 && event.text >= " " && !(event.modifiers & Qt.ControlModifier)) {
            // a letter or other sign: not part of a frequency
        } else {
            message = ""
            return
        }
        event.accepted = true
    }

    component Key: Button {
        implicitWidth: 56
        implicitHeight: 32
        focusPolicy: Qt.NoFocus // the keys of the keyboard stay with the pad
    }

    ColumnLayout {
        id: content
        spacing: 0
        Rectangle {
            objectName: "frequencyKeypadTitleBar"
            Layout.fillWidth: true
            Layout.margins: 2 // inside the frame
            Layout.bottomMargin: 0
            implicitHeight: 28
            color: Theme.shadow
            topLeftRadius: 4
            topRightRadius: 4
            // Reads the clipboard for „Einfügen“; never shown. Here and not beside
            // the content: a second child would leave the popup without a size.
            TextInput {
                id: clipboardProbe
                visible: false
            }
            // Dragging the title bar moves the pad, within the window. Measured in
            // the scene: the bar moves along with the pad.
            DragHandler {
                id: titleDrag
                objectName: "frequencyKeypadDrag"
                target: null
                property point from
                onActiveChanged: if (active) from = Qt.point(root.x, root.y)
                onCentroidChanged: {
                    if (!active)
                        return
                    const dx = centroid.scenePosition.x - centroid.scenePressPosition.x
                    const dy = centroid.scenePosition.y - centroid.scenePressPosition.y
                    root.x = Math.max(0, Math.min(root.parent.width - root.width, Math.round(from.x + dx)))
                    root.y = Math.max(0, Math.min(root.parent.height - root.height, Math.round(from.y + dy)))
                }
            }
            Label {
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.text
                font.bold: true
                text: qsTr("Frequenz eingeben")
            }
        }
        ColumnLayout {
            Layout.margins: 12
            spacing: 10
            // The entry, right-aligned like a calculator; empty: an example in the unit
            // chosen. The frequency of the VFO stands marked like selected text.
            Rectangle {
                Layout.preferredWidth: keysRow.implicitWidth
                implicitHeight: 40
                color: Theme.field
                border.color: Theme.border
                radius: 4
                // An example in the unit chosen while the field is empty.
                Label {
                    objectName: "frequencyKeypadExample"
                    visible: root.entry === ""
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    font.family: Fonts.mono
                    font.pixelSize: 24
                    color: Theme.dim
                    text: ({ hz: Theme.num(10489750000, 0), khz: Theme.num(10489750, 0), mhz: Theme.num(10489.75, 3) })[root.unit] || ""
                }
                TextInput {
                    id: input
                    objectName: "frequencyKeypadEntry"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    horizontalAlignment: TextInput.AlignRight
                    clip: true
                    font.family: Fonts.mono
                    font.pixelSize: 24
                    color: Theme.text
                    selectionColor: Theme.highlight
                    selectedTextColor: Theme.highlightText
                    selectByMouse: true
                    // Keep the selection while a key of the pad is clicked.
                    persistentSelection: true
                    focus: true
                    Keys.onPressed: event => root.key(event)
                    // The right mouse button: the menu, at the pointer. A MouseArea that
                    // takes only that button, so the field keeps its selection.
                    MouseArea {
                        objectName: "frequencyKeypadMenuArea"
                        anchors.fill: parent
                        acceptedButtons: Qt.RightButton
                        cursorShape: Qt.IBeamCursor
                        onClicked: (mouse) => {
                            input.forceActiveFocus()
                            editMenu.popup(input, mouse.x, mouse.y)
                        }
                    }
                }
                Menu {
                    id: editMenu
                    objectName: "frequencyKeypadMenu"
                    MenuItem {
                        objectName: "frequencyKeypadCut"
                        text: qsTr("Ausschneiden")
                        enabled: input.selectedText !== ""
                        onTriggered: root.cut()
                    }
                    MenuItem {
                        objectName: "frequencyKeypadMenuCopy"
                        text: qsTr("Kopieren")
                        enabled: root.entry !== ""
                        onTriggered: root.copy()
                    }
                    MenuItem {
                        objectName: "frequencyKeypadMenuPaste"
                        text: qsTr("Einfügen")
                        onTriggered: root.paste()
                    }
                    MenuItem {
                        objectName: "frequencyKeypadSelectAll"
                        text: qsTr("Alles auswählen")
                        enabled: root.entry !== ""
                        onTriggered: input.selectAll()
                    }
                    onClosed: input.forceActiveFocus()
                }
            }
            RowLayout {
                id: keysRow
                spacing: 6
                GridLayout {
                    columns: 3
                    columnSpacing: 6
                    rowSpacing: 6
                    Repeater {
                        model: ["7", "8", "9", "4", "5", "6", "1", "2", "3"]
                        delegate: Key {
                            required property string modelData
                            objectName: "keypadDigit" + modelData
                            text: modelData
                            onClicked: root.type(modelData)
                        }
                    }
                    Key { objectName: "keypadSeparator"; text: root.separator; onClicked: root.type("sep") }
                    Key { objectName: "keypadDigit0"; text: "0"; onClicked: root.type("0") }
                    Key { objectName: "keypadErase"; text: "⌫"; onClicked: root.erase() }
                }
                // The units choose the unit, also before the first digit; Enter applies.
                ColumnLayout {
                    Layout.alignment: Qt.AlignTop
                    spacing: 6
                    Repeater {
                        model: [["mhz", "MHz"], ["khz", "kHz"], ["hz", "Hz"]]
                        delegate: Key {
                            required property var modelData
                            objectName: "keypadUnit_" + modelData[0]
                            implicitWidth: 72
                            text: modelData[1]
                            highlighted: root.unit === modelData[0]
                            onClicked: root.choose(modelData[0])
                        }
                    }
                    Key {
                        objectName: "keypadClear"
                        implicitWidth: 72
                        text: "C"
                        onClicked: root.clear()
                    }
                }
            }
            // The clipboard, for a touch screen as well (requested by the author, 22 Dec 2026).
            RowLayout {
                Layout.preferredWidth: keysRow.implicitWidth
                spacing: 6
                Key {
                    objectName: "keypadCopy"
                    Layout.fillWidth: true
                    text: qsTr("Kopieren")
                    enabled: root.entry !== ""
                    onClicked: root.copy()
                }
                Key {
                    objectName: "keypadPaste"
                    Layout.fillWidth: true
                    text: qsTr("Einfügen")
                    onClicked: root.paste()
                }
            }
            Label {
                objectName: "frequencyKeypadMessage"
                visible: root.message !== ""
                Layout.preferredWidth: keysRow.implicitWidth
                wrapMode: Text.WordWrap
                color: Theme.warn
                text: root.message
            }
            // „Abbrechen“ at the left edge, Enter at the right edge, empty between.
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Button {
                    objectName: "keypadCancel"
                    text: qsTr("Abbrechen")
                    focusPolicy: Qt.NoFocus
                    onClicked: root.close()
                }
                Item { Layout.fillWidth: true }
                // Enter for a touch screen: applies in the unit chosen, like Enter on the keyboard.
                Button {
                    objectName: "keypadEnter"
                    highlighted: true
                    text: qsTr("Enter (%1)").arg(({ hz: "Hz", khz: "kHz", mhz: "MHz" })[root.unit] || "")
                    focusPolicy: Qt.NoFocus
                    enabled: root.entry !== ""
                    onClicked: root.apply()
                }
            }
        }
    }
}
