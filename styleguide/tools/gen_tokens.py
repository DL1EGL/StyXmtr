"""Generates all token files of the StyXmtr style guide from ONE source.

Usage (from the styleguide/ folder):  python tools/gen_tokens.py

Writes:
  ../design/tokens.json               all tokens, machine-readable (authoritative, see design/DESIGN.md)
  tokens.css                          CSS custom properties (dark = :root, light = [data-theme="light"])
  tokens.h                            C++ constants (namespace Style), no Qt dependency
  tokens.qss                          Qt Widgets stylesheet, dark (base style for custom elements)
  theme/styxmtr-dark.qss, -light.qss  the same per theme
  theme/StyleGuide/Theme.qml          QML singleton for Qt Quick apps

The comment of every value names its origin in StyXmtr (file:line, as of
commit d39f6fc). The Fusion state colours come from
tools/fusion_derived.json (computed by Qt itself, see tools/fusion_derive.qml).
"""

from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# ---------------------------------------------------------------------------
# 1. Colour roles of the theme (src/app/qml/Theme.qml:68-95). Values dark / light.
# ---------------------------------------------------------------------------
THEME = [
    # name, dark, light, usage, source
    ("window", "#1a1a20", "#ffffff", "Fenstergrund, palette.window", "Theme.qml:68"),
    ("pane", "#24242c", "#f4f4f7", "palette.alternateBase", "Theme.qml:69"),
    ("paneAlt", "#1f1f26", "#f9f9fb", "Reserve, in StyXmtr ungenutzt", "Theme.qml:70"),
    ("field", "#24242c", "#ffffff", "Eingabefelder, palette.base, Kasten von CtlCheck", "Theme.qml:71"),
    ("shadow", "#121217", "#d4d4dc", "Statuszeile, palette.dark", "Theme.qml:72"),
    ("button", "#2c2c36", "#ececf1", "palette.button (Basis fuer Fusion-Knoepfe)", "Theme.qml:73"),
    ("buttonOn", "#5b8cff", "#2f6fed", "ungenutzt (Reserve); bis 18.12.2026 Fläche eingeschalteter Umschalttasten", "Theme.qml:74"),
    ("border", "#34343f", "#dcdce3", "Trennlinien 1 px, Popup-Rand, palette.mid", "Theme.qml:75"),
    ("light", "#3c3c48", "#ffffff", "palette.light", "Theme.qml:76"),
    ("text", "#e8e8f0", "#1c1c22", "Text, Werte, palette.text/windowText/buttonText", "Theme.qml:77"),
    ("textSoft", "#bfbfcb", "#3c3c46", "Bandplan-Text, inaktive Tune-/Aufnahme-Texte", "Theme.qml:78"),
    ("dim", "#9696a5", "#63636f", "Beschriftungen, Hinweise, Achsen", "Theme.qml:79"),
    ("placeholder", "#6e6e7c", "#9a9aa6", "palette.placeholderText", "Theme.qml:80"),
    ("accent", "#5b8cff", "#2f6fed", "Akzent: SplitHandle, Speicher, Hinweise", "Theme.qml:81"),
    ("meter", "#5b8cff", "#2f6fed", "Balkenanzeigen, Plotlinie", "Theme.qml:82"),
    ("frequency", "#ffc857", "#9a6a00", "grosse Frequenzanzeige (Goldton)", "Theme.qml:84"),
    ("good", "#3ba55d", "#2f9653", "OK/verbunden/eingerastet, VU gruen", "Theme.qml:85"),
    ("warn", "#c98a1e", "#a56a10", "Warnung, Zwischenzustand, VU gelb", "Theme.qml:86"),
    ("warnStrong", "#e5484d", "#d1373c", "starke Warnung/Fehler in der Statuszeile", "Theme.qml:87"),
    ("bad", "#e5484d", "#d1373c", "Fehler, S-Meter ueber S9, VU rot, On Air", "Theme.qml:88"),
    ("power", "#c98a1e", "#a56a10", "Reserve, in StyXmtr ungenutzt", "Theme.qml:89"),
    ("tx", "#e5484d", "#d1373c", "PTT beim Senden", "Theme.qml:90"),
    ("txIdle", "#3a2428", "#f8e1e2", "Reserve, in StyXmtr ungenutzt", "Theme.qml:91"),
    ("txPane", "#221a1e", "#fcf2f2", "Reserve, in StyXmtr ungenutzt", "Theme.qml:92"),
    ("popup", "#24242c", "#ffffff", "Grund von Popups (Startfenster, Bakentext)", "Theme.qml:93"),
    ("highlight", "#5b8cff", "#2f6fed", "palette.highlight (Auswahl, highlighted)", "Theme.qml:94"),
    ("highlightText", "#ffffff", "#ffffff", "palette.highlightedText", "Theme.qml:95"),
    ("textOnColor", "#ffffff", "#ffffff", "Text auf tx/bad ('white' in QML)", "Main.qml:1766,1878"),
    ("frequencyZero", "#555555", "#555555", "Frequenzziffern bei 0 Hz ('#555')", "FrequencyDisplay.qml:35"),
]

# Palette mapping for Fusion (Main.qml:83-95)
PALETTE = [
    ("window", "window"), ("windowText", "text"), ("base", "field"), ("alternateBase", "pane"),
    ("text", "text"), ("button", "button"), ("buttonText", "text"), ("highlight", "highlight"),
    ("highlightedText", "highlightText"), ("mid", "border"), ("dark", "shadow"), ("light", "light"),
    ("placeholderText", "placeholder"),
]

