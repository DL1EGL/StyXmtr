// The station's callsign in the group "Rufzeichen" of a column (requested by the
// author, 17 Dec 2026): the one that is transmitted (Radio.txCallsign: the one
// entered under TRX-Steuerung, otherwise the one of the registration). One line,
// centred, in the font of the button labels at 24 px like the time of the clock
// (ClockDisplay). Without a callsign "–".
import QtQuick
import QtQuick.Controls
import StyxMTR

Label {
    id: root
    property string callsign: ""
    text: callsign !== "" ? callsign.toUpperCase() : "–"
    color: Theme.text
    font.pixelSize: 24
    horizontalAlignment: Text.AlignHCenter
    elide: Text.ElideRight
}
