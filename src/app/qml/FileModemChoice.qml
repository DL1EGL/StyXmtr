// A choice of how a file modem sends (column 1 of its panel), with an explanation.
import QtQuick
import QtQuick.Controls
import StyxMTR

CtlChoice {
    id: root
    required property var modem
    required property string key // in modem.txFormat
    property string hint
    labelWidth: 56
    boxWidth: 84
    value: modem.txFormat[key]
    onChosen: v => root.modem.setTxFormat(key, v)
    HoverHandler { id: hover }
    ToolTip.visible: hover.hovered
    ToolTip.delay: 600
    ToolTip.text: root.hint
}