# ---------------------------------------------------------------------------
# 2. Fusion state colours (computed by Qt, tools/fusion_derived.json)
# ---------------------------------------------------------------------------
FUSION_USE = {
    "outline": "Rahmen von Button/Feld/Slider (window.darker(140))",
    "highlightedOutline": "Rahmen bei Fokus oder highlighted",
    "btn_normal": "Button-Grundfarbe (ohne Verlauf)",
    "btn_hover": "Button-Grundfarbe bei Hover",
    "btn_down": "Button gedrueckt/checked, ohne Verlauf",
    "btn_checked_highlighted_fill": "Button checked UND highlighted (z. B. VFO A an)",
    "btn_highlighted": "highlighted, nicht gedrueckt (Basis des Verlaufs)",
    "grad_normal_top": "Button-Verlauf oben", "grad_normal_bottom": "Button-Verlauf unten",
    "grad_hover_top": "Hover-Verlauf oben", "grad_hover_bottom": "Hover-Verlauf unten",
    "btn_highlighted_top": "highlighted-Verlauf oben", "btn_highlighted_bottom": "highlighted-Verlauf unten",
    "outline_disabled": "Rahmen gesperrt",
    "innerContrastLine": "innere Lichtkante 1 px in Buttons und Griffen",
    "topShadow": "1-px-Schatten oben in Feldern und Checkboxen",
    "groove_top": "Slider-Rille Verlauf oben", "groove_bottom": "Slider-Rille Verlauf unten",
    "groove_fill_top": "gefuellte Rille oben", "groove_fill_bottom": "gefuellte Rille unten",
    "groove_fill_border": "Rand der gefuellten Rille",
    "handle_top": "Slider-Griff oben", "handle_bottom": "Slider-Griff unten",
    "handle_hover_top": "Griff Hover oben",
    "handle_pressed_top": "Griff gedrueckt oben", "handle_pressed_bottom": "Griff gedrueckt unten",
    "handle_focus_top": "Griff mit Fokus oben", "handle_focus_bottom": "Griff mit Fokus unten",
    "check_fill": "Checkbox-Grund (Fusion)", "check_pressed": "Checkbox gedrueckt", "check_border": "Checkbox-Rand",
    "checkmark": "Haken (mit Alpha 210/255)", "radio_fill": "RadioButton-Grund", "radio_border": "RadioButton-Rand",
    "tab_checked_top": "aktiver Reiter oben", "tab_checked_bottom": "aktiver Reiter unten",
    "tab_top": "inaktiver Reiter oben", "tab_bottom": "inaktiver Reiter unten", "tab_border": "Reiterrand",
    "tabFrameColor": "Reiter-Grundfarbe", "grooveColor": "Rillen-Grundfarbe",
    "focus_inner": "innerer Fokusring in Feldern (40/255 Alpha)",
    "menu_bg": "Menue/ComboBox-Liste Grund", "menu_border": "Menue-Rand", "menuitem_hover": "Menuezeile markiert",
    "scroll_handle": "ScrollBar-Griff (opacity 0.75)", "scroll_handle_pressed": "ScrollBar-Griff gedrueckt",
    "toolTipBase": "Tooltip-Grund (System-Palette, nicht von StyXmtr gesetzt)",
    "toolTipText": "Tooltip-Text und -Rand (System-Palette)",
    "lightShade": "Fusion lightShade", "darkShade": "Fusion darkShade",
}
FUSION = json.loads((ROOT / "tools" / "fusion_derived.json").read_text(encoding="utf-8"))

# ---------------------------------------------------------------------------
# 3. Display colours, the same in both themes (the waterfall stays dark)
# ---------------------------------------------------------------------------
SCOPE = [
    ("scopeBackground", "#060a1a", "Grund Spektrum/Wasserfall (QColor 6,10,26)", "waterfall_item.cpp:288,439; trace_item.cpp:181"),
    ("scopeFill", "#040612", "setFillColor (unter dem Grund, 4,6,18)", "waterfall_item.cpp:53"),
    ("scopeCurve", "#78d2eb", "Spektrumkurve und Basis von Fuellung/Gitter (120,210,235); Kurve von PlutoTRX und LogRunner, in StyXmtr seit 12.12.2026 ohne Farbschema", "LogRunner app.css --scope-curve"),
    ("scopeCurveDef", "#e8c83c", "Spektrumkurve der Farbschemata StyXmtr Def#1 bis Def#3 (232,200,60, Farbe bei 0.75), Fuellung/Gitter davon abgeleitet", "scope_colors.cpp"),
    ("scopeCurveSpectravue", "#ff8800", "Spektrumkurve im Farbschema Spectravue (Farbe bei 0.75), Fuellung/Gitter davon abgeleitet", "scope_colors.cpp"),
    ("scopeGrid", "#1a78d2eb", "Pegelgitter alle 6 dB = scopeCurve mit Alpha 0.10", "waterfall_item.cpp:447-449"),
    ("scopeFillTop", "#b378d2eb", "Fuellung oben (am Rauschboden) = scopeCurve Alpha 0.70", "waterfall_item.cpp:490-491"),
    ("scopeFillBottom", "#3878d2eb", "Fuellung unten = scopeCurve Alpha 0.22", "waterfall_item.cpp:492-493"),
    ("scaleLine", "#3c4b64", "senkrechte Frequenzlinien (60,75,100)", "waterfall_item.cpp:636"),
    ("scaleText", "#aab9d2", "Frequenzbeschriftung oben (170,185,210); halbiert als Linie der DX-Spots", "waterfall_item.cpp:640; Main.qml:950"),
    ("levelLine", "#28ffffff", "Pegellinien S1-S8/dBm (255,255,255,40)", "waterfall_item.cpp:394"),
    ("levelText", "#aab4c8", "Pegelbeschriftung (170,180,200)", "waterfall_item.cpp:396"),
    ("anchorLine", "#96ffc857", "S9-Linie (255,200,87,150)", "waterfall_item.cpp:394"),
    ("anchor", "#ffc857", "S9-Text, Peak-Marke, Detail-Marker (255,200,87)", "waterfall_item.cpp:396,422; trace_item.cpp:301"),
    ("peakText", "#ffdc8c", "Peak-Beschriftung (255,220,140)", "waterfall_item.cpp:431"),
    ("scopeHold", "#99ffffff", "Max-Hold-Linie im Spektrum (255,255,255,153), duenn ohne Flaeche", "waterfall_item.cpp:723"),
    ("passband", "#1affffff", "Filterbereich in der Detailansicht, 90 % transparent (255,255,255,26)", "trace_item.cpp:279"),
    ("vfoMarker", "#ff503c", "VFO-Linie und -Marke (255,80,60); 0-Linie der Detailansicht", "waterfall_item.cpp:564,605; DetailView.qml:109; RigControls.qml:774"),
    ("markerLabelBg", "#b4040612", "Grund der VFO-Marke (4,6,18,180)", "waterfall_item.cpp:606"),
    ("guideRade1", "#78d2ff", "Hilfslinien RADE V1 in der Detailansicht (USB-D, LSB-D)", "Theme.qml guideColors"),
    ("guideRade2", "#78e6a0", "Hilfslinien RADE V2 in der Detailansicht", "Theme.qml guideColors"),
    ("guideHamdrm", "#f5f5fa", "Hilfslinien HamDRM in der Detailansicht", "Theme.qml guideColors"),
    ("guideAlt", "#ff8cf0", "Hilfslinien ALT-Modem in der Detailansicht", "Theme.qml guideColors"),
    ("traceBackground", "#0a0c14", "Fill der Trace/Wave-Items (10,12,20)", "trace_item.cpp:32,380"),
    ("traceGrid", "#14ffffff", "Gitter Trace (255,255,255,20)", "trace_item.cpp:215"),
    ("traceDivider", "#dce1eb", "Trennlinie Spektrum/Wasserfall im Trace (220,225,235)", "trace_item.cpp:267"),
    ("waveGrid", "#16ffffff", "Raster Wave (255,255,255,22)", "trace_item.cpp:392"),
    ("waveZero", "#3cffffff", "Nulllinie Wave (255,255,255,60)", "trace_item.cpp:402"),
    ("waveCurve", "#78d2ff", "Wave-Kurve (120,210,255)", "trace_item.cpp:439"),
    ("waveTriggered", "#78e6a0", "Wave-Kurve getriggert (120,230,160)", "trace_item.cpp:439"),
    ("plotScopeArea", "#0a0e1a", "LinePlot scopeStyle Flaeche rgb(10,14,26)", "LinePlot.qml:60"),
    ("plotScopeFrame", "#283246", "LinePlot scopeStyle Rahmen rgb(40,50,70)", "LinePlot.qml:63"),
    ("plotAnchorLine", "#96ffc857", "LinePlot S9-Linie rgba(255,200,87,0.59)", "LinePlot.qml:114"),
    ("plotTickLine", "#29ffffff", "LinePlot Tick-Linie rgba(255,255,255,0.16)", "LinePlot.qml:114"),
    ("plotTickText", "#aab4c8", "LinePlot Tick-Text rgb(170,180,200)", "LinePlot.qml:119"),
    ("plotArea", "#45288cdc", "LinePlot Flaeche rgba(40,140,220,0.27); bis 12.12.2026 im Farbschema StyXmtr Default", "-"),
    ("plotCurve", "#78d2ff", "LinePlot Kurve scopeStyle rgb(120,210,255); bis 12.12.2026 im Farbschema StyXmtr Default", "-"),
    ("plotAreaDef", "#45e8c83c", "LinePlot Flaeche der Farbschemata StyXmtr Def#1 bis Def#3 (scopeCurveDef, Alpha 0.27)", "scope_colors.cpp"),
    ("plotCurveDef", "#e8c83c", "LinePlot Kurve der Farbschemata StyXmtr Def#1 bis Def#3", "scope_colors.cpp"),
    ("plotAreaSpectravue", "#45ff8800", "LinePlot Flaeche im Farbschema Spectravue (scopeCurveSpectravue, Alpha 0.27)", "scope_colors.cpp"),
    ("plotCurveSpectravue", "#ff8800", "LinePlot Kurve im Farbschema Spectravue", "scope_colors.cpp"),
    ("plotValueText", "#c8d2e1", "LinePlot Werte innen rgb(200,210,225)", "LinePlot.qml:159"),
]

