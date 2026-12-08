// Status dot 10 x 10, round: good (open/locked), warn (opening/
// searching), border (closed/unknown).
import QtQuick

Rectangle {
    property string state: "off" // "good", "warn", "off"
    implicitWidth: 10
    implicitHeight: 10
    radius: 5
    color: state === "good" ? Theme.good : state === "warn" ? Theme.warn : Theme.border
}
