// Choice lists used in several places: steps and bands as in
// LogRunner's TRX window with a Pluto.
pragma Singleton
import QtQuick

QtObject {
    // The Pluto's tuning steps (LogRunner tuningStep.js).
    readonly property var stepValues: [10, 25, 100, 1000, 5000, 12500, 25000, 50000, 100000, 1000000]

    function stepText(hz) {
        if (hz >= 1000000)
            return Theme.num((hz / 1000000), 0) + " MHz"
        if (hz >= 1000)
            return Theme.num((hz / 1000), hz % 1000 === 0 ? 0 : 1) + " kHz"
        return hz + " Hz"
    }

    function steps() {
        return stepValues.map(hz => [hz, stepText(hz)])
    }

    // The special frequencies StyXmtr starts with (requested by the author, 23 Dec
    // 2026): green tags above the waterfall (Main.qml, spot strip marks). They
    // replace the fixed tags FreeDV, BC and EC. The operator overrides them and adds
    // own ones under Settings > Frequenzlabels (Theme.specialFrequencies). key
    // marks the rows from here; own rows have none. mode, filter and nr are what a
    // click on the tag also sets, "" leaves the setting as it is.
    readonly property var defaultSpecialFrequencies: [
        { key: "wsjtx", shown: true, hz: 10489540000, mode: "USB-D", filter: "", nr: "", flag: "WSJT-X", description: "QO100 FT8, FT4" },
        { key: "freedv", shown: true, hz: 10489640000, mode: "RADE2", filter: "", nr: "", flag: "FreeDV", description: "QO100 RADE1, RADE2" },
        { key: "hamdrm", shown: true, hz: 10489630000, mode: "USB-D", filter: "", nr: "", flag: "HamDRM", description: "QO100 HamDRM" },
        { key: "broadcast", shown: true, hz: 10489855000, mode: "USB", filter: "fil1", nr: "omlsa", flag: "BC", description: "QO100 Broadcast" },
        { key: "emergency", shown: true, hz: 10489860000, mode: "USB", filter: "fil1", nr: "omlsa", flag: "EM", description: "QO100 Emergency" }
    ]

    // The modes in which the rig manages filter, NR and squelch itself.
    readonly property var dataModes: ["USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"]

    // The state of the beacon correction in words (LogRunner: searching/locked/lost).
    function beaconState(lock) {
        switch (lock) {
        case "gelockt": return qsTr("gerastet")
        case "verloren": return qsTr("verloren, gehalten")
        case "suchend": return qsTr("sucht")
        default: return lock || "–"
        }
    }

    // The bands from the rig, plus QO-100 as "13cm/3cm" last, as in LogRunner.
    function bands(band, lastQo100Hz) {
        const out = (band.bands || []).map(b => ({ key: b.key, label: b.key, start_hz: b.start_hz }))
        if (band.qo100 !== false) // outside the receive range of the radio
            out.push({ key: "qo100", label: "13cm/3cm", start_hz: lastQo100Hz })
        return out
    }
}