# Waterfall palette of PlutoTRX, 5 stops, linear in RGB, 161 levels: the map of StyXmtr
# Def#1 to Def#3 (scope_colors.cpp kDefaultMap). Colour scheme Heat removed 12 Dec 2026.
WATERFALL_STOPS = [(0.00, "#060a1a"), (0.25, "#0e2e78"), (0.50, "#1a8caa"), (0.75, "#e8c83c"), (1.00, "#ffffeb")]
# Colour scheme Spectravue (Band scope > Colors): the SpectraVue palette as posted in the
# SatNOGS thread "Waterfall gradients" (community.libre.space, 2017), 9 stops 0.125 apart
WATERFALL_STOPS_SPECTRAVUE = [(0.0, "#000000"), (0.125, "#0000e7"), (0.25, "#0094ff"), (0.375, "#00ffb8"),
                              (0.5, "#2eff00"), (0.625, "#ffff00"), (0.75, "#ff8800"), (0.875, "#ff0000"),
                              (1.0, "#ff007c")]

BANDPLAN = [  # Main.qml:892-898
    ("cw", "#2c3b63", "#dfe6fb"), ("digital", "#27493a", "#e3f2e7"), ("phone", "#4a2f39", "#fbe7ea"),
    ("beacon", "#4d4430", "#e8dcc0"), ("fm", "#3d3157", "#ece4f8"), ("sat", "#22474b", "#dcf0f1"),
    ("other", "#383b40", "#e6e7ea"),
]

CONSOLE_KEYS = [  # MX console key images, console.cpp:835-852,917-923
    ("empty", "#000000", "leere Taste ohne Text"), ("offline", "#303030", "nicht verbunden"),
    ("off", "#14214d", "belegt, aus"), ("on", "#e08a2c", "eingeschaltet"), ("onAir", "#c02020", "sendet"),
    ("text", "#ffffff", "Text, bold"), ("pageText", "#c8c8c8", "Seitenzahl 12 px"),
]

SETTINGS_CONSOLE = [  # console image in the settings dialog, SettingsDialog.qml:1545-1731
    ("housing", "#202024"), ("housingBorder", "#3a3a42"), ("keyFace", "#000000"), ("keyBorder", "#101012"),
    ("pageKey", "#2c2c33"), ("elementBorder", "#4a4a55"), ("labelText", "#d0d0d8"), ("labelDim", "#9a9aa6"),
    ("bigKnob", "#2a2a30"), ("knob", "#33333b"), ("wheel", "#26262c"), ("well", "#232328"),
]

BULLETIN = [  # multimedia beacon: HTML page, always light, mm_page.cpp:21-30
    ("background", "#ffffff", "body background", "mm_page.cpp:25"),
    ("text", "#1b1b1b", "body color", "mm_page.cpp:25"),
    ("heading", "#1a639b", "h3 color", "mm_page.cpp:28"),
    ("rule", "#cccccc", "hr border-top 1px solid #ccc", "mm_page.cpp:30"),
]

OTHER = [  # single values without a role of their own
    ("transparent", "#00000000", "Rahmen ohne Flaeche (MM-Dateiliste)", "MmBeaconPanel.qml:208"),
]

