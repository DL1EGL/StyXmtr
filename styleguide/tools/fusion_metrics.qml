import QtQuick
import QtQuick.Controls.Fusion
ApplicationWindow {
    visible: false
    Column {
        Button { id: b; text: "VOX" }
        Button { id: bi; text: "Audio"; icon.source: "x.png"; icon.width: 16; icon.height: 16 }
        ToolButton { id: tb; text: "Einstellungen"; font.pixelSize: 12 }
        ComboBox { id: cb; model: ["USB"] }
        TextField { id: tf }
        SpinBox { id: sb }
        CheckBox { id: ch; text: "x" }
        RadioButton { id: rb; text: "x" }
        TabBar { TabButton { id: tab; text: "Darstellung" } }
        Slider { id: sl }
        Slider { id: slv; orientation: Qt.Vertical }
        ScrollBar { id: scr; orientation: Qt.Vertical; size: 0.5; active: true }
        ProgressBar { id: pb }
        Switch { id: sw }
        ToolTip { id: tt; text: "Hinweis" }
        Popup { id: pp }
        Menu { id: mn; MenuItem { id: mi; text: "Pegel" } }
        Dialog { id: dlg }
        Label { id: lb; text: "x" }
        Frame { id: fr }
        GroupBox { id: gb; title: "x" }
    }
    function m(n, o) { return n + ": " + o.implicitWidth + "x" + o.implicitHeight
        + " pad " + [o.leftPadding, o.topPadding, o.rightPadding, o.bottomPadding].join("/")
        + (o.spacing !== undefined ? " spacing " + o.spacing : "")
        + (o.background ? " bg " + o.background.implicitWidth + "x" + o.background.implicitHeight : "")
        + (o.font ? " font " + o.font.family + " " + o.font.pixelSize + "px/" + o.font.pointSize + "pt" : "") }
    Component.onCompleted: {
        const l = [m("Button", b), m("Button+icon", bi), m("ToolButton12", tb), m("ComboBox", cb), m("TextField", tf),
          m("SpinBox", sb), m("CheckBox", ch), "CheckIndicator " + ch.indicator.implicitWidth + "x" + ch.indicator.implicitHeight,
          m("RadioButton", rb), "RadioIndicator " + rb.indicator.implicitWidth + "x" + rb.indicator.implicitHeight,
          m("TabButton", tab), m("Slider", sl), "SliderHandle " + sl.handle.implicitWidth + "x" + sl.handle.implicitHeight,
          "SliderGroove " + sl.background.implicitWidth + "x" + sl.background.implicitHeight,
          m("SliderV", slv), m("ScrollBar", scr), "ScrollBar handle " + scr.contentItem.implicitWidth + "x" + scr.contentItem.implicitHeight,
          m("ProgressBar", pb), m("Switch", sw), m("ToolTip", tt), m("Popup", pp), m("Menu", mn), m("MenuItem", mi),
          m("Dialog", dlg), m("Label", lb), m("Frame", fr), m("GroupBox", gb),
          "ToolTip delay " + tt.delay + " timeout " + tt.timeout, "Qt.styleHints mousePressAndHoldInterval " + Qt.styleHints.mousePressAndHoldInterval]
        for (const s of l) console.log(s)
        Qt.quit()
    }
}
