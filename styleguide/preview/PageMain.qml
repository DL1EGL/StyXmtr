// Replica of the StyXmtr main window (layout 1) built from the style guide components.
// Sidebar and status bar carry exactly the values of the reference screenshot
// screenshots/original/main_dark_tx.png (QO-100, USB, PTT on) and are compared
// with it pixel by pixel (tools/compare_shots.py). The main column on the
// left shows spectrum and waterfall with demo data and is not compared.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyleGuide

Item {
    id: page

    // -- Dimensions as in Main.qml: page x 8, spacing 12, sidebar 250 + 16, ScrollBar 20
    readonly property int scrollBarWidth: 20
    readonly property int sidebarX: width - scrollBarWidth - 16 - Theme.sidebarWidth
    readonly property real halfGap: Math.max(0, (ptt.implicitHeight + 2 * sidebar.spacing) / 2 - 2 * sidebar.spacing)

    // -- Demo data for spectrum and waterfall (reproducible, LCG)
    readonly property real lowHz: 10489.5e6
    readonly property real highHz: 10490.0e6
    property int seed: 12345
    function random() {
        seed = (seed * 1103515245 + 12345) % 2147483648
        return seed / 2147483648
    }
    function sweep(n) {
        const out = []
        for (let i = 0; i < n; ++i) {
            let v = 22 + random() * 10
            const carrier = Math.abs(i - 491)
            if (carrier < 6)
                v = Math.max(v, 150 - carrier * 22)
            if (i > 960)
                v = Math.max(v, 30 + (i - 960) * 1.4 + random() * 20)
            out.push(Math.min(160, Math.round(v)))
        }
        return out
    }
    Component.onCompleted: {
        for (let r = 0; r < 600; ++r)
            scope.addSweep(sweep(1024), lowHz, highHz, r === 599 ? [491] : [])
    }

    // ===== Main column (x 16, up to 8 before the sidebar minus spacing 12) =====
    ColumnLayout {
        x: 16
        width: page.sidebarX - 12 - 8 - 16
        spacing: 0

        SgSpotStrip {
            Layout.fillWidth: true
            lowHz: page.lowHz
            highHz: page.highHz
            spots: [{ dx: "DL1ABC", hz: 10489.62e6 }, { dx: "G4XYZ", hz: 10489.625e6 }, { dx: "PY2DEF", hz: 10489.91e6 }]
            memories: [{ hz: 10489.8e6 }, null, { hz: 10489.7e6 }]
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 420
            SgScope {
                id: scope
                anchors.fill: parent
                spectrumFraction: 0.2
                rangeDb: 60
                unit: "s"
                s9BelowDb: 6
                peakLabel: 4
                vfoHz: 10489.8e6
                vfoName: "A"
                mode: "USB"
                filterWidthHz: 2700
            }
            SgSplitHandle {
                fraction: 0.2
                tip: "Aufteilung zwischen Kurve und Wasserfall"
            }
            SgBandplanStrip {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                lowHz: page.lowHz
                highHz: page.highHz
                plan: [[10489.5e6, 10489.54e6, "cw", "CW"], [10489.54e6, 10489.58e6, "digital", "DIGI NB"],
                       [10489.58e6, 10489.65e6, "digital", "DIGI"], [10489.65e6, 10489.745e6, "phone", "SSB"],
                       [10489.745e6, 10489.755e6, "beacon", ""], [10489.755e6, 10489.85e6, "phone", "SSB"],
                       [10489.85e6, 10489.99e6, "other", "MIX"], [10489.99e6, 10490.0e6, "beacon", ""]]
                marks: [[10489.86e6, "Demo-Marke"], [10489.865e6, "Demo-Marke"]]
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 2
            Label { text: "10489.500 MHz"; color: Theme.dim; Layout.preferredWidth: 140 }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                color: Theme.dim
                font.pixelSize: 12
                text: "Downlink 10.489.800,000 kHz, Uplink 2.400.300,000 kHz"
            }
            Label { text: "10490.000 MHz"; color: Theme.dim; Layout.preferredWidth: 140; horizontalAlignment: Text.AlignRight }
        }
        // Frequency row in narrow mode (as Main.qml does when space is short): the
        // display alone in row 0, below it the controls on the left and right.
        GridLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            columns: 3
            columnSpacing: 8
            rowSpacing: 4
            SgFrequencyDisplay { Layout.row: 0; Layout.column: 0; Layout.columnSpan: 3; Layout.alignment: Qt.AlignHCenter; hz: 10489800000; stepHz: 1 }
            RowLayout {
                Layout.row: 1; Layout.column: 0
                spacing: 8
                SgChoice { label: "Modus"; labelWidth: -1; boxWidth: 136; options: [["fix", "FIX (feste Kanten)"], ["center", "Mitte"]]; value: "fix" }
                SgChoice { label: "Kanten"; labelWidth: -1; boxWidth: 100; options: [["e1", "Edge 1"], ["e2", "Edge 2"]]; value: "e1" }
            }
            Item { Layout.row: 1; Layout.column: 1; Layout.fillWidth: true }
            RowLayout {
                Layout.row: 1; Layout.column: 2
                spacing: 8
                SgSlider { label: "Ref.-Pegel"; labelWidth: -1; sliderWidth: 70; valueWidth: 52; from: -20; to: 20; stepSize: 0.5; decimals: 1; unit: " dB"; value: 0 }
                SgSlider { label: "Umfang"; labelWidth: -1; sliderWidth: 70; valueWidth: 40; from: 20; to: 90; stepSize: 5; unit: " dB"; value: 60 }
            }
        }
        SgSection {
            Layout.fillWidth: true
            Layout.leftMargin: -8
            Layout.rightMargin: -8
            title: "S-Plot"
            showHeader: false
            showTitle: true
            SgLinePlot {
                Layout.fillWidth: true
                now: 1764633600000 + 300000
                minutes: 5
                scopeStyle: true
                ticks: (lo, hi) => [{ v: 1, text: "S1" }, { v: 3, text: "S3" }, { v: 5, text: "S5" },
                                    { v: 7, text: "S7" }, { v: 9, text: "S9", anchor: true }]
                snapDb: 1
                minSpan: 4
                samples: {
                    const out = []
                    for (let i = 0; i <= 300; ++i)
                        out.push({ t: 1764633600000 + i * 1000, v: 1 + Math.max(0, Math.sin(i / 12)) * 2 })
                    return out
                }
            }
        }
    }

    // ===== Sidebar: values as in main_dark_tx.png =====
    ColumnLayout {
        id: sidebar
        x: page.sidebarX
        y: 36 // Height of the spot strip: 2 rows x 15 + 6
        width: Theme.sidebarWidth
        spacing: 10

        // 1. Instruments
        ColumnLayout {
            id: instruments
            Layout.fillWidth: true
            spacing: 4
            Label { text: "Instrumente"; color: Theme.dim; font.bold: true }
            SgMeter {
                label: "S"; segments: 15
                colorAt: index => index >= 9 ? Theme.bad : Theme.meter
                fraction: 1 / 15; valueText: "1"
            }
            SgMeter { label: "S/N"; fraction: 1.8 / 40; valueText: "1.8"; unit: "dB"; held: 10 } // Peak from the screenshot: segment 10
            SgMeter { label: "PO"; fraction: 0; valueText: "–"; unit: "dBm" }
            SgMeter { label: "ALC"; fraction: 0; valueText: "0.0"; unit: "dB" }
            SgMeter { label: "RF"; valueText: "–"; unit: "°C" }
            SgMeter { label: "FPGA"; valueText: "–"; unit: "°C" }
            SgMeter { label: "MIC"; valueText: "–"; unit: "dB"; segments: 15; colorAt: instruments.vuColor }
            SgMeter { label: "AF"; fraction: 20.6 / 45; valueText: "−6"; unit: "dB"; segments: 15; colorAt: instruments.vuColor; held: 10 } // −6.4 dB: 6 segments
            SgMeter { label: "Pegel"; fraction: 62.1 / 120; valueText: "-57.9"; unit: "dBFS" }
            RowLayout {
                spacing: 6
                Label { text: "Bake"; color: Theme.dim; Layout.preferredWidth: Theme.meterNameWidth }
                SgStatusDot { state: "good" }
                Label { color: Theme.text; text: "gerastet" }
            }
            // VU: 15 segments of 3 dB from -27 to +18 dB: green up to 0, yellow up to +12, red above.
            function vuColor(index) {
                const edge = -27 + (index + 1) * 3
                return edge <= 0 ? Theme.good : edge <= 12 ? Theme.warn : Theme.bad
            }
        }
        Item { implicitHeight: page.halfGap }

        // 2. Band, Mode, Filter, NR, Auto-Notch, AGC
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 2
            Label { text: "Band"; color: Theme.dim; Layout.fillWidth: true; Layout.preferredWidth: 1 }
            Label { text: "Mode"; color: Theme.dim; Layout.fillWidth: true; Layout.preferredWidth: 1 }
            ComboBox { Layout.fillWidth: true; Layout.preferredWidth: 1; model: ["13cm/3cm"] }
            ComboBox { Layout.fillWidth: true; Layout.preferredWidth: 1; model: ["AM", "CW", "LSB", "USB"]; currentIndex: 3 }
            Label { text: "Filter"; color: Theme.dim; Layout.fillWidth: true; Layout.preferredWidth: 1; topPadding: 4 }
            Label { text: "NR"; color: Theme.dim; Layout.fillWidth: true; Layout.preferredWidth: 1; topPadding: 4 }
            ComboBox { Layout.fillWidth: true; Layout.preferredWidth: 1; model: ["FIL 0", "FIL 1", "FIL 2", "FIL 3"]; currentIndex: 2 }
            ComboBox { Layout.fillWidth: true; Layout.preferredWidth: 1; model: ["Aus", "OM-LSA"] }
            SgToggleButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.topMargin: 4; text: "Auto-Notch" }
            ComboBox {
                Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.topMargin: 4
                model: ["Aus", "Langsam", "Schnell"]
                displayText: "AGC " + currentText
            }
        }
        Label { text: "Squelch"; color: Theme.dim; topPadding: 4 }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            ComboBox { Layout.fillWidth: true; Layout.preferredWidth: 1; model: ["Aus", "Pegel", "Pegel & Voice"] }
            SgSlider {
                Layout.fillWidth: true; Layout.preferredWidth: 1
                label: ""; sliderWidth: 60; valueWidth: 40
                stretch: true; valueAlign: Text.AlignRight
                from: 0; to: 100; unit: "%"; value: 0
            }
        }
        Item { implicitHeight: page.halfGap }

        // 3. VFO block
        ColumnLayout {
            id: vfo
            Layout.fillWidth: true
            spacing: 4
            FontMetrics { id: offsetMetrics }
            readonly property int offsetValueWidth: Math.ceil(offsetMetrics.advanceWidth("+2500 Hz")) + 2
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                TextField { Layout.fillWidth: true; placeholderText: "10489,750" }
                ComboBox { implicitWidth: 76; model: ["Hz", "kHz", "MHz"]; currentIndex: 2 }
            }
            GridLayout {
                columns: 2
                columnSpacing: 6
                rowSpacing: 4
                Layout.fillWidth: true
                Button { text: "VFO A"; Layout.fillWidth: true; checkable: true; checked: true; highlighted: checked }
                Button { text: "A = B"; Layout.fillWidth: true }
                Button { text: "VFO B"; Layout.fillWidth: true; checkable: true; highlighted: checked }
                Button { text: "B = A"; Layout.fillWidth: true }
                Button { text: "Split"; Layout.fillWidth: true; checkable: true; highlighted: checked }
                Button { text: "A ⇄ B"; Layout.fillWidth: true }
            }
            SgOffsetRow { name: "RIT"; offset: 0 }
            SgOffsetRow { name: "XIT"; offset: 0 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Button { Layout.fillWidth: true; Layout.preferredWidth: 1; text: "Auto-VFO" }
                Button { Layout.fillWidth: true; Layout.preferredWidth: 1; text: "Auto-RIT"; checkable: true; highlighted: checked }
            }
        }
        Item { implicitHeight: page.halfGap }

        // 4. AF and mute buttons
        SgSlider {
            Layout.fillWidth: true
            label: "AF"
            labelWidth: 56; sliderWidth: 100; valueWidth: vfo.offsetValueWidth
            stretch: true; valueAlign: Text.AlignRight
            from: 0; to: 200; unit: "%"; value: 100
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            SgToggleButton { Layout.fillWidth: true; text: "AF Mute" }
            SgToggleButton { Layout.fillWidth: true; text: "Mic-Mute" }
            SgToggleButton { Layout.fillWidth: true; text: "VOX" }
            SgToggleButton { Layout.fillWidth: true; text: "Roger-Peep" }
        }
        Item { implicitHeight: page.halfGap }

        // 5. PTT
        SgPttButton { id: ptt; Layout.fillWidth: true; lit: true }
        Item { implicitHeight: page.halfGap }

        // 6. Area buttons, alphabetical; not yet included: Memory, S-Plot, Voice-Keyer
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 4
            Repeater {
                model: [["Audio", "audio", false], ["Baken-Sync.", "beacon_sync", false], ["Detail", "detail", false],
                        ["Empfang", "receive", false], ["FreeDV", "freedv", false], ["Memory", "memory", true],
                        ["MM-Bake", "mm_beacon", false], ["Recording", "recording", false], ["Senden", "transmit", false],
                        ["S-Plot", "s_plot", true], ["Tune", "tune", false], ["Voice-Keyer", "voice_keyer", true],
                        ["Wasserfall", "waterfall", false]]
                delegate: SgAreaButton {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: modelData[0]
                    icon.source: "qrc:/icons/" + modelData[1] + ".png"
                    checked: modelData[2]
                }
            }
        }
    }

    // ===== Status bar =====
    SgStatusBar {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        SgStatusDot { state: "good" }
        ToolButton { font.pixelSize: 12; implicitHeight: 22; text: "synth:" + "  ·  " + "offen" }
        Label { color: Theme.text; font.pixelSize: 12; text: "10489800.000 kHz  USB" }
        SgOnAir { id: onAir; running: false }
        Label { color: Theme.dim; font.pixelSize: 12; text: "0.768 MS/s  ·  verloren: DSP 0, Ton 0, Aussetzer 0" }
        Label { color: Theme.good; font.pixelSize: 12; text: "Bake eingerastet  +0,0 Hz  ·  PLL" }
        Item { Layout.fillWidth: true }
        Label { color: Theme.warnStrong; font.pixelSize: 12; text: ""; Layout.maximumWidth: 520 }
        ToolButton { font.pixelSize: 12; implicitHeight: 22; text: "Einstellungen" }
    }
}