LOGO = [  # pixel samples, notes_paint C2
    ("navyDark", "#14214d", "Logo-/Icon-Grund dunkel, Ecke oben links"),
    ("navyMain", "#1a2a5f", "Logo-Grund dunkel, Hauptflaeche"),
    ("orange", "#e08a2c", "Planet Mitte, Bahnbogen, 'Xmtr' hell"),
    ("orangeLight", "#f3b36b", "Planet-Highlight, 'Xmtr' im dunklen Logo"),
    ("orangeShade", "#885327", "Planet-Schatten"),
    ("capLight", "#d5bea6", "helles Kappen-Segment"),
    ("ringDark", "#929cbf", "Bahnringe im dunklen Logo"),
    ("ringLight", "#97a2b6", "Bahnringe im hellen Logo"),
    ("moonDark", "#bfc7d7", "Mond im dunklen Logo"),
    ("styDark", "#dbe2ff", "Schriftzug 'Sty' im dunklen Logo"),
    ("styLight", "#5f6d86", "Schriftzug 'Sty' im hellen Logo"),
]

# ---------------------------------------------------------------------------
# 4. Typography, dimensions, spacing, radii, opacity, motion
# ---------------------------------------------------------------------------
FONT = {
    "familyUi": {"value": "system", "windows": "Segoe UI", "macos": "⚠ unsicher: Systemschrift, nicht gemessen", "linux": "⚠ unsicher: Systemschrift des Desktops, nicht gemessen",
                 "note": "Nicht gesetzt: Qt nimmt die Systemschrift. Gemessen Windows 11: Segoe UI 9 pt = 12 px."},
    "familyMono": {"value": "Consolas", "fallback": "QFontDatabase::systemFont(FixedFont)", "source": "ui_fonts.h:24-28"},
    "familyCanvas": {"value": "sans-serif", "source": "LinePlot.qml:67,108"},
    "basePx": {"value": 12, "pt": 9, "note": "Windows 11 bei 100 %, gemessen mit Qt"},
    "lineHeightBasePx": {"value": 16, "note": "QFontMetrics Segoe UI 9 pt: height 16, ascent 13, xHeight 6"},
    "heldNotePx": {"value": 48, "source": "Main.qml memoryRxHeldNote", "note": "Memory-Receiver MRn aktiv! mitten im Spektrum, onScope.text, Deckkraft 0.25; doppelt so hoch wie zuvor (24 px), Wunsch des Autors 19.12.2026"},
    "frequencyPx": {"value": 40, "weight": "bold", "family": "mono", "source": "FrequencyDisplay.qml:10,36-38"},
    "frequencyDotPx": {"value": 32, "weight": "normal", "family": "mono", "opacity": 0.6, "source": "FrequencyDisplay.qml:40-50"},
    "clockPx": {"value": 24, "source": "ClockDisplay.qml", "note": "Uhrzeit in Clock, Schrift der Tastenbeschriftung; das Datum darüber hat die halbe Höhe (12 px)"},
    "titleStartPx": {"value": 20, "source": "Main.qml:160"},
    "emptyHintPx": {"value": 16, "source": "Main.qml:981"},
    "sectionTitlePx": {"value": 13, "weight": "bold", "source": "Section.qml:55-56"},
    "checkMarkPx": {"value": 13, "source": "CtlCheck.qml:55"},
    "statusPx": {"value": 12, "source": "Main.qml:1858ff"},
    "hintPx": {"value": 12, "source": "HintRow.qml:40"},
    "areaButtonPx": {"value": 12, "source": "Main.qml:555,1814"},
    "smallPx": {"value": 11, "source": "SpotStrip.qml:35; DetailView.qml:224"},
    "spotMarkPx": {"value": 11, "weight": "bold", "color": "color.theme.good", "source": "SpotStrip.qml:102-104", "note": "feste Marke (FreeDV-Anruffrequenz) im Spot-Streifen"},
    "settingsSubtitlePx": {"value": 12, "weight": "bold", "color": "color.theme.text", "source": "SettingsDialog.qml:363-364,584", "note": "Zwischentitel im Einstellungsdialog, topPadding 6 bzw. 8"},
    "scaleFrequencyPx": {"value": 11, "source": "waterfall_item.cpp:631"},
    "scaleLevelPx": {"value": 10, "source": "waterfall_item.cpp:373"},
    "markerLabelPx": {"value": 10, "weight": "bold", "source": "waterfall_item.cpp:595-596"},
    "stripPx": {"value": 10, "source": "AudioPanel.qml:60,85"},
    "bandplanPx": {"value": 9, "source": "Main.qml:904"},
    "monoSmallPx": {"value": 11, "family": "mono", "source": "SettingsDialog.qml:2132,2225"},
}

