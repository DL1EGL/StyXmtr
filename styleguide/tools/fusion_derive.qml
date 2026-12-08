import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Controls.Fusion.impl
import QtQuick.Controls.impl
ApplicationWindow {
    id: w
    visible: false
    property bool dark: Qt.application.arguments.indexOf("light") < 0
    palette.window: dark ? "#1a1a20" : "#ffffff"
    palette.windowText: dark ? "#e8e8f0" : "#1c1c22"
    palette.base: dark ? "#24242c" : "#ffffff"
    palette.alternateBase: dark ? "#24242c" : "#f4f4f7"
    palette.text: dark ? "#e8e8f0" : "#1c1c22"
    palette.button: dark ? "#2c2c36" : "#ececf1"
    palette.buttonText: dark ? "#e8e8f0" : "#1c1c22"
    palette.highlight: dark ? "#5b8cff" : "#2f6fed"
    palette.highlightedText: "#ffffff"
    palette.mid: dark ? "#34343f" : "#dcdce3"
    palette.dark: dark ? "#121217" : "#d4d4dc"
    palette.light: dark ? "#3c3c48" : "#ffffff"
    palette.placeholderText: dark ? "#6e6e7c" : "#9a9aa6"
    function h(c) { return c.toString() }
    Button { id: b }
    Component.onCompleted: {
        const p = b.palette
        const out = {
            theme: dark ? "dark" : "light",
            lightShade: h(Fusion.lightShade), darkShade: h(Fusion.darkShade), topShadow: h(Fusion.topShadow),
            innerContrastLine: h(Fusion.innerContrastLine),
            outline: h(Fusion.outline(p)), highlightedOutline: h(Fusion.highlightedOutline(p)),
            tabFrameColor: h(Fusion.tabFrameColor(p)), grooveColor: h(Fusion.grooveColor(p)),
            btn_normal: h(Fusion.buttonColor(p, false, false, false)),
            btn_hover: h(Fusion.buttonColor(p, false, false, true)),
            btn_down: h(Fusion.buttonColor(p, false, true, false)),
            btn_down_hover: h(Fusion.buttonColor(p, false, true, true)),
            btn_highlighted: h(Fusion.buttonColor(p, true, false, false)),
            btn_highlighted_hover: h(Fusion.buttonColor(p, true, false, true)),
            grad_normal_top: h(Fusion.gradientStart(Fusion.buttonColor(p, false, false, false))),
            grad_normal_bottom: h(Fusion.gradientStop(Fusion.buttonColor(p, false, false, false))),
            grad_hover_top: h(Fusion.gradientStart(Fusion.buttonColor(p, false, false, true))),
            grad_hover_bottom: h(Fusion.gradientStop(Fusion.buttonColor(p, false, false, true))),
            outline_enabled: h(Fusion.buttonOutline(p, false, true)),
            outline_focus: h(Fusion.buttonOutline(p, true, true)),
            outline_disabled: h(Fusion.buttonOutline(p, false, false)),
            disabled_buttonText: h(p.disabled.buttonText), disabled_text: h(p.disabled.text),
            disabled_button: h(p.disabled.button), disabled_windowText: h(p.disabled.windowText),
            inactive_highlight: h(p.inactive.highlight), disabled_highlight: h(p.disabled.highlight),
            groove_top: h(Qt.darker(Fusion.grooveColor(p), 1.1)), groove_bottom: h(Qt.lighter(Fusion.grooveColor(p), 1.1)),
            groove_fill_top: h(Fusion.highlight(p)), groove_fill_bottom: h(Qt.lighter(Fusion.highlight(p), 1.2)),
            groove_fill_border: h(Qt.darker(Fusion.highlightedOutline(p), 1.1)),
            handle_top: h(Fusion.gradientStart(Fusion.buttonColor(p, false, false, false))),
            handle_bottom: h(Fusion.gradientStop(Fusion.buttonColor(p, false, false, false))),
            handle_hover_top: h(Fusion.gradientStart(Fusion.buttonColor(p, false, false, true))),
            handle_pressed_top: h(Fusion.gradientStart(Fusion.buttonColor(p, false, true, true))),
            handle_pressed_bottom: h(Fusion.gradientStop(Fusion.buttonColor(p, false, true, true))),
            handle_focus_top: h(Fusion.gradientStart(Fusion.buttonColor(p, true, false, false))),
            handle_focus_bottom: h(Fusion.gradientStop(Fusion.buttonColor(p, true, false, false))),
            btn_down_fill: h(Fusion.buttonColor(p, false, true, false)),
            btn_checked_highlighted_fill: h(Fusion.buttonColor(p, true, true, false)),
            btn_highlighted_top: h(Fusion.gradientStart(Fusion.buttonColor(p, true, false, false))),
            btn_highlighted_bottom: h(Fusion.gradientStop(Fusion.buttonColor(p, true, false, false))),
            check_fill: h(Qt.lighter(p.base, 1.6)), check_pressed: h(Fusion.mergedColors(p.base, p.windowText, 85)),
            check_border: h(Qt.lighter(Fusion.outline(p), 1.1)), checkmark: h(Qt.darker(p.text, 1.2)),
            radio_fill: h(Qt.lighter(p.base, 1.75)), radio_border: h(Qt.darker(p.window, 1.5)),
            tab_checked_top: h(Qt.lighter(Fusion.tabFrameColor(p), 1.04)), tab_checked_bottom: h(Fusion.tabFrameColor(p)),
            tab_top: h(Qt.darker(Fusion.tabFrameColor(p), 1.08)), tab_bottom: h(Qt.darker(Fusion.tabFrameColor(p), 1.16)),
            tab_border: h(Qt.lighter(Fusion.outline(p), 1.1)),
            toolTipBase: h(p.toolTipBase), toolTipText: h(p.toolTipText), shadow: h(p.shadow),
            scroll_handle: h(p.mid), scroll_handle_pressed: h(p.dark),
            focus_inner: h(Color.transparent(Fusion.highlightedOutline(p), 40/255)),
            menu_bg: h(p.base), menu_border: h(Fusion.outline(p)), menuitem_hover: h(Fusion.highlight(p)),
            popup_default_bg: h(p.window), popup_default_border: h(p.mid),
            font_family: b.font.family, font_pointSize: b.font.pointSize, font_pixelSize: b.font.pixelSize
        }
        console.log(JSON.stringify(out))
        Qt.quit()
    }
}
