// The S-meter plot as in LogRunner, rearranged: period and unit on the left
// (S, dBm, dBuV like the large waterfall), the history with the level scale in
// the plot in the middle, maximum, mean and minimum of the period on the right.
// One value per second, for one hour. The level is stored relative to the
// beacon (S9 = 0 dB); without a locked beacon there is no value. The unit
// Beacon S/N shows the S/N of the beacon detection instead of the level, for
// aligning the dish; for that the beacon does not need to be locked.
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
    readonly property bool beaconSnr: store.unit === "beacon_snr"
    function sample() {
        return beaconSnr ? beaconSnrDb(radio.beacon) : overS9(radio.sMeter)
    }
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
        if (!beaconSnr)
            return qsTr("S-Meter, letzte %1 min").arg(minutes)
        const name = beaconName(b ? b.beacon_key : "")
        return name ? qsTr("Baken-S/N (%1), letzte %2 min").arg(name).arg(minutes)
                    : qsTr("Baken-S/N, letzte %1 min").arg(minutes)
    }
    function valueText(d, unit) {
        if (!isFinite(d))
            return "–"
        if (unit === "beacon_snr")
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
        const unit = store.unit
        if (unit === "beacon_snr") {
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
    // Maximum, mean and minimum in the selected period (in dB above S9).
    readonly property var stats: {
        const from = Date.now() - store.minutes * 60000
        const values = samples.filter(s => s.t >= from && isFinite(s.v)).map(s => s.v)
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
            const v = root.sample()
            const now = Date.now()
            const keep = root.samples.filter(s => s.t >= now - 3600000)
            keep.push({ t: now, v: v })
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
                options: [["s", "S"], ["dbm", "dBm"], ["dbuv", "dBµV"], ["beacon_snr", "Beacon S/N"]]
                value: store.unit
                onChosen: v => {
                    // Level and S/N do not share an axis: start over when switching.
                    if ((v === "beacon_snr") !== root.beaconSnr)
                        root.samples = []
                    store.unit = v
                }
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
                samples: root.samples
                minutes: store.minutes
                scopeStyle: true
                spectrumStyle: true // colours like the band scope's spectrum in the chosen scheme
                // Small steps matter when aligning: finer than for the level.
                snapDb: root.beaconSnr ? 3 : 6
                minSpan: root.beaconSnr ? 12 : 24
                // Redraw when the unit changes: the function depends on it.
                ticks: store.unit, (lo, hi) => root.scale(lo, hi)
                label: v => root.valueText(v, store.unit)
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
                text: root.valueText(root.sample(), store.unit)
            }
            Label { text: qsTr("Höchstwert"); color: Theme.dim }
            Label { objectName: "smeterMax"; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 80; text: root.valueText(root.stats.max, store.unit) }
            Label { text: qsTr("Mittelwert"); color: Theme.dim }
            Label { objectName: "smeterMean"; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 80; text: root.valueText(root.stats.mean, store.unit) }
            Label { text: qsTr("Tiefstwert"); color: Theme.dim }
            Label { objectName: "smeterMin"; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 80; text: root.valueText(root.stats.min, store.unit) }
        }
    }
}
