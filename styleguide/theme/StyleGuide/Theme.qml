// StyXmtr-Theme fuer Qt Quick - erzeugt von tools/gen_tokens.py, nicht von Hand aendern.
// Rollen wie src/app/qml/Theme.qml; dazu Fusion-Zustandsfarben, Anzeigefarben, Masse.
pragma Singleton
import QtQuick

QtObject {
    // "dunkel", "hell" oder "system" wie StyXmtr
    property string choice: "dunkel"
    readonly property bool dark: choice === "hell" ? false : choice === "dunkel" ? true
                                 : Qt.styleHints.colorScheme !== Qt.ColorScheme.Light

    readonly property color window: dark ? "#1a1a20" : "#ffffff"
    readonly property color pane: dark ? "#24242c" : "#f4f4f7"
    readonly property color paneAlt: dark ? "#1f1f26" : "#f9f9fb"
    readonly property color field: dark ? "#24242c" : "#ffffff"
    readonly property color shadow: dark ? "#121217" : "#d4d4dc"
    readonly property color button: dark ? "#2c2c36" : "#ececf1"
    readonly property color buttonOn: dark ? "#5b8cff" : "#2f6fed"
    readonly property color border: dark ? "#34343f" : "#dcdce3"
    readonly property color light: dark ? "#3c3c48" : "#ffffff"
    readonly property color text: dark ? "#e8e8f0" : "#1c1c22"
    readonly property color textSoft: dark ? "#bfbfcb" : "#3c3c46"
    readonly property color dim: dark ? "#9696a5" : "#63636f"
    readonly property color placeholder: dark ? "#6e6e7c" : "#9a9aa6"
    readonly property color accent: dark ? "#5b8cff" : "#2f6fed"
    readonly property color meter: dark ? "#5b8cff" : "#2f6fed"
    readonly property color frequency: dark ? "#ffc857" : "#9a6a00"
    readonly property color good: dark ? "#3ba55d" : "#2f9653"
    readonly property color warn: dark ? "#c98a1e" : "#a56a10"
    readonly property color warnStrong: dark ? "#e5484d" : "#d1373c"
    readonly property color bad: dark ? "#e5484d" : "#d1373c"
    readonly property color power: dark ? "#c98a1e" : "#a56a10"
    readonly property color tx: dark ? "#e5484d" : "#d1373c"
    readonly property color txIdle: dark ? "#3a2428" : "#f8e1e2"
    readonly property color txPane: dark ? "#221a1e" : "#fcf2f2"
    readonly property color popup: dark ? "#24242c" : "#ffffff"
    readonly property color highlight: dark ? "#5b8cff" : "#2f6fed"
    readonly property color highlightText: dark ? "#ffffff" : "#ffffff"
    readonly property color textOnColor: dark ? "#ffffff" : "#ffffff"
    readonly property color frequencyZero: dark ? "#555555" : "#555555"

    // Fusion-Zustandsfarben (nur zur Information/fuer Nicht-Fusion-Nachbauten)
    readonly property color fusion_outline: dark ? "#131317" : "#b6b6b6"
    readonly property color fusion_highlightedOutline: dark ? "#6388dd" : "#5489ec"
    readonly property color fusion_btn_normal: dark ? "#37373f" : "#e7e7ea"
    readonly property color fusion_btn_hover: dark ? "#393942" : "#f0f0f3"
    readonly property color fusion_btn_down: dark ? "#32323a" : "#d2d2d4"
    readonly property color fusion_btn_checked_highlighted_fill: dark ? "#393b49" : "#c9cdd4"
    readonly property color fusion_btn_highlighted: dark ? "#3e4151" : "#dde1ea"
    readonly property color fusion_grad_normal_top: dark ? "#44444f" : "#ffffff"
    readonly property color fusion_grad_normal_bottom: dark ? "#383841" : "#ececee"
    readonly property color fusion_grad_hover_top: dark ? "#474752" : "#ffffff"
    readonly property color fusion_grad_hover_bottom: dark ? "#3a3a43" : "#f5f5f8"
    readonly property color fusion_btn_highlighted_top: dark ? "#4d5164" : "#ffffff"
    readonly property color fusion_btn_highlighted_bottom: dark ? "#404352" : "#e2e5ee"
    readonly property color fusion_outline_disabled: dark ? "#15151a" : "#d1d1d1"
    readonly property color fusion_innerContrastLine: dark ? "#1effffff" : "#1effffff"
    readonly property color fusion_topShadow: dark ? "#12000000" : "#12000000"
    readonly property color fusion_groove_top: dark ? "#2c2c33" : "#bdbdbf"
    readonly property color fusion_groove_bottom: dark ? "#35353e" : "#e4e4e7"
    readonly property color fusion_groove_fill_top: dark ? "#5b8cff" : "#2f6fed"
    readonly property color fusion_groove_fill_bottom: dark ? "#8eb0ff" : "#508bff"
    readonly property color fusion_groove_fill_border: dark ? "#5a7bc9" : "#4c7dd7"
    readonly property color fusion_handle_top: dark ? "#44444f" : "#ffffff"
    readonly property color fusion_handle_bottom: dark ? "#383841" : "#ececee"
    readonly property color fusion_handle_hover_top: dark ? "#474752" : "#ffffff"
    readonly property color fusion_handle_pressed_top: dark ? "#40404a" : "#ffffff"
    readonly property color fusion_handle_pressed_bottom: dark ? "#35353d" : "#dfdfe1"
    readonly property color fusion_handle_focus_top: dark ? "#4d5164" : "#ffffff"
    readonly property color fusion_handle_focus_bottom: dark ? "#404352" : "#e2e5ee"
    readonly property color fusion_check_fill: dark ? "#2a2a33" : "#ffffff"
    readonly property color fusion_check_pressed: dark ? "#38383f" : "#dcdcdd"
    readonly property color fusion_check_border: dark ? "#141419" : "#c8c8c8"
    readonly property color fusion_checkmark: dark ? "#c1c1c8" : "#17171c"
    readonly property color fusion_radio_fill: dark ? "#2d2d38" : "#ffffff"
    readonly property color fusion_radio_border: dark ? "#111115" : "#aaaaaa"
    readonly property color fusion_tab_checked_top: dark ? "#3b3b45" : "#fafafd"
    readonly property color fusion_tab_checked_bottom: dark ? "#393942" : "#f0f0f3"
    readonly property color fusion_tab_top: dark ? "#35353d" : "#dedee1"
    readonly property color fusion_tab_bottom: dark ? "#313139" : "#cfcfd1"
    readonly property color fusion_tab_border: dark ? "#141419" : "#c8c8c8"
    readonly property color fusion_tabFrameColor: dark ? "#393942" : "#f0f0f3"
    readonly property color fusion_grooveColor: dark ? "#303038" : "#d0d0d2"
    readonly property color fusion_focus_inner: dark ? "#286388dd" : "#285489ec"
    readonly property color fusion_menu_bg: dark ? "#1a1a20" : "#ffffff"
    readonly property color fusion_menu_border: dark ? "#131317" : "#b6b6b6"
    readonly property color fusion_menuitem_hover: dark ? "#5b8cff" : "#2f6fed"
    readonly property color fusion_scroll_handle: dark ? "#34343f" : "#dcdce3"
    readonly property color fusion_scroll_handle_pressed: dark ? "#121217" : "#d4d4dc"
    readonly property color fusion_toolTipBase: dark ? "#3c3c3c" : "#3c3c3c"
    readonly property color fusion_toolTipText: dark ? "#d4d4d4" : "#d4d4d4"
    readonly property color fusion_lightShade: dark ? "#5affffff" : "#5affffff"
    readonly property color fusion_darkShade: dark ? "#3c000000" : "#3c000000"

    readonly property color bandplan_cw: dark ? "#2c3b63" : "#dfe6fb"
    readonly property color bandplan_digital: dark ? "#27493a" : "#e3f2e7"
    readonly property color bandplan_phone: dark ? "#4a2f39" : "#fbe7ea"
    readonly property color bandplan_beacon: dark ? "#4d4430" : "#e8dcc0"
    readonly property color bandplan_fm: dark ? "#3d3157" : "#ece4f8"
    readonly property color bandplan_sat: dark ? "#22474b" : "#dcf0f1"
    readonly property color bandplan_other: dark ? "#383b40" : "#e6e7ea"

    readonly property color scopeBackground: "#060a1a"
    readonly property color scopeFill: "#040612"
    readonly property color scopeCurve: "#78d2eb"
    readonly property color scopeCurveDef: "#e8c83c"
    readonly property color scopeCurveSpectravue: "#ff8800"
    readonly property color scopeGrid: "#1a78d2eb"
    readonly property color scopeFillTop: "#b378d2eb"
    readonly property color scopeFillBottom: "#3878d2eb"
    readonly property color scaleLine: "#3c4b64"
    readonly property color scaleText: "#aab9d2"
    readonly property color levelLine: "#28ffffff"
    readonly property color levelText: "#aab4c8"
    readonly property color anchorLine: "#96ffc857"
    readonly property color anchor: "#ffc857"
    readonly property color peakText: "#ffdc8c"
    readonly property color scopeHold: "#99ffffff"
    readonly property color passband: "#1affffff"
    readonly property color vfoMarker: "#ff503c"
    readonly property color markerLabelBg: "#b4040612"
    readonly property color guideLine: "#ff8cf0"
    readonly property color traceBackground: "#0a0c14"
    readonly property color traceGrid: "#14ffffff"
    readonly property color traceDivider: "#dce1eb"
    readonly property color waveGrid: "#16ffffff"
    readonly property color waveZero: "#3cffffff"
    readonly property color waveCurve: "#78d2ff"
    readonly property color waveTriggered: "#78e6a0"
    readonly property color plotScopeArea: "#0a0e1a"
    readonly property color plotScopeFrame: "#283246"
    readonly property color plotAnchorLine: "#96ffc857"
    readonly property color plotTickLine: "#29ffffff"
    readonly property color plotTickText: "#aab4c8"
    readonly property color plotArea: "#45288cdc"
    readonly property color plotCurve: "#78d2ff"
    readonly property color plotAreaDef: "#45e8c83c"
    readonly property color plotCurveDef: "#e8c83c"
    readonly property color plotAreaSpectravue: "#45ff8800"
    readonly property color plotCurveSpectravue: "#ff8800"
    readonly property color plotValueText: "#c8d2e1"
    // Wasserfall-Colormap: Stuetzstellen bei 0, 25, 50, 75, 100 % (linear in RGB)
    readonly property color waterfall0: "#060a1a"
    readonly property color waterfall25: "#0e2e78"
    readonly property color waterfall50: "#1a8caa"
    readonly property color waterfall75: "#e8c83c"
    readonly property color waterfall100: "#ffffeb"

    readonly property int controlRow: 24
    readonly property int sidebarWidth: 250
    readonly property int statusBarHeight: 26
    readonly property int meterHeight: 10
    readonly property int meterNameWidth: 44
    readonly property int labelWidth: 128
    readonly property int sliderWidth: 112
    readonly property int valueWidth: 64
    readonly property int choiceWidth: 150
    readonly property int areaButtonWidth: 120
    readonly property int iconSize: 16
    readonly property int spotRowHeight: 15
    readonly property int bandplanHeight: 14
    // Wie ui_fonts.h: Consolas, wenn vorhanden, sonst die feste Schrift des Systems (SgFonts, C++).
    readonly property string monoFamily: SgFonts.mono
}