SIZE = {
    "windowStartWidth": (1280, "Main.qml:14"), "windowStartHeight": (800, "Main.qml:15"),
    "windowMinWidth": (1140, "Main.qml:17"), "windowMinHeight": (560, "Main.qml:17"),
    "sidebarWidth": (250, "Main.qml:1426-1428"), "sidebarRightMargin": (16, "Main.qml:1420"),
    "memoryRxWidth": (280, "Main.qml:1073-1074"),
    "pageX": (8, "Main.qml:723"), "pageSpacing": (12, "Main.qml:725"),
    "statusBarHeight": (26, "Main.qml:1843"), "statusBarMargin": (10, "Main.qml:1849-1850"),
    "statusBarSpacing": (18, "Main.qml:1851"), "statusToolButtonHeight": (22, "Main.qml:1865"),
    "statusDot": (10, "Main.qml:1852"), "controlRow": (24, "Theme.qml:53"),
    "buttonHeight": (24, "Fusion: ButtonPanel implicitHeight"), "buttonMinWidth": (80, "Fusion"),
    "buttonPadding": (4, "Fusion Button.qml"), "buttonIconSpacing": (6, "Fusion"),
    "comboBoxHeight": (24, "Fusion ComboBox implicitHeight"), "comboBoxArrowWidth": (20, "Fusion"),
    "textFieldHeight": (24, "Fusion"), "spinBoxHeight": (24, "Fusion"),
    "sliderHeight": (13, "Fusion"), "sliderGroove": (5, "Fusion SliderGroove"), "sliderHandle": (13, "Fusion SliderHandle"),
    "checkIndicatorFusion": (14, "Fusion CheckIndicator"), "checkIndicatorCtl": (18, "CtlCheck.qml:42-49"),
    "tabHeight": (21, "Fusion TabButton"), "scrollBarFusion": (10, "Fusion ScrollBar"),
    "scrollBarApp": (20, "Main.qml:714 (2 x Fusion)"), "menuItemHeight": (28, "Fusion MenuItem"),
    "tooltipPadding": (6, "Fusion ToolTip"), "popupPadding": (6, "Fusion Popup"),
    "labelWidth": (128, "CtlSlider.qml:21"), "sliderWidth": (112, "CtlSlider.qml:22"),
    "valueWidth": (64, "CtlSlider.qml:23"), "sliderMinWidth": (36, "CtlSlider.qml:29"),
    "choiceWidth": (150, "CtlChoice.qml:17"), "compactLabelMin": (104, "RigControls.qml:76-82"),
    "compactSlider": (92, "RigControls.qml:76-82"), "compactValue": (52, "RigControls.qml:76-82"),
    "meterHeight": (10, "Meter.qml:48"), "meterNameWidth": (44, "Meter.qml:35-39"),
    "meterSegments": (12, "Meter.qml:18"), "meterSegmentsVu": (15, "Instruments.qml:25,98,109"),
    "meterGap": (1, "Meter.qml:56-57"), "meterPeakHoldMs": (20000, "PeakHold.qml:14"),
    "frequencyUnderline": (3, "FrequencyDisplay.qml:58"), "frequencyUnderlineOffset": (-5, "FrequencyDisplay.qml:57"),
    "sectionLine": (1, "Section.qml:32-45"), "sectionInset": (8, "Section.qml:84-85"),
    "sectionBottom": (6, "Section.qml:86"), "sectionSpacing": (4, "Section.qml:87"),
    "spotRowHeight": (15, "SpotStrip.qml:20"), "spotStripBottom": (6, "SpotStrip.qml:24"),
    "bandplanHeight": (14, "Main.qml:877"), "splitHandleHeight": (8, "SplitHandle.qml:20-23"),
    "splitHandleLine": (2, "SplitHandle.qml:28-35"), "scopeHeightDefault": (420, "Theme.qml:26"),
    "scopeHeightMin": (200, "SettingsDialog.qml:274"), "scopeHeightMax": (900, "SettingsDialog.qml:274"),
    "spectrumFractionDefault": (0.2, "Main.qml:305"), "scaleAxisHeight": (16, "waterfall_item.cpp:384"),
    "levelLabelLeft": (30, "waterfall_item.cpp:395"), "markerLabelHeight": (12, "waterfall_item.cpp:601"),
    "markerLabelTop": (14, "waterfall_item.cpp:603"), "areaButtonWidth": (120, "Main.qml:553"),
    "iconSize": (16, "Main.qml:557-558"), "rigOffsetButton": (56, "VfoBlock.qml:197-212"),
    "memoryKey": (52, "MemoryKeys.qml:97"), "memoryKeySmall": (36, "MemoryKeys.qml:106"),
    "voiceKey": (120, "VoiceKeyer.qml:49"), "voiceRecordKey": (30, "VoiceKeyer.qml:55-61"),
    "stripWidth": (30, "AudioPanel.qml:67"), "eqLowCutDivider": (1, "AudioPanel.qml:316-323 (1 px border, Rand 2/2)"),
    "sidebarCompactLabel": (56, "Main.qml:1646,1661"), "sidebarCompactSlider": (100, "Main.qml:1646,1661"),
    "afSetColumnSpacing": (6, "Main.qml:1617"), "settingsDeviceCombo": (360, "SettingsDialog.qml:370"),
    "offsetCheckWidth": (110, "SettingsDialog.qml:607"), "offsetField": (120, "SettingsDialog.qml:613"), "stripHeight": (134, "AudioPanel.qml:36"),
    "settingsWindowWidth": (760, "SettingsDialog.qml:25"), "settingsWindowHeight": (600, "SettingsDialog.qml:26"),
    "settingsWindowMinWidth": (560, "SettingsDialog.qml:27"), "settingsWindowMinHeight": (400, "SettingsDialog.qml:28"),
    # Popup dialog for apps without a second window (LogRunner, web); StyXmtr itself has a separate settings window.
    "dialogMaxWidth": (700, "APPLY.md 2.1, Popup-Muster"), "dialogMaxHeight": (520, "APPLY.md 2.1, Popup-Muster"),
    "dialogMargin": (40, "APPLY.md 2.1, Popup-Muster"), "hintLeftWidth": (380, "HintRow.qml:15"),
    "hintRightMin": (240, "HintRow.qml:28-33"), "logoWidth": (128, "SettingsDialog.qml:1934-1939"),
    "logoHeight": (112, "SettingsDialog.qml:1934-1939"), "linePlotHeight": (120, "LinePlot.qml:34"),
    "tracePlotHeight": (150, "DetailView.qml:77,87"), "area2MinHeight": (150, "Main.qml:1382"),
}

SPACE = [0, 1, 2, 3, 4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 28, 32, 40]

RADIUS = {
    "none": (0, "Konsolen-Tastenbild"), "meter": (1, "Meter.qml:59"), "fusion": (2, "Fusion ButtonPanel/Feld/Rille/Griff"),
    "pttLit": (2, "Main.qml:1770-1777"), "onAir": (3, "Main.qml:1882"), "checkCtl": (3, "CtlCheck.qml:42"),
    "reportField": (3, "SettingsDialog.qml:2218"), "popupSmall": (4, "Main.qml:241"),
    "list": (4, "MmBeaconPanel.qml:205"), "dialog": (6, "Main.qml:153 (Startfenster)"),
    "dot": (5, "Main.qml:1852; Instruments.qml:126"),
}

OPACITY = {
    "meterOff": (0.25, "Meter.qml:61"), "meterRowNoValue": (0.5, "Meter.qml:31"),
    "eqOff": (0.55, "AudioPanel.qml:303"), "frequencyDot": (0.6, "FrequencyDisplay.qml:47"),
    "splitHandleActive": (0.8, "SplitHandle.qml:34"),
    "scrollHandle": (0.75, "Fusion ScrollBar"),
    "scopeInstruments": (0.75, "Main.qml scopeInstrumentsBox (Hintergrund)"),
    "guideStrip": (0.20, "trace_item.cpp paintGuides (Fangbereich um eine Hilfslinie)"),
    "guideHidden": (0.5, "GuideKey.qml (ausgeblendetes Verfahren)"),
    "scopeHeldNote": (0.25, "Main.qml memoryRxHeldNote"),
}

MOTION = {
    "scrollBarFade": {"pauseMs": 450, "durationMs": 200, "to": 0.0, "easing": "linear", "source": "Fusion ScrollBar", "note": "nur ohne Ueberlauf; bei Ueberlauf policy AlwaysOn (Main.qml:713, 1395)"},
    "consoleTouchFlashMs": {"value": 700, "source": "SettingsDialog.qml:1355-1359"},
    "copiedHintMs": {"value": 2000, "source": "SettingsDialog.qml:2248"},
    "peakHoldMs": {"value": 20000, "source": "PeakHold.qml:14"},
    "other": "keine Animationen, keine Behavior/Transition/States",
}

