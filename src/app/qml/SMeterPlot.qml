// The S-meter plot as in LogRunner, rearranged: period and unit on the left
// (S, dBm, dBuV like the large waterfall), the history with the level scale in
// the plot in the middle, maximum, mean and minimum of the period on the right.
// One set of values per second, for one hour: the level relative to the beacon
// (S9 = 0 dB; without a locked beacon no value), the S/N at the VFO (as the S/N
// meter, radio.snrDb) and the S/N of the beacon detection (for aligning the dish;
// for that the beacon does not need to be locked). The unit picks the one shown,
// so switching keeps the history (since 19 Dec 2026, requested by the author;
// before, switching between level and Beacon S/N started over). „Glätten“ shows
// a trailing moving average; the values on the right stay unsmoothed.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

ColumnLayout {
    id: root
    objectName: "smeterPanel"
    required property var radio
    property var samples: []
    spacing: 4

    Settings {
        id: store
        category: "ui/smeter"
        property int minutes: 5
        property string unit: "s"
        property bool smooth: false
    }

    // As in WaterfallItem (scopeScale.js): S9 = -93 dBm above 30 MHz, dBuV into 50 ohms.
    readonly property real s9Dbm: -93
    readonly property real dbmToDbuv: 107

    // The level above S9 in dB, NaN without a value.
    function overS9(m) {
        if (!m || m.db_vs_beacon === undefined || m.db_vs_beacon === null)
            return NaN
        return Number(m.db_vs_beacon)
    }
    // The S/N of the beacon detection in dB, NaN without a value (before the coarse
    // search, on a band without a beacon).
    function beaconSnrDb(b) {
        if (!b || b.snr_db === undefined || b.snr_db === null)
            return NaN
        return Number(b.snr_db)
    }
    // A Web-SDR evaluates no beacon: the unit is missing then, the choice stays stored.
    readonly property bool web: !!radio.activeRadio.web
    readonly property string unit: web && store.unit === "beacon_snr" ? "s" : store.unit
    readonly property bool beaconSnr: unit === "beacon_snr"
    // S/N at the VFO or of the beacon: dB with a finer scale than the level.
    readonly property bool snrUnit: beaconSnr || unit === "snr"
    // The field of a sample shown in the unit.
    readonly property string field: beaconSnr ? "beacon" : unit === "snr" ? "snr" : "level"
    function vfoSnrDb() {
        const v = Number(radio.snrDb)
        return isFinite(v) ? v : NaN
    }
    function sample() {
        return field === "beacon" ? beaconSnrDb(radio.beacon) : field === "snr" ? vfoSnrDb() : overS9(radio.sMeter)
    }
    // The samples of the unit shown, {t, v}.
    readonly property var raw: {
        const key = field
        return samples.map(s => ({ t: s.t, v: s[key] === undefined ? NaN : s[key] }))
    }
    // Window of the moving average: grows with the period, so that the trace looks
    // about equally calm (1 min 5 s, 5 min 10 s, 15 min 30 s, 60 min 60 s).
    readonly property int smoothSeconds: ({ 1: 5, 5: 10, 15: 30, 60: 60 })[store.minutes] || 10
    // Trailing moving average: the mean of the values of the last span ms up to
    // and including each sample; seconds without a value are left out, a window
    // without any value stays a gap.
    function smoothed(list, span) {
        const out = []
        let sum = 0
        let count = 0
        let first = 0
        for (let i = 0; i < list.length; ++i) {
            if (isFinite(list[i].v)) {
                sum += list[i].v
                count += 1
            }
            while (list[first].t <= list[i].t - span) {
                if (isFinite(list[first].v)) {
                    sum -= list[first].v
                    count -= 1
                }
                first += 1
            }
            out.push({ t: list[i].t, v: count > 0 ? sum / count : NaN })
        }
        return out
    }
    readonly property var shown: store.smooth ? smoothed(raw, smoothSeconds * 1000) : raw
    function beaconName(key) {
        if (key === "lower")
            return qsTr("Untere Bake")
        if (key === "upper")
            return qsTr("Obere Bake")
        if (key === "multimedia")
            return qsTr("Multimedia-Bake")
        if (key === "middle")
            return qsTr("Mittlere Bake")
        return ""
    }
    function title(b, minutes) {
        if (unit === "snr")
            return qsTr("S/N, letzte %1 min").arg(minutes)
        if (!beaconSnr)
            return qsTr("S-Meter, letzte %1 min").arg(minutes)
        const name = beaconName(b ? b.beacon_key : "")
        return name ? qsTr("Baken-S/N (%1), letzte %2 min").arg(name).arg(minutes)
                    : qsTr("Baken-S/N, letzte %1 min").arg(minutes)
    }
    function valueText(d, unit) {
        if (!isFinite(d))
            return "–"
        if (unit === "beacon_snr" || unit === "snr")
            return Theme.num(d, 1) + " dB"
        if (unit === "dbm")
            return Math.round(s9Dbm + d) + " dBm"
        if (unit === "dbuv")
            return Math.round(s9Dbm + d + dbmToDbuv) + " dBµV"
        if (d >= 0.5)
            return "S9+" + Math.round(d)
        return "S" + Math.max(0, Math.min(9, Math.round(9 + d / 6)))
    }
    // The scale lines as in the large waterfall (absoluteLines).
    function scale(lo, hi) {
        const out = []
        const unit = root.unit
        if (unit === "beacon_snr" || unit === "snr") {
            for (let value = Math.ceil(lo / 5) * 5; value <= hi; value += 5)
                out.push({ v: value, text: String(value), anchor: false })
            return out
        }
        if (unit === "s") {
            out.push({ v: 0, text: "S9", anchor: true })
            for (let s = 8; s >= 1; --s)
                out.push({ v: (s - 9) * 6, text: "S" + s, anchor: false })
            for (let plus = 10; plus <= 60; plus += 10)
                out.push({ v: plus, text: "+" + plus, anchor: false })
            return out
        }
        const offset = unit === "dbuv" ? s9Dbm + dbmToDbuv : s9Dbm
        for (let value = Math.ceil((lo + offset) / 10) * 10; value <= hi + offset; value += 10)
            out.push({ v: value - offset, text: String(value), anchor: false })
        out.push({ v: 0, text: String(Math.round(offset)), anchor: true })
        return out
    }
    // Maximum, mean and minimum in the selected period, unsmoothed.
    readonly property var stats: {
        const from = Date.now() - store.minutes * 60000
        const values = raw.filter(s => s.t >= from && isFinite(s.v)).map(s => s.v)
        if (values.length === 0)
            return { max: NaN, mean: NaN, min: NaN }
        return {
            max: Math.max(...values),
            mean: values.reduce((a, b) => a + b, 0) / values.length,
            min: Math.min(...values)
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.radio.connected
        onTriggered: {
            const now = Date.now()
            const keep = root.samples.filter(s => s.t >= now - 3600000)
            keep.push({ t: now, level: root.overS9(root.radio.sMeter), snr: root.vfoSnrDb(),
                        beacon: root.beaconSnrDb(root.radio.beacon) })
            root.samples = keep
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true // in layout 2 as high as the other displays
        spacing: 12

        // Left: period, below it the unit - top-aligned with the plot, not with
        // its heading.
        ColumnLayout {
            objectName: "smeterChoices"
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: smeterTitle.implicitHeight + 3
            Layout.fillWidth: false
            spacing: 6
            CtlChoice {
                objectName: "smeterMinutes"
                label: qsTr("Zeitraum")
                labelWidth: 70
                boxWidth: 100
                options: [[1, "1 min"], [5, "5 min"], [15, "15 min"], [60, "60 min"]]
                value: store.minutes
                onChosen: v => store.minutes = v
            }
            CtlChoice {
                objectName: "smeterUnit"
                label: qsTr("Einheit")
                labelWidth: 70
                boxWidth: 100
                options: [["s", "S"], ["dbm", "dBm"], ["dbuv", "dBµV"], ["snr", "S/N"], ["beacon_snr", "Beacon S/N"]]
                         .filter(o => !root.web || o[0] !== "beacon_snr")
                value: root.unit
                onChosen: v => store.unit = v
            }
            CtlCheck {
                objectName: "smeterSmooth"
                label: qsTr("Glätten")
                labelWidth: 70
                value: store.smooth
                onToggled: on => store.smooth = on
            }
        }

        // In the middle: the heading at the left edge of the plot, as with Detail
        // VFO and AF, below it the plot.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignTop
            spacing: 3
            Label {
                id: smeterTitle
                objectName: "smeterTitle"
                text: root.title(root.radio.beacon, store.minutes)
                color: Theme.dim
            }
            LinePlot {
                objectName: "smeterPlot"
                Layout.fillWidth: true
                // Plot area 25 % taller than the factory default: 102 -> 128 px, plus 18 px time axis.
                implicitHeight: 146
                Layout.fillHeight: true
                samples: root.shown
                minutes: store.minutes
                scopeStyle: true
                spectrumStyle: true // colours like the band scope's spectrum in the chosen scheme
                // Small steps matter when aligning: finer than for the level.
                snapDb: root.snrUnit ? 3 : 6
                minSpan: root.snrUnit ? 12 : 24
                // Redraw when the unit changes: the function depends on it.
                ticks: root.unit, (lo, hi) => root.scale(lo, hi)
                label: v => root.valueText(v, root.unit)
            }
        }

        // Right: the current value as the top row, below it maximum, mean and
        // minimum of the period.
        GridLayout {
            objectName: "smeterStats"
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: smeterTitle.implicitHeight + 3
            Layout.fillWidth: false
            columns: 2
            columnSpacing: 10
            rowSpacing: 4
            Label { text: qsTr("Aktuell"); color: Theme.dim }
            Label {
                objectName: "smeterNow"
                color: Theme.text
                font.family: Fonts.mono
                font.bold: true
                Layout.preferredWidth: 80
                text: root.valueText(root.sample(), root.unit)
            }
            Label { text: qsTr("Höchstwert"); color: Theme.dim }
            Label { objectName: "smeterMax"; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 80; text: root.valueText(root.stats.max, root.unit) }
            Label { text: qsTr("Mittelwert"); color: Theme.dim }
            Label { objectName: "smeterMean"; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 80; text: root.valueText(root.stats.mean, root.unit) }
            Label { text: qsTr("Tiefstwert"); color: Theme.dim }
            Label { objectName: "smeterMin"; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 80; text: root.valueText(root.stats.min, root.unit) }
        }
    }
}
