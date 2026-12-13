// Date and time in the group "Clock" of the right column (requested by the
// author, 13 Dec 2026). Two lines, centred: the date above at the base size,
// the time below at twice that (the date half the height of the time, requested
// by the author, 13 Dec 2026), HH:MM, in UTC or the local time of the computer
// (Settings > Darstellung > Hauptfenster). One line at 24 px would not fit
// into the column. UTC as ISO date with "UTC",
// local time with the date format of the language and the offset, e.g. "UTC+1",
// so no one logs the wrong time. The text changes exactly on the full minute.
import QtQuick
import QtQuick.Controls
import StyxMTR

Column {
    id: root
    // "utc" or "local".
    property string zone: "utc"
    // Tests set a fixed time (a Date); empty = the clock of the computer.
    property var fixedTime: null
    property var now: new Date()
    readonly property var shown: fixedTime ? fixedTime : now

    function pad(n) { return n < 10 ? "0" + n : String(n) }
    function offsetText(d) {
        const minutes = -d.getTimezoneOffset()
        const sign = minutes < 0 ? "-" : "+"
        const abs = Math.abs(minutes)
        const rest = abs % 60
        return "UTC" + (minutes === 0 ? "" : sign + Math.floor(abs / 60) + (rest ? ":" + pad(rest) : ""))
    }
    function dateOf(d) {
        if (zone === "local") {
            let date = Theme.locale.dateFormat(Locale.ShortFormat)
            if (date.indexOf("yyyy") < 0)
                date = date.replace("yy", "yyyy")
            return Qt.formatDate(d, date)
        }
        return d.getUTCFullYear() + "-" + pad(d.getUTCMonth() + 1) + "-" + pad(d.getUTCDate())
    }
    function timeOf(d) {
        if (zone === "local")
            return pad(d.getHours()) + ":" + pad(d.getMinutes()) + "  " + offsetText(d)
        return pad(d.getUTCHours()) + ":" + pad(d.getUTCMinutes()) + "  UTC"
    }
    // Both lines as one text (tests): date, line break, time.
    readonly property string text: dateLabel.text + "\n" + timeLabel.text

    // The font of the button labels (requested by the author, 13 Dec 2026; before
    // Consolas, which looked smaller at the same size), centred in the column.
    Label {
        id: dateLabel
        objectName: "clockDate"
        width: root.width
        text: root.dateOf(root.shown)
        color: Theme.text
        font.pixelSize: 12
        horizontalAlignment: Text.AlignHCenter
    }
    Label {
        id: timeLabel
        objectName: "clockTime"
        width: root.width
        text: root.timeOf(root.shown)
        color: Theme.text
        font.pixelSize: 24
        horizontalAlignment: Text.AlignHCenter
    }

    // Wakes up right after the next full minute, not once a second; sleeps while
    // the clock is hidden or a test set the time.
    function refresh() {
        if (!visible || fixedTime) {
            tick.stop()
            return
        }
        now = new Date()
        tick.interval = 60000 - (now.getSeconds() * 1000 + now.getMilliseconds()) + 20
        tick.restart()
    }
    onVisibleChanged: refresh()
    onFixedTimeChanged: refresh()
    Component.onCompleted: refresh()
    Timer {
        id: tick
        repeat: false
        onTriggered: root.refresh()
    }
}
