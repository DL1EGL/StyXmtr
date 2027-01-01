// The VFO controls below the instruments: VFO A, VFO B and Split stacked on the
// left, A = B, B = A and A ⇄ B to their right; below them RIT and XIT as
// buttons with their offset.
import QtQuick
import QtCore
import QtQuick.Controls
import QtQuick.Controls.Fusion.impl
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: "vfoBlock"
    required property var radio
    readonly property var v: radio.vfo || ({})
    readonly property bool usable: radio.connected && v.vfo !== undefined
    // RIT and XIT are fine tuning: always 10 Hz, independent of the tuning step
    // of the frequency display.
    readonly property int step: 10
    // Auto-VFO and Auto-RIT (only USB/LSB on QO-100); the status text comes from the main window.
    property string autoVfoText: ""
    readonly property var av: radio.autoVfo || ({})
    readonly property var ar: radio.autoRit || ({})
    readonly property bool qo100: (radio.band || {}).band === "qo100"
    readonly property bool ssb: radio.mode === "USB" || radio.mode === "LSB"
    spacing: 6 // button rows of the sidebar 6 px

    // Frequency entry with the unit to its right: Hz, kHz or MHz, comma or
    // point as decimal separator. The choice is remembered.
    Settings {
        id: entryStore
        category: "ui/frequencyEntry"
        property string unit: "mhz"
    }
    // Entry in Hz (previously only MHz worked). The large display separates
    // thousands with points (10.489.750.000) - typed like that the field
    // rejected it, except in MHz with exactly one separator. Now:
    // * several identical separators are thousands separators (10.489.750 kHz),
    // * point and comma mixed: the last one is the decimal separator,
    // * a single separator is the decimal separator, in Hz the thousands separator,
    // * an appended unit (Hz, kHz, MHz, GHz or k, M, G) takes precedence over the selection.
    // NaN = unreadable.
    // Without an appended unit nobody has to type a point or comma (previously
    // "144" with kHz selected became 0.144 MHz): if the selected unit does not
    // give a frequency StyXmtr can receive, the first of MHz, kHz, Hz that does
    // applies - 144 becomes 144 MHz, 144300 becomes 144.300 MHz, 10489750
    // becomes 10489.750 MHz. If none fits, the selected unit stays (and the
    // message explains why it does not work).
    function entryHz(text, unit) {
        const chosen = entryHzIn(text, unit)
        if (!isFinite(chosen.hz) || chosen.typedUnit || reachableHz(chosen.hz))
            return chosen.hz
        for (const other of ["mhz", "khz", "hz"]) {
            if (other === unit)
                continue
            const hz = entryHzIn(text, other).hz
            if (reachableHz(hz))
                return hz
        }
        return chosen.hz
    }
    // From where the radio in use receives directly (RadioProfiles::lowestMhz) to 6 GHz, and
    // the QO-100 downlink via the LNB.
    function reachableHz(hz) {
        return (hz >= (radio.activeRadio.lowest_mhz || 70) * 1e6 && hz <= 6e9) || (hz >= 10.45e9 && hz <= 10.5e9)
    }
    function entryHzIn(text, unit) {
        const m = String(text).replace(/\s+/g, "").toLowerCase().match(/^([\d.,]+)(hz|khz|mhz|ghz|k|m|g)?$/)
        if (!m)
            return { hz: NaN, typedUnit: false }
        const units = { hz: "hz", k: "khz", khz: "khz", m: "mhz", mhz: "mhz", g: "ghz", ghz: "ghz" }
        const u = m[2] ? units[m[2]] : unit
        let n = m[1]
        const dots = (n.match(/\./g) || []).length
        const commas = (n.match(/,/g) || []).length
        if (dots > 0 && commas > 0) {
            const decimal = n.lastIndexOf(".") > n.lastIndexOf(",") ? "." : ","
            n = n.split(decimal === "." ? "," : ".").join("").replace(decimal, ".")
        } else if (dots + commas > 1 || (dots + commas === 1 && u === "hz")) {
            n = n.replace(/[.,]/g, "")
        } else {
            n = n.replace(",", ".")
        }
        if (n === "" || n === ".")
            return { hz: NaN, typedUnit: false }
        const factor = ({ hz: 1, khz: 1e3, mhz: 1e6, ghz: 1e9 })[u] || 1e6
        return { hz: Number(n) * factor, typedUnit: !!m[2] }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        TextField {
            id: frequencyEntry
            objectName: "frequencyEntry"
            Layout.fillWidth: true
            placeholderText: ({ hz: Theme.num(10489750000, 0), khz: Theme.num(10489750, 0), mhz: Theme.num(10489.75, 3) })[entryStore.unit] || ""
            enabled: root.radio.connected
            // Digits, point, comma, spaces and a unit at the end.
            validator: RegularExpressionValidator { regularExpression: /^[\d.,\s]*[kKmMgG]?([hH][zZ]?)?\s*$/ }
            ToolTip.visible: hovered && text === ""
            ToolTip.delay: 600
            ToolTip.text: qsTr("Frequenz mit Tausenderpunkten (10.489.750). Angehängte Einheit (kHz, M) überschreibt die Auswahl")
            onAccepted: {
                const hz = root.entryHz(text, entryStore.unit)
                if (isFinite(hz) && hz > 0) {
                    root.radio.setFrequency(Math.round(hz))
                    text = ""
                    focus = false // the arrow keys then belong to the frequency display again
                }
            }
            Keys.onEscapePressed: {
                text = ""
                focus = false
            }
        }
        ComboBox {
            objectName: "frequencyUnit"
            // Release the focus after choosing, so that the arrow keys tune again
            // (same as CtlChoice).
            popup.onClosed: focus = false
            implicitWidth: 76
            readonly property var keys: ["hz", "khz", "mhz"]
            model: ["Hz", "kHz", "MHz"]
            currentIndex: Math.max(0, keys.indexOf(entryStore.unit))
            onActivated: index => entryStore.unit = keys[index]
        }
    }

    GridLayout {
        columns: 2
        columnSpacing: 6
        rowSpacing: 6
        Layout.fillWidth: true
        Button {
            objectName: "vfoA"
            text: "VFO A"
            Layout.fillWidth: true
            checkable: true
            checked: root.v.vfo === "a"
            highlighted: checked
            enabled: root.usable
            onClicked: root.radio.setVfo("vfo_a")
        }
        Button {
            text: "A = B"
            Layout.fillWidth: true
            enabled: root.usable
            onClicked: root.radio.setVfo("vfo_equalize")
        }
        Button {
            objectName: "vfoB"
            text: "VFO B"
            Layout.fillWidth: true
            checkable: true
            checked: root.v.vfo === "b"
            highlighted: checked
            enabled: root.usable
            onClicked: root.radio.setVfo("vfo_b")
        }
        Button {
            objectName: "vfoBToA"
            text: "B = A"
            Layout.fillWidth: true
            enabled: root.usable
            onClicked: root.radio.setVfo("vfo_b_to_a")
        }
        Button {
            objectName: "splitButton"
            visible: !root.radio.receiveOnly
            text: "Split"
            Layout.fillWidth: true
            checkable: true
            checked: !!root.v.split
            highlighted: checked
            enabled: root.usable
            onClicked: root.radio.setVfo("split", checked)
        }
        Button {
            text: "A ⇄ B"
            Layout.columnSpan: root.radio.receiveOnly ? 2 : 1 // without Split beside it
            Layout.fillWidth: true
            enabled: root.usable
            onClicked: root.radio.setVfo("vfo_swap")
        }
    }

    // RIT and XIT: the button switches, the slider next to it is the offset. Two
    // fixed rows instead of a Repeater, so that findChild finds the buttons.
    // Width of the values to the right of RIT and XIT: the longest, "+2500 Hz".
    FontMetrics { id: offsetMetrics }
    readonly property int offsetValueWidth: Math.ceil(offsetMetrics.advanceWidth("+2500 Hz")) + 2
    component OffsetRow: RowLayout {
        id: line
        property string key
        property string offsetKey
        property string name
        property string buttonName
        property string tip
        readonly property bool autoRit: key === "rit" && !!(root.radio.autoRit || {}).active
        Layout.fillWidth: true
        spacing: 6
        Button {
            objectName: line.buttonName
            text: line.name
            implicitWidth: 56
            checkable: true
            checked: !!root.v[line.key]
            highlighted: checked
            enabled: root.usable
            onClicked: root.radio.setVfo(line.key, checked)
            // Long click: offset to 0 Hz without toggling RIT/XIT. After
            // pressAndHold no clicked follows, the state stays.
            onPressAndHold: root.radio.setVfo(line.offsetKey, 0)
            ToolTip.visible: hovered
            ToolTip.delay: 800
            ToolTip.text: qsTr("Klick = ein/aus, lang drücken = Ablage 0 Hz")
        }
        Slider {
            id: offsetSlider
            objectName: line.key + "Slider"
            Layout.fillWidth: true
            from: -2500; to: 2500
            stepSize: root.step
            snapMode: Slider.SnapAlways
            enabled: root.usable && !line.autoRit
            // The fill starts at 0 Hz: to the left for a negative, to the right
            // for a positive offset, none at 0 Hz.
            // The groove of the Fusion style has a start for this (offset).
            background: SliderGroove {
                readonly property real zero: (0 - offsetSlider.from) / (offsetSlider.to - offsetSlider.from)
                control: offsetSlider
                offset: Math.min(zero, offsetSlider.visualPosition)
                progress: Math.max(zero, offsetSlider.visualPosition)
                visualProgress: offsetSlider.visualPosition
            }
            onMoved: root.radio.setVfo(line.offsetKey, Math.round(value))
            ToolTip.visible: hovered
            ToolTip.text: line.tip
            // Mouse wheel: one step, with Shift ten - like the other sliders.
            StepWheel {
                onSteps: function (count, modifiers) {
                    if (!offsetSlider.enabled)
                        return
                    const steps = (modifiers & Qt.ShiftModifier) ? 10 : 1
                    const next = Math.max(offsetSlider.from, Math.min(offsetSlider.to,
                                          offsetSlider.value + count * steps * offsetSlider.stepSize))
                    offsetSlider.value = next
                    root.radio.setVfo(line.offsetKey, Math.round(next))
                }
            }
        }
        Binding {
            target: offsetSlider
            property: "value"
            value: Math.round(root.v[line.offsetKey] || 0)
            when: !offsetSlider.pressed
            restoreMode: Binding.RestoreNone
        }
        Label {
            // As wide as the longest value: then the gap to the slider on the right
            // is as small as the one on the left to the button.
            Layout.preferredWidth: root.offsetValueWidth
            horizontalAlignment: Text.AlignRight
            color: Theme.text
            text: (offsetSlider.value > 0 ? "+" : "") + Math.round(offsetSlider.value) + " Hz"
        }
    }
    OffsetRow { key: "rit"; offsetKey: "rit_offset"; name: "RIT"; buttonName: "ritBox"; tip: qsTr("Ablage") }
    OffsetRow { key: "xit"; offsetKey: "xit_offset"; name: "XIT"; buttonName: "xitBox"; tip: qsTr("XIT-Ablage"); visible: !root.radio.receiveOnly }

    // Auto-VFO and Auto-RIT side by side below XIT; both need the I/Q of QO-100, which a
    // Web-SDR does not deliver.
    RowLayout {
        visible: !root.radio.activeRadio.web
        Layout.fillWidth: true
        spacing: 6
        Button {
            objectName: "autoVfoButton"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: "Auto-VFO"
            highlighted: root.av.state === "listening"
            enabled: root.usable && root.qo100 && root.ssb && !root.ar.active
            onClicked: root.av.state === "listening" ? root.radio.autoVfoCancel() : root.radio.autoVfoStart()
            ToolTip.visible: hovered
            ToolTip.text: root.ssb ? qsTr("VFO auf Gegenstation (einmalig)")
                                   : qsTr("Nur in USB und LSB.")
        }
        Button {
            objectName: "autoRitBox"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: "Auto-RIT"
            checkable: true
            checked: !!root.ar.active
            highlighted: checked
            enabled: root.usable && ((root.qo100 && root.ssb) || checked)
            onClicked: root.radio.setAutoRit(checked)
            ToolTip.visible: hovered
            ToolTip.text: root.ssb ? qsTr("RX-Ablage folgt der Gegenstation, TX bleibt")
                                   : qsTr("Nur in USB und LSB.")
        }
    }
    Label {
        objectName: "autoVfoState"
        Layout.fillWidth: true
        visible: text !== "" && !root.radio.activeRadio.web
        wrapMode: Text.WordWrap
        color: Theme.dim
        font.pixelSize: 12
        text: root.ar.active ? qsTr("RIT %1 Hz").arg(Math.round(root.ar.rit_hz || 0)) : root.autoVfoText
    }
}
