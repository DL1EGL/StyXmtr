// Ten-key pad for the frequency, opened by a long press on the large
// frequency display (requested by the author, 21 Dec 2026). Digits and the
// decimal separator go into the entry; MHz, kHz and Hz apply it in that unit,
// like the unit next to the entry field of the VFO group, and Enter applies it
// in the unit last used there (same setting, ui/frequencyEntry), and so does the
// Enter button right of „Abbrechen“, for a touch screen. Built like the
// confirmation K21: a small window inside the window with a title bar.
import QtQuick
import QtCore
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

Popup {
    id: root
    objectName: "frequencyKeypad"
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: Theme.popup; border.color: Theme.highlight; border.width: 2; radius: 6 }

    // The frequency to tune to, in Hz.
    signal entered(double hz)

    property string entry: ""
    property string message: ""
    // The decimal separator of the language, as Theme.num writes it.
    readonly property string separator: Theme.num(1.5, 1).charAt(1)

    Settings {
        id: entryStore
        category: "ui/frequencyEntry"
        property string unit: "mhz"
    }

    onOpened: {
        entry = ""
        message = ""
        content.forceActiveFocus()
    }

    // What the Pluto receives directly and the QO-100 downlink via the LNB,
    // as for the entry field of the VFO group (VfoBlock.reachableHz).
    function reachableHz(hz) {
        return (hz >= 70e6 && hz <= 6e9) || (hz >= 10.45e9 && hz <= 10.5e9)
    }
    function type(key) {
        message = ""
        if (key === "sep") {
            if (entry.indexOf(separator) < 0)
                entry = (entry === "" ? "0" : entry) + separator
        } else if (entry.length < 14) {
            entry += key
        }
    }
    function erase() {
        message = ""
        entry = entry.slice(0, -1)
    }
    function apply(unit) {
        const value = Number(entry.replace(separator, "."))
        if (entry === "" || !isFinite(value) || value <= 0)
            return
        const hz = Math.round(value * ({ hz: 1, khz: 1e3, mhz: 1e6 })[unit])
        entryStore.unit = unit
        if (!reachableHz(hz)) {
            message = qsTr("%1 MHz liegt außerhalb dessen, was StyXmtr empfangen kann.").arg(Theme.num(hz / 1e6, 6))
            return
        }
        entered(hz)
        close()
    }

    function key(event) {
        if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) {
            type(String(event.key - Qt.Key_0))
        } else if (event.key === Qt.Key_Comma || event.key === Qt.Key_Period) {
            type("sep")
        } else if (event.key === Qt.Key_Backspace) {
            erase()
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            apply(entryStore.unit)
        } else {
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
        focus: true
        Keys.onPressed: event => root.key(event)
        Rectangle {
            objectName: "frequencyKeypadTitleBar"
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
                text: qsTr("Frequenz eingeben")
            }
        }
        ColumnLayout {
            Layout.margins: 12
            spacing: 10
            // The entry, right-aligned like a calculator; empty: an example in the last unit.
            Rectangle {
                Layout.preferredWidth: keysRow.implicitWidth
                implicitHeight: 40
                color: Theme.field
                border.color: Theme.border
                radius: 4
                Label {
                    objectName: "frequencyKeypadEntry"
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    font.family: Fonts.mono
                    font.pixelSize: 24
                    color: root.entry === "" ? Theme.dim : Theme.text
                    text: root.entry !== "" ? root.entry
                        : ({ hz: Theme.num(10489750000, 0), khz: Theme.num(10489750, 0), mhz: Theme.num(10489.75, 3) })[entryStore.unit] || ""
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
                // The units apply the entry, like Enter in the field of the VFO group.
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
                            highlighted: entryStore.unit === modelData[0]
                            enabled: root.entry !== ""
                            onClicked: root.apply(modelData[0])
                        }
                    }
                    Key {
                        objectName: "keypadClear"
                        implicitWidth: 72
                        text: "C"
                        onClicked: { root.entry = ""; root.message = "" }
                    }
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
                // Enter for a touch screen: applies in the unit marked, like Enter on the keyboard.
                Button {
                    objectName: "keypadEnter"
                    highlighted: true
                    text: qsTr("Enter (%1)").arg(({ hz: "Hz", khz: "kHz", mhz: "MHz" })[entryStore.unit] || "")
                    focusPolicy: Qt.NoFocus
                    enabled: root.entry !== ""
                    onClicked: root.apply(entryStore.unit)
                }
            }
        }
    }
}
