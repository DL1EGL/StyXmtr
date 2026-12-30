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

    // The band plan of the QO-100 narrowband transponder as in LogRunner's
    // bandplan_regions.py: [lower Hz, upper Hz, kind, short name].
    readonly property var qo100Plan: [
        [10489500000, 10489505000, "beacon", ""],
        [10489505000, 10489540000, "cw", "CW"],
        [10489540000, 10489580000, "digital", "DIGI NB"],
        [10489580000, 10489650000, "digital", "DIGI"],
        [10489650000, 10489745000, "phone", "SSB"],
        [10489745000, 10489755000, "beacon", ""],
        [10489755000, 10489850000, "phone", "SSB"],
        [10489850000, 10489990000, "phone", "MIX"],
        [10489990000, 10490000000, "beacon", ""]
    ]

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

    // The direct bands according to the DARC band plans (IARU Region 1), as simple
    // as the QO-100 plan (without calling frequencies).
    // Sources: 2 m as of 08/2017, 70 cm 08/2017, 23 cm 11/2011, 13 cm 06/2015.
    // Kinds as for QO-100, plus fm (FM, DV, repeaters), sat and other (ATV, all modes).
    readonly property var bandPlans: ({
        "2m": [
            [144000000, 144110000, "cw", "CW"],
            [144110000, 144180000, "digital", "MGM"],
            [144180000, 144400000, "phone", "SSB"],
            [144400000, 144490000, "beacon", "BAKEN"],
            [144490000, 144500000, "beacon", ""],
            [144500000, 144794000, "phone", "MIX"],
            [144794000, 144969000, "digital", "DIGI"],
            [144969000, 145194000, "fm", "RELAIS EIN"],
            [145194000, 145206000, "sat", ""],
            [145206000, 145569000, "fm", "FM"],
            [145569000, 145794000, "fm", "RELAIS AUS"],
            [145794000, 146000000, "sat", "SAT"]
        ],
        "70cm": [
            [430000000, 432000000, "fm", "FM/DV"],
            [432000000, 432100000, "cw", "CW"],
            [432100000, 432400000, "phone", "SSB"],
            [432400000, 432490000, "beacon", "BAKEN"],
            [432490000, 432500000, "beacon", ""],
            [432500000, 433000000, "phone", "MIX"],
            [433000000, 434000000, "fm", "FM"],
            [434000000, 435000000, "other", "DATV/DIGI"],
            [435000000, 438000000, "sat", "SAT"],
            [438000000, 440000000, "fm", "RELAIS AUS"]
        ],
        "23cm": [
            [1240000000, 1243250000, "digital", "LINK/DV"],
            [1243250000, 1260000000, "other", "ATV"],
            [1260000000, 1270000000, "sat", "SAT"],
            [1270000000, 1272000000, "fm", "RELAIS EIN"],
            [1272000000, 1296000000, "other", "ATV/ALLE"],
            [1296000000, 1296150000, "cw", "CW/EME"],
            [1296150000, 1296800000, "phone", "SSB"],
            [1296800000, 1296994000, "beacon", "BAKEN"],
            [1296994000, 1298000000, "fm", "FM"],
            [1298000000, 1300000000, "fm", "RELAIS AUS"]
        ],
        "13cm": [
            [2320000000, 2320150000, "cw", "CW"],
            [2320150000, 2320800000, "phone", "SSB"],
            [2320800000, 2321000000, "beacon", "BAKEN"],
            [2321000000, 2322000000, "fm", "FM/DV"],
            [2322000000, 2400000000, "other", "ALLE"],
            [2400000000, 2450000000, "sat", "SAT (QO-100 auf)"]
        ]
    })

    // The plan for the band (key from radio.band), empty if there is no plan.
    function planFor(bandKey) {
        if (bandKey === "qo100")
            return qo100Plan
        return bandPlans[bandKey] || []
    }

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