TOOLTIP = {"short": (300, "Main.qml:1687"), "normal": (600, "Meter.qml:67"), "long": (800, "SplitHandle.qml:50"), "immediate": (0, "Qt-Vorgabe")}

ICON = {
    "grid": 24, "stroke": 2, "linecap": "round", "linejoin": "round", "fill": "none", "color": "#000000 (Quelle), eingefaerbt mit palette.buttonText",
    "renderPx": [16, 32, 48], "displayPx": 16,
    "files": ["audio", "beacon_sync", "detail", "freedv", "memory", "mm_beacon", "receive", "recording", "s_plot", "transmit", "tune", "voice_keyer", "waterfall", "transcription", "hamdrm", "alt_modem"],
}


def hex_to_rgba(h: str) -> tuple[int, int, int, int]:
    h = h.lstrip("#")
    if len(h) == 6:
        return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), 255
    if len(h) == 8:  # Qt order #AARRGGBB
        return int(h[2:4], 16), int(h[4:6], 16), int(h[6:8], 16), int(h[0:2], 16)
    raise ValueError(h)


def css_color(h: str) -> str:
    r, g, b, a = hex_to_rgba(h)
    return f"#{r:02x}{g:02x}{b:02x}" if a == 255 else f"rgba({r}, {g}, {b}, {a / 255:.3f})"


def argb(h: str) -> str:
    r, g, b, a = hex_to_rgba(h)
    return f"0x{a:02X}{r:02X}{g:02X}{b:02X}"


def waterfall_lut(stops=None) -> list[str]:
    stops = stops or WATERFALL_STOPS
    out = []
    for level in range(161):
        t = level / 160
        for i in range(1, len(stops)):
            if t <= stops[i][0] + 1e-12:
                (ta, ca), (tb, cb) = stops[i - 1], stops[i]
                f = (t - ta) / (tb - ta)
                a, b = hex_to_rgba(ca), hex_to_rgba(cb)
                # like std::lround (halves rounded away from zero)
                c = [int(a[k] + f * (b[k] - a[k]) + 0.5) for k in range(3)]
                out.append("#%02x%02x%02x" % tuple(c))
                break
    return out


def build() -> dict:
    tokens: dict = {
        "meta": {
            "name": "StyXmtr Design Tokens",
            "source": "StyXmtr Commit d39f6fc, 03.12.2026",
            "document": "design/DESIGN.md",
            "colorFormat": "#RRGGBB, mit Alpha #AARRGGBB (Qt-Reihenfolge); in tokens.css als rgba()",
            "themes": ["dark", "light"],
            "defaultTheme": "dark",
        },
        "color": {
            "theme": {n: {"dark": d, "light": l, "use": u, "source": s} for n, d, l, u, s in THEME},
            "palette": {role: {"token": f"color.theme.{tok}"} for role, tok in PALETTE},
            "fusion": {k: {"dark": FUSION["dark"][k], "light": FUSION["light"][k], "use": FUSION_USE.get(k, "")}
                       for k in FUSION_USE},
            "scope": {n: {"value": v, "use": u, "source": s} for n, v, u, s in SCOPE},
            "waterfallStops": [{"at": a, "value": v} for a, v in WATERFALL_STOPS],
            "waterfallLut161": waterfall_lut(),
            "waterfallStopsSpectravue": [{"at": a, "value": v} for a, v in WATERFALL_STOPS_SPECTRAVUE],
            "waterfallLutSpectravue161": waterfall_lut(WATERFALL_STOPS_SPECTRAVUE),
            "bandplan": {k: {"dark": d, "light": l} for k, d, l in BANDPLAN},
            "consoleKey": {k: {"value": v, "use": u} for k, v, u in CONSOLE_KEYS},
            "settingsConsole": {k: {"value": v} for k, v in SETTINGS_CONSOLE},
            "logo": {k: {"value": v, "use": u} for k, v, u in LOGO},
            "bulletin": {k: {"value": v, "use": u, "source": src} for k, v, u, src in BULLETIN},
            "other": {k: {"value": v, "use": u, "source": src} for k, v, u, src in OTHER},
        },
        "font": FONT,
        "size": {k: {"value": v, "source": s} for k, (v, s) in SIZE.items()},
        "space": {f"s{v}": v for v in SPACE},
        "radius": {k: {"value": v, "source": s} for k, (v, s) in RADIUS.items()},
        "border": {"hairline": 1, "focus": 1, "pttLit": 0, "consoleKey": 3, "consoleHousing": 2},
        "opacity": {k: {"value": v, "source": s} for k, (v, s) in OPACITY.items()},
        "motion": MOTION,
        "tooltipDelayMs": {k: {"value": v, "source": s} for k, (v, s) in TOOLTIP.items()},
        "icon": ICON,
        "numberFormat": {
            "rule": "Zahlen folgen der gewaehlten Sprache der Oberflaeche (Dezimal- und Tausendertrenner), ueberall gleich",
            "qml": "Theme.num(value, decimals); Datum, Zeit, Sortierung: Theme.locale",
            "cpp": "QLocale() nach QLocale::setDefault beim Sprachwechsel",
            "exceptions": ["grosse Frequenzanzeige: immer Punkte zwischen Dreiergruppen", "Dateinamen, Netzprotokolle, Fehlerbericht: Punkt", "Prozent ohne Leerzeichen"],
            "examples": {"de": "10.489.800,000 kHz", "en": "10,489,800.000 kHz"},
            "source": "Theme.qml:59-62; translations.cpp:40",
        },
    }
    return tokens


