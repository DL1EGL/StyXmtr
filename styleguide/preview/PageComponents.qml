// All building blocks in all states. Each group is an SgSection with a
// title; the ID on the left (K1, K2 ...) is the number in the component catalogue
// of STYLEGUIDE.md, section 3.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Fusion.impl
import QtQuick.Layouts
import StyleGuide

ScrollView {
    id: view
    contentWidth: availableWidth
    ScrollBar.vertical: ScrollBar {
        parent: view
        x: view.width - width
        height: view.height
        // Same as StyXmtr: twice the Fusion width (2 x 10)
        implicitWidth: 20
        active: true
    }

    component Caption: Label {
        color: Theme.dim
        font.pixelSize: 12
    }
    component Swatch: ColumnLayout {
        property string name
        property color value
        spacing: 2
        Rectangle {
            implicitWidth: 112
            implicitHeight: 28
            radius: 2
            color: parent.value
            border.color: Theme.border
        }
        Label { text: parent.name; color: Theme.text; font.pixelSize: 12 }
        Label { text: String(parent.value); color: Theme.dim; font.pixelSize: 12; font.family: Theme.monoFamily }
    }

    ColumnLayout {
        width: view.availableWidth - 26
        x: 8
        spacing: 0

        Label {
            Layout.topMargin: 12
            Layout.leftMargin: 8
            text: "StyXmtr StyleGallery · " + (Theme.dark ? "dunkel" : "hell")
            font.pixelSize: 20
            color: Theme.accent
        }
        Caption { Layout.leftMargin: 8; text: "Nur styleguide/theme und die Tokens; kein Code aus StyXmtr." }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K1 Farbrollen (Theme)"
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: ["window", "pane", "paneAlt", "field", "shadow", "button", "buttonOn", "border", "light",
                            "text", "textSoft", "dim", "placeholder", "accent", "meter", "frequency", "good", "warn",
                            "warnStrong", "bad", "power", "tx", "txIdle", "txPane", "popup", "highlight",
                            "highlightText", "textOnColor", "frequencyZero"]
                    delegate: Swatch { required property string modelData; name: modelData; value: Theme[modelData] }
                }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K2 Taste (Button, Fusion)"
            GridLayout {
                columns: 8
                columnSpacing: 8
                rowSpacing: 6
                Caption { text: "normal" } Caption { text: "Maus darüber" } Caption { text: "gedrückt" }
                Caption { text: "Fokus" } Caption { text: "gewählt" } Caption { text: "gewählt + Fokus" }
                Caption { text: "gesperrt" } Caption { text: "gesperrt gewählt" }
                StateButton { text: "VFO B" }
                StateButton { text: "VFO B"; forceHover: true }
                StateButton { text: "VFO B"; forceDown: true }
                StateButton { text: "VFO B"; forceFocus: true }
                StateButton { text: "VFO A"; checkable: true; checked: true; highlighted: true }
                StateButton { text: "VFO A"; checkable: true; checked: true; highlighted: true; forceFocus: true }
                StateButton { text: "VFO B"; enabled: false }
                StateButton { text: "VFO A"; checkable: true; checked: true; highlighted: true; enabled: false }
            }
            Caption { Layout.topMargin: 6; text: "K3 Schalttaste (SgToggleButton): aus · an · an + Maus darüber · aus gesperrt" }
            RowLayout {
                spacing: 8
                SgToggleButton { text: "AF Mute" }
                SgToggleButton { text: "AF Mute"; on: true }
                StateButton { text: "AF Mute"; forceHover: true; palette.button: Theme.buttonOn; palette.buttonText: Theme.textOnColor }
                SgToggleButton { text: "AF Mute"; enabled: false }
            }
            Caption { Layout.topMargin: 6; text: "K4 PTT (SgPttButton): bereit · sendet · gesperrt" }
            RowLayout {
                spacing: 8
                SgPttButton { implicitWidth: 250 }
                SgPttButton { implicitWidth: 250; lit: true }
                SgPttButton { implicitWidth: 250; enabled: false }
            }
            Caption { Layout.topMargin: 6; text: "K5 Bereichstaste (SgAreaButton, 120 breit): zu · offen · gesperrt" }
            RowLayout {
                spacing: 6
                SgAreaButton { implicitWidth: 120; text: "Memory"; icon.source: "qrc:/icons/memory.png" }
                SgAreaButton { implicitWidth: 120; text: "S-Plot"; icon.source: "qrc:/icons/s_plot.png"; checked: true }
                SgAreaButton { implicitWidth: 120; text: "Recording"; icon.source: "qrc:/icons/recording.png"; enabled: false }
                ToolButton { text: "Einstellungen"; font.pixelSize: 12; implicitHeight: 22 }
                ToolButton { text: "Neue Version 0.7.2"; font.pixelSize: 12; font.bold: true; implicitHeight: 22; palette.buttonText: Theme.good }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K6 Auswahl, Eingabe, Zahl"
            GridLayout {
                columns: 4
                columnSpacing: 12
                rowSpacing: 6
                Caption { text: "ComboBox" } Caption { text: "ComboBox gesperrt" } Caption { text: "TextField leer / Text" } Caption { text: "SpinBox" }
                ComboBox { model: ["FIL 0", "FIL 1", "FIL 2"]; currentIndex: 2 }
                ComboBox { model: ["Aus"]; enabled: false }
                RowLayout {
                    spacing: 6
                    TextField { placeholderText: "10489,750"; implicitWidth: 120 }
                    TextField { text: "10489,800"; implicitWidth: 120 }
                }
                SpinBox { from: 1; to: 30; value: 5 }
            }
            SgChoice { label: "K7 Auswahl (SgChoice)"; options: [["off", "Aus"], ["quindar", "Quindar"]]; value: "quindar" }
            SgChoice { label: "gesperrt"; options: [["off", "Aus"]]; value: "off"; available: false }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K8 Schieber (SgSlider, Fusion Slider)"
            GridLayout {
                columns: 4
                columnSpacing: 16
                rowSpacing: 6
                Caption { text: "normal" } Caption { text: "Griff: Maus darüber" } Caption { text: "Griff: gezogen" } Caption { text: "Griff: Fokus" }
                Slider { id: s1; from: 0; to: 100; value: 40 }
                Slider {
                    id: s2; from: 0; to: 100; value: 40
                    handle: SliderHandle {
                        x: s2.leftPadding + Math.round(s2.visualPosition * (s2.availableWidth - width))
                        y: s2.topPadding + Math.round((s2.availableHeight - height) / 2)
                        palette: s2.palette; hovered: true
                    }
                }
                Slider {
                    id: s3; from: 0; to: 100; value: 40
                    handle: SliderHandle {
                        x: s3.leftPadding + Math.round(s3.visualPosition * (s3.availableWidth - width))
                        y: s3.topPadding + Math.round((s3.availableHeight - height) / 2)
                        palette: s3.palette; pressed: true
                    }
                }
                Slider {
                    id: s4; from: 0; to: 100; value: 40
                    handle: SliderHandle {
                        x: s4.leftPadding + Math.round(s4.visualPosition * (s4.availableWidth - width))
                        y: s4.topPadding + Math.round((s4.availableHeight - height) / 2)
                        palette: s4.palette; visualFocus: true
                    }
                }
            }
            SgSlider { label: "Leistung"; from: -40; to: 0; value: -10; unit: " dBm" }
            SgSlider { label: "Kompression"; from: 0; to: 100; value: 35; unit: "%"; uniform: true }
            SgSlider { label: "gesperrt"; from: 0; to: 100; value: 60; unit: "%"; available: false }
            Caption { Layout.topMargin: 6; text: "K9 Ablage (SgOffsetRow): Füllung vom Nullpunkt aus · aus · an · gesperrt" }
            ColumnLayout {
                Layout.preferredWidth: 250
                Layout.maximumWidth: 250
                spacing: 4
                SgOffsetRow { name: "RIT"; offset: 0 }
                SgOffsetRow { name: "RIT"; offset: 850; on: true }
                SgOffsetRow { name: "XIT"; offset: -1200; on: true }
                SgOffsetRow { name: "XIT"; offset: 300; usable: false }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K10 Haken (SgCheck) und Fusion-Kästchen"
            RowLayout {
                spacing: 24
                SgCheck { label: "Wiederholen"; labelWidth: 90 }
                SgCheck { label: "Wiederholen"; labelWidth: 90; value: true }
                SgCheck { label: "gesperrt"; labelWidth: 60; value: true; available: false }
                CheckBox { text: "Fusion CheckBox"; checked: true }
                RadioButton { text: "Fusion Radio"; checked: true }
                Switch { text: "Fusion Switch"; checked: true }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K11 Instrumente (SgMeter)"
            ColumnLayout {
                Layout.preferredWidth: 250
                Layout.maximumWidth: 250
                spacing: 4
                SgMeter { label: "RF"; valueText: "–"; unit: "°C" }
                SgMeter { label: "S"; segments: 15; colorAt: i => i >= 9 ? Theme.bad : Theme.meter; fraction: 11 / 15; valueText: "9+20" }
                SgMeter { label: "Pegel"; fraction: 0.52; valueText: "-57.9"; unit: "dBFS" }
                SgMeter { label: "PO"; fraction: 1; valueText: "0.0"; unit: "dBm"; barColor: Theme.meter }
                SgMeter {
                    label: "AF"; segments: 15; fraction: 0.4667; held: 12; valueText: "−6"; unit: "dB"
                    colorAt: i => { const e = -27 + (i + 1) * 3; return e <= 0 ? Theme.good : e <= 12 ? Theme.warn : Theme.bad }
                }
                RowLayout {
                    spacing: 6
                    Label { text: "Bake"; color: Theme.dim; Layout.preferredWidth: Theme.meterNameWidth }
                    SgStatusDot { state: "good" } Label { text: "gerastet"; color: Theme.text }
                    SgStatusDot { state: "warn" } Label { text: "sucht"; color: Theme.text }
                    SgStatusDot { state: "off" } Label { text: "–"; color: Theme.text }
                }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K12 Frequenzanzeige (SgFrequencyDisplay)"
            RowLayout {
                spacing: 32
                SgFrequencyDisplay { hz: 10489800000; stepHz: 1000 }
                SgFrequencyDisplay { hz: 0 }
                SgFrequencyDisplay { hz: 145500000; pixelSize: 24; stepHz: 100 }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K13 Bereiche (SgSection)"
            RowLayout {
                spacing: 24
                SgSection { title: "Geöffnet"; Layout.preferredWidth: 260; Caption { text: "Inhalt, Rand 8/8/6, Abstand 4" } }
                SgSection { title: "Zugeklappt"; open: false; Layout.preferredWidth: 260; Layout.alignment: Qt.AlignTop }
                SgSection { title: "Nur Titel"; showHeader: false; showTitle: true; Layout.preferredWidth: 260; Caption { text: "wie die Bereiche im Layout 1" } }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K14 Statuszeile, On Air, Hinweis, ToolTip"
            SgStatusBar {
                Layout.fillWidth: true
                SgStatusDot { state: "good" }
                ToolButton { font.pixelSize: 12; implicitHeight: 22; text: "synth:  ·  offen" }
                Label { color: Theme.text; font.pixelSize: 12; text: "10489800.000 kHz  USB" }
                SgOnAir { }
                Label { color: Theme.dim; font.pixelSize: 12; text: "0.768 MS/s  ·  verloren: DSP 0, Ton 0" }
                Label { color: Theme.warnStrong; font.pixelSize: 12; text: "Pluto liefert nur 1,100 von 1,344 MS/s" }
                Label { color: Theme.good; font.pixelSize: 12; text: "Bake eingerastet  +0,0 Hz  ·  PLL" }
                Item { Layout.fillWidth: true }
                ToolButton { font.pixelSize: 12; implicitHeight: 22; text: "Einstellungen" }
            }
            SgHintRow {
                Layout.topMargin: 6
                hint: "Hinweis rechts: 12 px, dim, bricht um."
                warning: "Warnung: 12 px in warn."
                SgSlider { label: "Mikrofon"; from: 0; to: 100; value: 50; unit: "%" }
            }
            Item {
                Layout.topMargin: 40
                Layout.preferredHeight: 30
                Layout.preferredWidth: 300
                Button {
                    id: tipButton
                    text: "ToolTip"
                    // Show only while the button is in view (otherwise Qt clamps the ToolTip to the window edge).
                    ToolTip.visible: view.contentItem.contentY > 600
                    ToolTip.text: "ToolTip: Fusion, Farben aus dem System"
                }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K15–K18 Spot-Streifen, Bandplan, Verlauf, Trenner"
            SgSpotStrip {
                Layout.fillWidth: true
                lowHz: 10489.5e6; highHz: 10490.0e6
                spots: [{ dx: "DL1ABC", hz: 10489.62e6 }, { dx: "G4XYZ", hz: 10489.621e6 }, { dx: "F5AAA", hz: 10489.622e6 }, { dx: "PY2DEF", hz: 10489.91e6 }]
                memories: [{ hz: 10489.8e6 }, null, { hz: 10489.7e6 }]
            }
            SgBandplanStrip {
                Layout.fillWidth: true
                lowHz: 10489.5e6; highHz: 10490.0e6
                plan: [[10489.5e6, 10489.54e6, "cw", "CW"], [10489.54e6, 10489.65e6, "digital", "DIGI"],
                       [10489.65e6, 10489.75e6, "phone", "SSB"], [10489.75e6, 10489.8e6, "beacon", "Bake"],
                       [10489.8e6, 10489.85e6, "fm", "FM"], [10489.85e6, 10489.9e6, "sat", "SAT"],
                       [10489.9e6, 10490.0e6, "other", "MIX"]]
                marks: [[10489.86e6, "Marke"]]
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                SgLinePlot {
                    Layout.fillWidth: true
                    now: 1764633600000 + 300000
                    warnAt: 8
                    samples: { const o = []; for (let i = 0; i <= 60; ++i) o.push({ t: 1764633600000 + i * 5000, v: 10 + Math.sin(i / 6) * 3 }); return o }
                }
                SgLinePlot {
                    Layout.fillWidth: true
                    now: 1764633600000 + 300000
                    scopeStyle: true
                    labelsInside: true
                    samples: { const o = []; for (let i = 0; i <= 60; ++i) o.push({ t: 1764633600000 + i * 5000, v: 10 + Math.cos(i / 5) * 3 }); return o }
                }
                Rectangle {
                    Layout.preferredWidth: 200
                    Layout.preferredHeight: 120
                    color: Theme.scopeBackground
                    SgSplitHandle { fraction: 0.35; tip: "Aufteilung zwischen Kurve und Wasserfall" }
                    Label {
                        anchors.centerIn: parent
                        width: parent.width - 16
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        color: Theme.scaleText
                        font.pixelSize: 12
                        text: "Trenner bei 35 %: die Linie erscheint erst bei Maus, Ziehen oder Fokus"
                    }
                }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K19 Spektrum und Wasserfall (SgScope), Colormap"
            SgScope {
                id: miniScope
                Layout.fillWidth: true
                Layout.preferredHeight: 220
                spectrumFraction: 0.35
                unit: "s"
                s9BelowDb: 12
                vfoHz: 10489.75e6
                vfoName: "A"
                splitHz: 10489.85e6
                splitName: "B"
                mode: "USB"
                filterWidthHz: 2700
                Component.onCompleted: {
                    let seed = 7
                    const rnd = () => { seed = (seed * 1103515245 + 12345) % 2147483648; return seed / 2147483648 }
                    for (let r = 0; r < 300; ++r) {
                        const row = []
                        for (let i = 0; i < 800; ++i) {
                            let v = 20 + rnd() * 12
                            if (Math.abs(i - 300) < 4) v = 140
                            if (Math.abs(i - 520) < 30) v = Math.max(v, 70 + rnd() * 30)
                            row.push(Math.round(v))
                        }
                        addSweep(row, 10489.5e6, 10490.0e6, r === 299 ? [300] : [])
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 18
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.00; color: Theme.waterfall0 }
                    GradientStop { position: 0.25; color: Theme.waterfall25 }
                    GradientStop { position: 0.50; color: Theme.waterfall50 }
                    GradientStop { position: 0.75; color: Theme.waterfall75 }
                    GradientStop { position: 1.00; color: Theme.waterfall100 }
                }
            }
        }

        // ---------------------------------------------------------------
        SgSection {
            Layout.fillWidth: true; showHeader: false; showTitle: true
            title: "K20 Logo und Icons"
            RowLayout {
                spacing: 16
                Image { source: Theme.dark ? "qrc:/logo/logo_dark.png" : "qrc:/logo/logo_light.png"; sourceSize.width: 128; Layout.preferredWidth: 128; Layout.preferredHeight: 112; fillMode: Image.PreserveAspectFit; smooth: true; mipmap: true }
                Flow {
                    Layout.preferredWidth: 600
                    spacing: 6
                    Repeater {
                        model: ["audio", "beacon_sync", "detail", "freedv", "memory", "mm_beacon", "receive",
                                "recording", "s_plot", "transmit", "tune", "voice_keyer", "waterfall"]
                        delegate: Button {
                            required property string modelData
                            implicitWidth: 120
                            font.pixelSize: 12
                            text: modelData
                            icon.source: "qrc:/icons/" + modelData + ".png"
                            icon.width: 16; icon.height: 16
                            icon.color: palette.buttonText
                        }
                    }
                }
            }
        }
        Item { implicitHeight: 24 }
    }
}
