// StyXmtr Design Tokens - erzeugt von tools/gen_tokens.py, nicht von Hand aendern.
// Farben als 0xAARRGGBB (passt zu QColor::fromRgba(), QRgb).
#pragma once

#include <cstdint>

namespace Style {

namespace Dark {
inline constexpr std::uint32_t window = 0xFF1A1A20; // Fenstergrund, palette.window
inline constexpr std::uint32_t pane = 0xFF24242C; // palette.alternateBase
inline constexpr std::uint32_t paneAlt = 0xFF1F1F26; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t field = 0xFF24242C; // Eingabefelder, palette.base, Kasten von CtlCheck
inline constexpr std::uint32_t shadow = 0xFF121217; // Statuszeile, palette.dark
inline constexpr std::uint32_t button = 0xFF2C2C36; // palette.button (Basis fuer Fusion-Knoepfe)
inline constexpr std::uint32_t buttonOn = 0xFF5B8CFF; // ungenutzt (Reserve); bis 18.12.2026 Fläche eingeschalteter Umschalttasten
inline constexpr std::uint32_t border = 0xFF34343F; // Trennlinien 1 px, Popup-Rand, palette.mid
inline constexpr std::uint32_t light = 0xFF3C3C48; // palette.light
inline constexpr std::uint32_t text = 0xFFE8E8F0; // Text, Werte, palette.text/windowText/buttonText
inline constexpr std::uint32_t textSoft = 0xFFBFBFCB; // Bandplan-Text, inaktive Tune-/Aufnahme-Texte
inline constexpr std::uint32_t dim = 0xFF9696A5; // Beschriftungen, Hinweise, Achsen
inline constexpr std::uint32_t placeholder = 0xFF6E6E7C; // palette.placeholderText
inline constexpr std::uint32_t accent = 0xFF5B8CFF; // Akzent: SplitHandle, Speicher, Hinweise
inline constexpr std::uint32_t meter = 0xFF5B8CFF; // Balkenanzeigen, Plotlinie
inline constexpr std::uint32_t frequency = 0xFFFFC857; // grosse Frequenzanzeige (Goldton)
inline constexpr std::uint32_t good = 0xFF3BA55D; // OK/verbunden/eingerastet, VU gruen
inline constexpr std::uint32_t warn = 0xFFC98A1E; // Warnung, Zwischenzustand, VU gelb
inline constexpr std::uint32_t warnStrong = 0xFFE5484D; // starke Warnung/Fehler in der Statuszeile
inline constexpr std::uint32_t bad = 0xFFE5484D; // Fehler, S-Meter ueber S9, VU rot, On Air
inline constexpr std::uint32_t power = 0xFFC98A1E; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t tx = 0xFFE5484D; // PTT beim Senden
inline constexpr std::uint32_t txIdle = 0xFF3A2428; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t txPane = 0xFF221A1E; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t popup = 0xFF24242C; // Grund von Popups (Startfenster, Bakentext)
inline constexpr std::uint32_t highlight = 0xFF5B8CFF; // palette.highlight (Auswahl, highlighted)
inline constexpr std::uint32_t highlightText = 0xFFFFFFFF; // palette.highlightedText
inline constexpr std::uint32_t textOnColor = 0xFFFFFFFF; // Text auf tx/bad ('white' in QML)
inline constexpr std::uint32_t frequencyZero = 0xFF555555; // Frequenzziffern bei 0 Hz ('#555')
namespace Fusion {
inline constexpr std::uint32_t outline = 0xFF131317;
inline constexpr std::uint32_t highlightedOutline = 0xFF6388DD;
inline constexpr std::uint32_t btnNormal = 0xFF37373F;
inline constexpr std::uint32_t btnHover = 0xFF393942;
inline constexpr std::uint32_t btnDown = 0xFF32323A;
inline constexpr std::uint32_t btnCheckedHighlightedFill = 0xFF393B49;
inline constexpr std::uint32_t btnHighlighted = 0xFF3E4151;
inline constexpr std::uint32_t gradNormalTop = 0xFF44444F;
inline constexpr std::uint32_t gradNormalBottom = 0xFF383841;
inline constexpr std::uint32_t gradHoverTop = 0xFF474752;
inline constexpr std::uint32_t gradHoverBottom = 0xFF3A3A43;
inline constexpr std::uint32_t btnHighlightedTop = 0xFF4D5164;
inline constexpr std::uint32_t btnHighlightedBottom = 0xFF404352;
inline constexpr std::uint32_t outlineDisabled = 0xFF15151A;
inline constexpr std::uint32_t innerContrastLine = 0x1EFFFFFF;
inline constexpr std::uint32_t topShadow = 0x12000000;
inline constexpr std::uint32_t grooveTop = 0xFF2C2C33;
inline constexpr std::uint32_t grooveBottom = 0xFF35353E;
inline constexpr std::uint32_t grooveFillTop = 0xFF5B8CFF;
inline constexpr std::uint32_t grooveFillBottom = 0xFF8EB0FF;
inline constexpr std::uint32_t grooveFillBorder = 0xFF5A7BC9;
inline constexpr std::uint32_t handleTop = 0xFF44444F;
inline constexpr std::uint32_t handleBottom = 0xFF383841;
inline constexpr std::uint32_t handleHoverTop = 0xFF474752;
inline constexpr std::uint32_t handlePressedTop = 0xFF40404A;
inline constexpr std::uint32_t handlePressedBottom = 0xFF35353D;
inline constexpr std::uint32_t handleFocusTop = 0xFF4D5164;
inline constexpr std::uint32_t handleFocusBottom = 0xFF404352;
inline constexpr std::uint32_t checkFill = 0xFF2A2A33;
inline constexpr std::uint32_t checkPressed = 0xFF38383F;
inline constexpr std::uint32_t checkBorder = 0xFF141419;
inline constexpr std::uint32_t checkmark = 0xFFC1C1C8;
inline constexpr std::uint32_t radioFill = 0xFF2D2D38;
inline constexpr std::uint32_t radioBorder = 0xFF111115;
inline constexpr std::uint32_t tabCheckedTop = 0xFF3B3B45;
inline constexpr std::uint32_t tabCheckedBottom = 0xFF393942;
inline constexpr std::uint32_t tabTop = 0xFF35353D;
inline constexpr std::uint32_t tabBottom = 0xFF313139;
inline constexpr std::uint32_t tabBorder = 0xFF141419;
inline constexpr std::uint32_t tabFrameColor = 0xFF393942;
inline constexpr std::uint32_t grooveColor = 0xFF303038;
inline constexpr std::uint32_t focusInner = 0x286388DD;
inline constexpr std::uint32_t menuBg = 0xFF1A1A20;
inline constexpr std::uint32_t menuBorder = 0xFF131317;
inline constexpr std::uint32_t menuitemHover = 0xFF5B8CFF;
inline constexpr std::uint32_t scrollHandle = 0xFF34343F;
inline constexpr std::uint32_t scrollHandlePressed = 0xFF121217;
inline constexpr std::uint32_t toolTipBase = 0xFF3C3C3C;
inline constexpr std::uint32_t toolTipText = 0xFFD4D4D4;
inline constexpr std::uint32_t lightShade = 0x5AFFFFFF;
inline constexpr std::uint32_t darkShade = 0x3C000000;
} // namespace Fusion
namespace Bandplan {
inline constexpr std::uint32_t cw = 0xFF2C3B63;
inline constexpr std::uint32_t digital = 0xFF27493A;
inline constexpr std::uint32_t phone = 0xFF4A2F39;
inline constexpr std::uint32_t beacon = 0xFF4D4430;
inline constexpr std::uint32_t fm = 0xFF3D3157;
inline constexpr std::uint32_t sat = 0xFF22474B;
inline constexpr std::uint32_t other = 0xFF383B40;
} // namespace Bandplan
} // namespace Dark

namespace Light {
inline constexpr std::uint32_t window = 0xFFFFFFFF; // Fenstergrund, palette.window
inline constexpr std::uint32_t pane = 0xFFF4F4F7; // palette.alternateBase
inline constexpr std::uint32_t paneAlt = 0xFFF9F9FB; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t field = 0xFFFFFFFF; // Eingabefelder, palette.base, Kasten von CtlCheck
inline constexpr std::uint32_t shadow = 0xFFD4D4DC; // Statuszeile, palette.dark
inline constexpr std::uint32_t button = 0xFFECECF1; // palette.button (Basis fuer Fusion-Knoepfe)
inline constexpr std::uint32_t buttonOn = 0xFF2F6FED; // ungenutzt (Reserve); bis 18.12.2026 Fläche eingeschalteter Umschalttasten
inline constexpr std::uint32_t border = 0xFFDCDCE3; // Trennlinien 1 px, Popup-Rand, palette.mid
inline constexpr std::uint32_t light = 0xFFFFFFFF; // palette.light
inline constexpr std::uint32_t text = 0xFF1C1C22; // Text, Werte, palette.text/windowText/buttonText
inline constexpr std::uint32_t textSoft = 0xFF3C3C46; // Bandplan-Text, inaktive Tune-/Aufnahme-Texte
inline constexpr std::uint32_t dim = 0xFF63636F; // Beschriftungen, Hinweise, Achsen
inline constexpr std::uint32_t placeholder = 0xFF9A9AA6; // palette.placeholderText
inline constexpr std::uint32_t accent = 0xFF2F6FED; // Akzent: SplitHandle, Speicher, Hinweise
inline constexpr std::uint32_t meter = 0xFF2F6FED; // Balkenanzeigen, Plotlinie
inline constexpr std::uint32_t frequency = 0xFF9A6A00; // grosse Frequenzanzeige (Goldton)
inline constexpr std::uint32_t good = 0xFF2F9653; // OK/verbunden/eingerastet, VU gruen
inline constexpr std::uint32_t warn = 0xFFA56A10; // Warnung, Zwischenzustand, VU gelb
inline constexpr std::uint32_t warnStrong = 0xFFD1373C; // starke Warnung/Fehler in der Statuszeile
inline constexpr std::uint32_t bad = 0xFFD1373C; // Fehler, S-Meter ueber S9, VU rot, On Air
inline constexpr std::uint32_t power = 0xFFA56A10; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t tx = 0xFFD1373C; // PTT beim Senden
inline constexpr std::uint32_t txIdle = 0xFFF8E1E2; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t txPane = 0xFFFCF2F2; // Reserve, in StyXmtr ungenutzt
inline constexpr std::uint32_t popup = 0xFFFFFFFF; // Grund von Popups (Startfenster, Bakentext)
inline constexpr std::uint32_t highlight = 0xFF2F6FED; // palette.highlight (Auswahl, highlighted)
inline constexpr std::uint32_t highlightText = 0xFFFFFFFF; // palette.highlightedText
inline constexpr std::uint32_t textOnColor = 0xFFFFFFFF; // Text auf tx/bad ('white' in QML)
inline constexpr std::uint32_t frequencyZero = 0xFF555555; // Frequenzziffern bei 0 Hz ('#555')
namespace Fusion {
inline constexpr std::uint32_t outline = 0xFFB6B6B6;
inline constexpr std::uint32_t highlightedOutline = 0xFF5489EC;
inline constexpr std::uint32_t btnNormal = 0xFFE7E7EA;
inline constexpr std::uint32_t btnHover = 0xFFF0F0F3;
inline constexpr std::uint32_t btnDown = 0xFFD2D2D4;
inline constexpr std::uint32_t btnCheckedHighlightedFill = 0xFFC9CDD4;
inline constexpr std::uint32_t btnHighlighted = 0xFFDDE1EA;
inline constexpr std::uint32_t gradNormalTop = 0xFFFFFFFF;
inline constexpr std::uint32_t gradNormalBottom = 0xFFECECEE;
inline constexpr std::uint32_t gradHoverTop = 0xFFFFFFFF;
inline constexpr std::uint32_t gradHoverBottom = 0xFFF5F5F8;
inline constexpr std::uint32_t btnHighlightedTop = 0xFFFFFFFF;
inline constexpr std::uint32_t btnHighlightedBottom = 0xFFE2E5EE;
inline constexpr std::uint32_t outlineDisabled = 0xFFD1D1D1;
inline constexpr std::uint32_t innerContrastLine = 0x1EFFFFFF;
inline constexpr std::uint32_t topShadow = 0x12000000;
inline constexpr std::uint32_t grooveTop = 0xFFBDBDBF;
inline constexpr std::uint32_t grooveBottom = 0xFFE4E4E7;
inline constexpr std::uint32_t grooveFillTop = 0xFF2F6FED;
inline constexpr std::uint32_t grooveFillBottom = 0xFF508BFF;
inline constexpr std::uint32_t grooveFillBorder = 0xFF4C7DD7;
inline constexpr std::uint32_t handleTop = 0xFFFFFFFF;
inline constexpr std::uint32_t handleBottom = 0xFFECECEE;
inline constexpr std::uint32_t handleHoverTop = 0xFFFFFFFF;
inline constexpr std::uint32_t handlePressedTop = 0xFFFFFFFF;
inline constexpr std::uint32_t handlePressedBottom = 0xFFDFDFE1;
inline constexpr std::uint32_t handleFocusTop = 0xFFFFFFFF;
inline constexpr std::uint32_t handleFocusBottom = 0xFFE2E5EE;
inline constexpr std::uint32_t checkFill = 0xFFFFFFFF;
inline constexpr std::uint32_t checkPressed = 0xFFDCDCDD;
inline constexpr std::uint32_t checkBorder = 0xFFC8C8C8;
inline constexpr std::uint32_t checkmark = 0xFF17171C;
inline constexpr std::uint32_t radioFill = 0xFFFFFFFF;
inline constexpr std::uint32_t radioBorder = 0xFFAAAAAA;
inline constexpr std::uint32_t tabCheckedTop = 0xFFFAFAFD;
inline constexpr std::uint32_t tabCheckedBottom = 0xFFF0F0F3;
inline constexpr std::uint32_t tabTop = 0xFFDEDEE1;
inline constexpr std::uint32_t tabBottom = 0xFFCFCFD1;
inline constexpr std::uint32_t tabBorder = 0xFFC8C8C8;
inline constexpr std::uint32_t tabFrameColor = 0xFFF0F0F3;
inline constexpr std::uint32_t grooveColor = 0xFFD0D0D2;
inline constexpr std::uint32_t focusInner = 0x285489EC;
inline constexpr std::uint32_t menuBg = 0xFFFFFFFF;
inline constexpr std::uint32_t menuBorder = 0xFFB6B6B6;
inline constexpr std::uint32_t menuitemHover = 0xFF2F6FED;
inline constexpr std::uint32_t scrollHandle = 0xFFDCDCE3;
inline constexpr std::uint32_t scrollHandlePressed = 0xFFD4D4DC;
inline constexpr std::uint32_t toolTipBase = 0xFF3C3C3C;
inline constexpr std::uint32_t toolTipText = 0xFFD4D4D4;
inline constexpr std::uint32_t lightShade = 0x5AFFFFFF;
inline constexpr std::uint32_t darkShade = 0x3C000000;
} // namespace Fusion
namespace Bandplan {
inline constexpr std::uint32_t cw = 0xFFDFE6FB;
inline constexpr std::uint32_t digital = 0xFFE3F2E7;
inline constexpr std::uint32_t phone = 0xFFFBE7EA;
inline constexpr std::uint32_t beacon = 0xFFE8DCC0;
inline constexpr std::uint32_t fm = 0xFFECE4F8;
inline constexpr std::uint32_t sat = 0xFFDCF0F1;
inline constexpr std::uint32_t other = 0xFFE6E7EA;
} // namespace Bandplan
} // namespace Light

namespace Scope {
inline constexpr std::uint32_t scopeBackground = 0xFF060A1A; // Grund Spektrum/Wasserfall (QColor 6,10,26)
inline constexpr std::uint32_t scopeFill = 0xFF040612; // setFillColor (unter dem Grund, 4,6,18)
inline constexpr std::uint32_t scopeCurve = 0xFF78D2EB; // Spektrumkurve und Basis von Fuellung/Gitter (120,210,235); Kurve von PlutoTRX und LogRunner, in StyXmtr seit 12.12.2026 ohne Farbschema
inline constexpr std::uint32_t scopeCurveDef = 0xFFE8C83C; // Spektrumkurve der Farbschemata StyXmtr Def#1 bis Def#3 (232,200,60, Farbe bei 0.75), Fuellung/Gitter davon abgeleitet
inline constexpr std::uint32_t scopeCurveSpectravue = 0xFFFF8800; // Spektrumkurve im Farbschema Spectravue (Farbe bei 0.75), Fuellung/Gitter davon abgeleitet
inline constexpr std::uint32_t scopeGrid = 0x1A78D2EB; // Pegelgitter alle 6 dB = scopeCurve mit Alpha 0.10
inline constexpr std::uint32_t scopeFillTop = 0xB378D2EB; // Fuellung oben (am Rauschboden) = scopeCurve Alpha 0.70
inline constexpr std::uint32_t scopeFillBottom = 0x3878D2EB; // Fuellung unten = scopeCurve Alpha 0.22
inline constexpr std::uint32_t scaleLine = 0xFF3C4B64; // senkrechte Frequenzlinien (60,75,100)
inline constexpr std::uint32_t scaleText = 0xFFAAB9D2; // Frequenzbeschriftung oben (170,185,210); halbiert als Linie der DX-Spots
inline constexpr std::uint32_t levelLine = 0x28FFFFFF; // Pegellinien S1-S8/dBm (255,255,255,40)
inline constexpr std::uint32_t levelText = 0xFFAAB4C8; // Pegelbeschriftung (170,180,200)
inline constexpr std::uint32_t anchorLine = 0x96FFC857; // S9-Linie (255,200,87,150)
inline constexpr std::uint32_t anchor = 0xFFFFC857; // S9-Text, Peak-Marke, Detail-Marker (255,200,87)
inline constexpr std::uint32_t peakText = 0xFFFFDC8C; // Peak-Beschriftung (255,220,140)
inline constexpr std::uint32_t scopeHold = 0x99FFFFFF; // Max-Hold-Linie im Spektrum (255,255,255,153), duenn ohne Flaeche
inline constexpr std::uint32_t passband = 0x1AFFFFFF; // Filterbereich in der Detailansicht, 90 % transparent (255,255,255,26)
inline constexpr std::uint32_t vfoMarker = 0xFFFF503C; // VFO-Linie und -Marke (255,80,60); 0-Linie der Detailansicht
inline constexpr std::uint32_t markerLabelBg = 0xB4040612; // Grund der VFO-Marke (4,6,18,180)
inline constexpr std::uint32_t guideRade1 = 0xFF78D2FF; // Hilfslinien RADE V1 in der Detailansicht (USB-D, LSB-D)
inline constexpr std::uint32_t guideRade2 = 0xFF78E6A0; // Hilfslinien RADE V2 in der Detailansicht
inline constexpr std::uint32_t guideHamdrm = 0xFFF5F5FA; // Hilfslinien HamDRM in der Detailansicht
inline constexpr std::uint32_t guideAlt = 0xFFFF8CF0; // Hilfslinien ALT-Modem in der Detailansicht
inline constexpr std::uint32_t traceBackground = 0xFF0A0C14; // Fill der Trace/Wave-Items (10,12,20)
inline constexpr std::uint32_t traceGrid = 0x14FFFFFF; // Gitter Trace (255,255,255,20)
inline constexpr std::uint32_t traceDivider = 0xFFDCE1EB; // Trennlinie Spektrum/Wasserfall im Trace (220,225,235)
inline constexpr std::uint32_t waveGrid = 0x16FFFFFF; // Raster Wave (255,255,255,22)
inline constexpr std::uint32_t waveZero = 0x3CFFFFFF; // Nulllinie Wave (255,255,255,60)
inline constexpr std::uint32_t waveCurve = 0xFF78D2FF; // Wave-Kurve (120,210,255)
inline constexpr std::uint32_t waveTriggered = 0xFF78E6A0; // Wave-Kurve getriggert (120,230,160)
inline constexpr std::uint32_t plotScopeArea = 0xFF0A0E1A; // LinePlot scopeStyle Flaeche rgb(10,14,26)
inline constexpr std::uint32_t plotScopeFrame = 0xFF283246; // LinePlot scopeStyle Rahmen rgb(40,50,70)
inline constexpr std::uint32_t plotAnchorLine = 0x96FFC857; // LinePlot S9-Linie rgba(255,200,87,0.59)
inline constexpr std::uint32_t plotTickLine = 0x29FFFFFF; // LinePlot Tick-Linie rgba(255,255,255,0.16)
inline constexpr std::uint32_t plotTickText = 0xFFAAB4C8; // LinePlot Tick-Text rgb(170,180,200)
inline constexpr std::uint32_t plotArea = 0x45288CDC; // LinePlot Flaeche rgba(40,140,220,0.27); bis 12.12.2026 im Farbschema StyXmtr Default
inline constexpr std::uint32_t plotCurve = 0xFF78D2FF; // LinePlot Kurve scopeStyle rgb(120,210,255); bis 12.12.2026 im Farbschema StyXmtr Default
inline constexpr std::uint32_t plotAreaDef = 0x45E8C83C; // LinePlot Flaeche der Farbschemata StyXmtr Def#1 bis Def#3 (scopeCurveDef, Alpha 0.27)
inline constexpr std::uint32_t plotCurveDef = 0xFFE8C83C; // LinePlot Kurve der Farbschemata StyXmtr Def#1 bis Def#3
inline constexpr std::uint32_t plotAreaSpectravue = 0x45FF8800; // LinePlot Flaeche im Farbschema Spectravue (scopeCurveSpectravue, Alpha 0.27)
inline constexpr std::uint32_t plotCurveSpectravue = 0xFFFF8800; // LinePlot Kurve im Farbschema Spectravue
inline constexpr std::uint32_t plotValueText = 0xFFC8D2E1; // LinePlot Werte innen rgb(200,210,225)
struct Stop { double at; std::uint32_t rgb; };
inline constexpr Stop waterfallStops[] = {{0.00, 0xFF060A1A}, {0.25, 0xFF0E2E78}, {0.50, 0xFF1A8CAA}, {0.75, 0xFFE8C83C}, {1.00, 0xFFFFFFEB}};
inline constexpr Stop waterfallStopsSpectravue[] = {{0.000, 0xFF000000}, {0.125, 0xFF0000E7}, {0.250, 0xFF0094FF}, {0.375, 0xFF00FFB8}, {0.500, 0xFF2EFF00}, {0.625, 0xFFFFFF00}, {0.750, 0xFFFF8800}, {0.875, 0xFFFF0000}, {1.000, 0xFFFF007C}};
inline constexpr int waterfallLevels = 160; // 161 Farbstufen 0..160
} // namespace Scope

namespace ConsoleKey {
inline constexpr std::uint32_t empty = 0xFF000000; // leere Taste ohne Text
inline constexpr std::uint32_t offline = 0xFF303030; // nicht verbunden
inline constexpr std::uint32_t off = 0xFF14214D; // belegt, aus
inline constexpr std::uint32_t on = 0xFFE08A2C; // eingeschaltet
inline constexpr std::uint32_t onAir = 0xFFC02020; // sendet
inline constexpr std::uint32_t text = 0xFFFFFFFF; // Text, bold
inline constexpr std::uint32_t pageText = 0xFFC8C8C8; // Seitenzahl 12 px
} // namespace ConsoleKey

namespace Size {
inline constexpr int windowStartWidth = 1280; // Main.qml:14
inline constexpr int windowStartHeight = 800; // Main.qml:15
inline constexpr int windowMinWidth = 1140; // Main.qml:17
inline constexpr int windowMinHeight = 560; // Main.qml:17
inline constexpr int sidebarWidth = 250; // Main.qml:1426-1428
inline constexpr int sidebarRightMargin = 16; // Main.qml:1420
inline constexpr int memoryRxWidth = 280; // Main.qml:1073-1074
inline constexpr int pageX = 8; // Main.qml:723
inline constexpr int pageSpacing = 12; // Main.qml:725
inline constexpr int statusBarHeight = 26; // Main.qml:1843
inline constexpr int statusBarMargin = 10; // Main.qml:1849-1850
inline constexpr int statusBarSpacing = 18; // Main.qml:1851
inline constexpr int statusToolButtonHeight = 22; // Main.qml:1865
inline constexpr int statusDot = 10; // Main.qml:1852
inline constexpr int controlRow = 24; // Theme.qml:53
inline constexpr int buttonHeight = 24; // Fusion: ButtonPanel implicitHeight
inline constexpr int buttonMinWidth = 80; // Fusion
inline constexpr int buttonPadding = 4; // Fusion Button.qml
inline constexpr int buttonIconSpacing = 6; // Fusion
inline constexpr int comboBoxHeight = 24; // Fusion ComboBox implicitHeight
inline constexpr int comboBoxArrowWidth = 20; // Fusion
inline constexpr int textFieldHeight = 24; // Fusion
inline constexpr int spinBoxHeight = 24; // Fusion
inline constexpr int sliderHeight = 13; // Fusion
inline constexpr int sliderGroove = 5; // Fusion SliderGroove
inline constexpr int sliderHandle = 13; // Fusion SliderHandle
inline constexpr int checkIndicatorFusion = 14; // Fusion CheckIndicator
inline constexpr int checkIndicatorCtl = 18; // CtlCheck.qml:42-49
inline constexpr int tabHeight = 21; // Fusion TabButton
inline constexpr int scrollBarFusion = 10; // Fusion ScrollBar
inline constexpr int scrollBarApp = 20; // Main.qml:714 (2 x Fusion)
inline constexpr int menuItemHeight = 28; // Fusion MenuItem
inline constexpr int tooltipPadding = 6; // Fusion ToolTip
inline constexpr int popupPadding = 6; // Fusion Popup
inline constexpr int labelWidth = 128; // CtlSlider.qml:21
inline constexpr int sliderWidth = 112; // CtlSlider.qml:22
inline constexpr int valueWidth = 64; // CtlSlider.qml:23
inline constexpr int sliderMinWidth = 36; // CtlSlider.qml:29
inline constexpr int choiceWidth = 150; // CtlChoice.qml:17
inline constexpr int compactLabelMin = 104; // RigControls.qml:76-82
inline constexpr int compactSlider = 92; // RigControls.qml:76-82
inline constexpr int compactValue = 52; // RigControls.qml:76-82
inline constexpr int meterHeight = 10; // Meter.qml:48
inline constexpr int meterNameWidth = 44; // Meter.qml:35-39
inline constexpr int meterSegments = 12; // Meter.qml:18
inline constexpr int meterSegmentsVu = 15; // Instruments.qml:25,98,109
inline constexpr int meterGap = 1; // Meter.qml:56-57
inline constexpr int meterPeakHoldMs = 20000; // PeakHold.qml:14
inline constexpr int frequencyUnderline = 3; // FrequencyDisplay.qml:58
inline constexpr int frequencyUnderlineOffset = -5; // FrequencyDisplay.qml:57
inline constexpr int sectionLine = 1; // Section.qml:32-45
inline constexpr int sectionInset = 8; // Section.qml:84-85
inline constexpr int sectionBottom = 6; // Section.qml:86
inline constexpr int sectionSpacing = 4; // Section.qml:87
inline constexpr int spotRowHeight = 15; // SpotStrip.qml:20
inline constexpr int spotStripBottom = 6; // SpotStrip.qml:24
inline constexpr int bandplanHeight = 14; // Main.qml:877
inline constexpr int splitHandleHeight = 8; // SplitHandle.qml:20-23
inline constexpr int splitHandleLine = 2; // SplitHandle.qml:28-35
inline constexpr int scopeHeightDefault = 420; // Theme.qml:26
inline constexpr int scopeHeightMin = 200; // SettingsDialog.qml:274
inline constexpr int scopeHeightMax = 900; // SettingsDialog.qml:274
inline constexpr double spectrumFractionDefault = 0.2; // Main.qml:305
inline constexpr int scaleAxisHeight = 16; // waterfall_item.cpp:384
inline constexpr int levelLabelLeft = 30; // waterfall_item.cpp:395
inline constexpr int markerLabelHeight = 12; // waterfall_item.cpp:601
inline constexpr int markerLabelTop = 14; // waterfall_item.cpp:603
inline constexpr int areaButtonWidth = 120; // Main.qml:553
inline constexpr int iconSize = 16; // Main.qml:557-558
inline constexpr int rigOffsetButton = 56; // VfoBlock.qml:197-212
inline constexpr int memoryKey = 52; // MemoryKeys.qml:97
inline constexpr int memoryKeySmall = 36; // MemoryKeys.qml:106
inline constexpr int voiceKey = 120; // VoiceKeyer.qml:49
inline constexpr int voiceRecordKey = 30; // VoiceKeyer.qml:55-61
inline constexpr int stripWidth = 30; // AudioPanel.qml:67
inline constexpr int eqLowCutDivider = 1; // AudioPanel.qml:316-323 (1 px border, Rand 2/2)
inline constexpr int sidebarCompactLabel = 56; // Main.qml:1646,1661
inline constexpr int sidebarCompactSlider = 100; // Main.qml:1646,1661
inline constexpr int afSetColumnSpacing = 6; // Main.qml:1617
inline constexpr int settingsDeviceCombo = 360; // SettingsDialog.qml:370
inline constexpr int offsetCheckWidth = 110; // SettingsDialog.qml:607
inline constexpr int offsetField = 120; // SettingsDialog.qml:613
inline constexpr int stripHeight = 134; // AudioPanel.qml:36
inline constexpr int settingsWindowWidth = 760; // SettingsDialog.qml:25
inline constexpr int settingsWindowHeight = 600; // SettingsDialog.qml:26
inline constexpr int settingsWindowMinWidth = 560; // SettingsDialog.qml:27
inline constexpr int settingsWindowMinHeight = 400; // SettingsDialog.qml:28
inline constexpr int dialogMaxWidth = 700; // APPLY.md 2.1, Popup-Muster
inline constexpr int dialogMaxHeight = 520; // APPLY.md 2.1, Popup-Muster
inline constexpr int dialogMargin = 40; // APPLY.md 2.1, Popup-Muster
inline constexpr int hintLeftWidth = 380; // HintRow.qml:15
inline constexpr int hintRightMin = 240; // HintRow.qml:28-33
inline constexpr int logoWidth = 128; // SettingsDialog.qml:1934-1939
inline constexpr int logoHeight = 112; // SettingsDialog.qml:1934-1939
inline constexpr int linePlotHeight = 120; // LinePlot.qml:34
inline constexpr int tracePlotHeight = 150; // DetailView.qml:77,87
inline constexpr int area2MinHeight = 150; // Main.qml:1382
} // namespace Size
namespace Font {
inline constexpr int basePx = 12;
inline constexpr int lineHeightBasePx = 16;
inline constexpr int heldNotePx = 48;
inline constexpr int frequencyPx = 40;
inline constexpr int frequencyDotPx = 32;
inline constexpr int clockPx = 24;
inline constexpr int titleStartPx = 20;
inline constexpr int emptyHintPx = 16;
inline constexpr int sectionTitlePx = 13;
inline constexpr int checkMarkPx = 13;
inline constexpr int statusPx = 12;
inline constexpr int hintPx = 12;
inline constexpr int areaButtonPx = 12;
inline constexpr int smallPx = 11;
inline constexpr int spotMarkPx = 11;
inline constexpr int settingsSubtitlePx = 12;
inline constexpr int scaleFrequencyPx = 11;
inline constexpr int scaleLevelPx = 10;
inline constexpr int markerLabelPx = 10;
inline constexpr int stripPx = 10;
inline constexpr int bandplanPx = 9;
inline constexpr int monoSmallPx = 11;
inline constexpr const char* mono = "Consolas";
} // namespace Font
namespace Radius {
inline constexpr int none = 0;
inline constexpr int meter = 1;
inline constexpr int fusion = 2;
inline constexpr int pttLit = 2;
inline constexpr int onAir = 3;
inline constexpr int checkCtl = 3;
inline constexpr int reportField = 3;
inline constexpr int popupSmall = 4;
inline constexpr int list = 4;
inline constexpr int dialog = 6;
inline constexpr int dot = 5;
} // namespace Radius
namespace Opacity {
inline constexpr double meterOff = 0.25;
inline constexpr double meterRowNoValue = 0.5;
inline constexpr double eqOff = 0.55;
inline constexpr double frequencyDot = 0.6;
inline constexpr double splitHandleActive = 0.8;
inline constexpr double scrollHandle = 0.75;
inline constexpr double scopeInstruments = 0.75;
inline constexpr double guideStrip = 0.2;
inline constexpr double guideHidden = 0.5;
inline constexpr double scopeHeldNote = 0.25;
} // namespace Opacity
namespace TooltipDelayMs {
inline constexpr int short = 300;
inline constexpr int normal = 600;
inline constexpr int long = 800;
inline constexpr int immediate = 0;
} // namespace TooltipDelayMs

} // namespace Style