def write_css(t: dict) -> str:
    lines = ["/* StyXmtr Design Tokens - erzeugt von tools/gen_tokens.py, nicht von Hand aendern. */",
             "/* Dunkel ist die Vorgabe (:root); hell ueber <html data-theme=\"light\">. */", "", ":root {"]
    def block(theme: str) -> list[str]:
        out = []
        for n, v in t["color"]["theme"].items():
            out.append(f"  --sx-{kebab(n)}: {css_color(v[theme])};")
        for n, v in t["color"]["fusion"].items():
            out.append(f"  --sx-fusion-{kebab(n)}: {css_color(v[theme])};")
        for n, v in t["color"]["bandplan"].items():
            out.append(f"  --sx-bandplan-{n}: {css_color(v[theme])};")
        return out
    lines += block("dark")
    for n, v in t["color"]["scope"].items():
        lines.append(f"  --sx-{kebab(n)}: {css_color(v['value'])};")
    for st in t["color"]["waterfallStops"]:
        lines.append(f"  --sx-waterfall-{int(st['at'] * 100)}: {st['value']};")
    lines.append("  --sx-waterfall-gradient: linear-gradient(to right, " + ", ".join(
        f"{s['value']} {int(s['at'] * 100)}%" for s in t["color"]["waterfallStops"]) + ");")
    lines.append("  --sx-waterfall-spectravue-gradient: linear-gradient(to right, " + ", ".join(
        f"{s['value']} {round(s['at'] * 1000) / 10:g}%" for s in t["color"]["waterfallStopsSpectravue"]) + ");")
    lines.append("  /* Qt nimmt die Systemschrift; unter Windows gemessen Segoe UI. Mac/Linux: Systemschrift, nicht gemessen (⚠ unsicher). */")
    lines.append(f"  --sx-font-ui: \"Segoe UI\", system-ui, sans-serif;")
    lines.append("  /* ui_fonts.h: Consolas, sonst die feste Schrift des Systems (QFontDatabase::FixedFont). */")
    lines.append(f"  --sx-font-mono: Consolas, monospace;")
    for n, v in t["font"].items():
        if isinstance(v.get("value"), (int, float)):
            lines.append(f"  --sx-font-{kebab(n)}: {v['value']}px;")
    for n, v in t["size"].items():
        val = v["value"]
        unitless = n.endswith("Ms") or "Segments" in n or "Fraction" in n
        lines.append(f"  --sx-size-{kebab(n)}: {val}{'' if unitless else 'px'};")
    for n, v in t["space"].items():
        lines.append(f"  --sx-space-{v}: {v}px;")
    for n, v in t["radius"].items():
        lines.append(f"  --sx-radius-{kebab(n)}: {v['value']}px;")
    for n, v in t["opacity"].items():
        lines.append(f"  --sx-opacity-{kebab(n)}: {v['value']};")
    lines += ["}", "", "[data-theme=\"light\"] {"] + block("light") + ["}", ""]
    return "\n".join(lines)


def kebab(n: str) -> str:
    out = ""
    for ch in n.replace("_", "-"):
        out += ("-" + ch.lower()) if ch.isupper() else ch
    return out


def ident(n: str) -> str:
    parts = n.split("_")
    return parts[0] + "".join(p[:1].upper() + p[1:] for p in parts[1:])


def write_h(t: dict) -> str:
    L = ["// StyXmtr Design Tokens - erzeugt von tools/gen_tokens.py, nicht von Hand aendern.",
         "// Farben als 0xAARRGGBB (passt zu QColor::fromRgba(), QRgb).",
         "#pragma once", "", "#include <cstdint>", "", "namespace Style {", ""]
    for theme in ("Dark", "Light"):
        L.append(f"namespace {theme} {{")
        key = theme.lower()
        for n, v in t["color"]["theme"].items():
            L.append(f"inline constexpr std::uint32_t {n} = {argb(v[key])}; // {v['use']}")
        L.append("namespace Fusion {")
        for n, v in t["color"]["fusion"].items():
            L.append(f"inline constexpr std::uint32_t {ident(n)} = {argb(v[key])};")
        L.append("} // namespace Fusion")
        L.append("namespace Bandplan {")
        for n, v in t["color"]["bandplan"].items():
            L.append(f"inline constexpr std::uint32_t {n} = {argb(v[key])};")
        L.append("} // namespace Bandplan")
        L.append(f"}} // namespace {theme}")
        L.append("")
    L.append("namespace Scope {")
    for n, v in t["color"]["scope"].items():
        L.append(f"inline constexpr std::uint32_t {n} = {argb(v['value'])}; // {v['use']}")
    L.append("struct Stop { double at; std::uint32_t rgb; };")
    L.append("inline constexpr Stop waterfallStops[] = {" + ", ".join(
        f"{{{s['at']:.2f}, {argb(s['value'])}}}" for s in t["color"]["waterfallStops"]) + "};")
    L.append("inline constexpr Stop waterfallStopsSpectravue[] = {" + ", ".join(
        f"{{{s['at']:.3f}, {argb(s['value'])}}}" for s in t["color"]["waterfallStopsSpectravue"]) + "};")
    L.append("inline constexpr int waterfallLevels = 160; // 161 Farbstufen 0..160")
    L.append("} // namespace Scope")
    L.append("")
    L.append("namespace ConsoleKey {")
    for n, v in t["color"]["consoleKey"].items():
        L.append(f"inline constexpr std::uint32_t {n} = {argb(v['value'])}; // {v['use']}")
    L.append("} // namespace ConsoleKey")
    L.append("")
    L.append("namespace Size {")
    for n, v in t["size"].items():
        val = v["value"]
        typ = "double" if isinstance(val, float) else "int"
        L.append(f"inline constexpr {typ} {n} = {val}; // {v['source']}")
    L.append("} // namespace Size")
    L.append("namespace Font {")
    for n, v in t["font"].items():
        if isinstance(v.get("value"), (int, float)):
            L.append(f"inline constexpr int {n} = {v['value']};")
    L.append('inline constexpr const char* mono = "Consolas";')
    L.append("} // namespace Font")
    L.append("namespace Radius {")
    for n, v in t["radius"].items():
        L.append(f"inline constexpr int {n} = {v['value']};")
    L.append("} // namespace Radius")
    L.append("namespace Opacity {")
    for n, v in t["opacity"].items():
        L.append(f"inline constexpr double {n} = {v['value']};")
    L.append("} // namespace Opacity")
    L.append("namespace TooltipDelayMs {")
    for n, v in t["tooltipDelayMs"].items():
        L.append(f"inline constexpr int {n} = {v['value']};")
    L.append("} // namespace TooltipDelayMs")
    L += ["", "} // namespace Style", ""]
    return "\n".join(L)


def write_qss(t: dict, theme: str) -> str:
    c = {n: v[theme] for n, v in t["color"]["theme"].items()}
    f = t["font"]
    return f"""/* StyXmtr-Basisstil fuer Qt Widgets ({'dunkel' if theme == 'dark' else 'hell'}).
   Erzeugt von tools/gen_tokens.py, nicht von Hand aendern.

   WICHTIG: StyXmtr selbst nutzt KEIN Stylesheet, sondern den Stil Fusion mit einer
   Palette (siehe theme/StyleHelper.h). Dieses QSS gilt nur fuer die eigenen Elemente
   unten, die Fusion nicht kennt. Knoepfe, Felder, Slider NIE ueber QSS faerben:
   QSS schaltet Fusion fuer das Widget ab und das Aussehen weicht ab. Eingeschaltete
   Tasten und PTT ueber die Palette faerben (StyleHelper::setButtonOn / setPtt). */

QLabel[sxRole="dim"] {{ color: {c['dim']}; }}
QLabel[sxRole="soft"] {{ color: {c['textSoft']}; }}
QLabel[sxRole="good"] {{ color: {c['good']}; }}
QLabel[sxRole="warn"] {{ color: {c['warn']}; }}
QLabel[sxRole="warnStrong"] {{ color: {c['warnStrong']}; }}
QLabel[sxRole="hint"] {{ color: {c['dim']}; font-size: {f['hintPx']['value']}px; }}

/* Section: Linie 1 px, Titel 13 px fett, links 8 px eingerueckt */
QFrame[sxRole="sectionLine"] {{ background: {c['border']}; border: none; min-height: 1px; max-height: 1px; }}
QLabel[sxRole="sectionTitle"] {{ color: {c['text']}; font-size: {f['sectionTitlePx']['value']}px; font-weight: bold; margin-left: 8px; }}

/* Statuszeile 26 px, Grund shadow, Texte 12 px */
QWidget[sxRole="statusBar"] {{ background: {c['shadow']}; min-height: 26px; max-height: 26px; }}
QWidget[sxRole="statusBar"] QLabel {{ font-size: {f['statusPx']['value']}px; }}
QLabel[sxRole="onAir"] {{ color: {c['textOnColor']}; background: {c['bad']}; font-size: 12px; font-weight: bold; padding: 2px; border-radius: 3px; }}

/* Grosse Frequenzanzeige */
QLabel[sxRole="frequency"] {{ color: {c['frequency']}; font-family: Consolas, monospace; font-size: {f['frequencyPx']['value']}px; font-weight: bold; }}

/* Popups wie das Startfenster */
QDialog[sxRole="popup"] {{ background: {c['popup']}; border: 1px solid {c['border']}; border-radius: 6px; }}
"""


def write_qml(t: dict) -> str:
    L = ["// StyXmtr-Theme fuer Qt Quick - erzeugt von tools/gen_tokens.py, nicht von Hand aendern.",
         "// Rollen wie src/app/qml/Theme.qml; dazu Fusion-Zustandsfarben, Anzeigefarben, Masse.",
         "pragma Singleton", "import QtQuick", "", "QtObject {",
         "    // \"dunkel\", \"hell\" oder \"system\" wie StyXmtr",
         "    property string choice: \"dunkel\"",
         "    readonly property bool dark: choice === \"hell\" ? false : choice === \"dunkel\" ? true",
         "                                 : Qt.styleHints.colorScheme !== Qt.ColorScheme.Light", ""]
    for n, v in t["color"]["theme"].items():
        L.append(f"    readonly property color {n}: dark ? \"{v['dark']}\" : \"{v['light']}\"")
    L.append("")
    L.append("    // Fusion-Zustandsfarben (nur zur Information/fuer Nicht-Fusion-Nachbauten)")
    for n, v in t["color"]["fusion"].items():
        L.append(f"    readonly property color fusion_{n}: dark ? \"{v['dark']}\" : \"{v['light']}\"")
    L.append("")
    for n, v in t["color"]["bandplan"].items():
        L.append(f"    readonly property color bandplan_{n}: dark ? \"{v['dark']}\" : \"{v['light']}\"")
    L.append("")
    for n, v in t["color"]["scope"].items():
        L.append(f"    readonly property color {n}: \"{v['value']}\"")
    L.append("    // Wasserfall-Colormap: Stuetzstellen bei 0, 25, 50, 75, 100 % (linear in RGB)")
    for st in t["color"]["waterfallStops"]:
        L.append(f"    readonly property color waterfall{int(st['at'] * 100)}: \"{st['value']}\"")
    L.append("")
    L.append(f"    readonly property int controlRow: {t['size']['controlRow']['value']}")
    for n in ("sidebarWidth", "statusBarHeight", "meterHeight", "meterNameWidth", "labelWidth", "sliderWidth",
              "valueWidth", "choiceWidth", "areaButtonWidth", "iconSize", "spotRowHeight", "bandplanHeight"):
        L.append(f"    readonly property int {n}: {t['size'][n]['value']}")
    L.append("    // Wie ui_fonts.h: Consolas, wenn vorhanden, sonst die feste Schrift des Systems (SgFonts, C++).")
    L.append("    readonly property string monoFamily: SgFonts.mono")
    L += ["}", ""]
    return "\n".join(L)


def main() -> None:
    t = build()
    (ROOT.parent / "design" / "tokens.json").write_text(json.dumps(t, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    (ROOT / "tokens.css").write_text(write_css(t), encoding="utf-8")
    (ROOT / "tokens.h").write_text(write_h(t), encoding="utf-8")
    (ROOT / "tokens.qss").write_text(write_qss(t, "dark"), encoding="utf-8")
    (ROOT / "theme").mkdir(exist_ok=True)
    (ROOT / "theme" / "styxmtr-dark.qss").write_text(write_qss(t, "dark"), encoding="utf-8")
    (ROOT / "theme" / "styxmtr-light.qss").write_text(write_qss(t, "light"), encoding="utf-8")
    (ROOT / "theme" / "StyleGuide").mkdir(exist_ok=True)
    (ROOT / "theme" / "StyleGuide" / "Theme.qml").write_text(write_qml(t), encoding="utf-8")
    n_colors = (len(t["color"]["theme"]) * 2 + len(t["color"]["fusion"]) * 2 + len(t["color"]["scope"])
                + len(t["color"]["waterfallStops"]) + len(t["color"]["waterfallStopsSpectravue"]) + len(t["color"]["bandplan"]) * 2 + len(t["color"]["consoleKey"])
                + len(t["color"]["settingsConsole"]) + len(t["color"]["logo"])
                + len(t["color"]["bulletin"]) + len(t["color"]["other"]))
    print(f"Farbwerte {n_colors}, Groessen {len(t['size'])}, Schriften {len(t['font'])}, "
          f"Radien {len(t['radius'])}, Abstaende {len(t['space'])}, Deckkraft {len(t['opacity'])}")


if __name__ == "__main__":
    main()
