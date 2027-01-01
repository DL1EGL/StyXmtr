// The "Instruments" column as in LogRunner's "Gerät bedienen" (operate device);
// in StyXmtr to the right of the main waterfall.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: root
    objectName: root.namePrefix + "instruments"
    required property var radio
    readonly property var tx: radio.transmit
    readonly property var bc: radio.beacon || ({})
    readonly property var health: (radio.status || ({})).health || ({})
    readonly property var m: tx ? tx.meter : ({})
    spacing: 4
    // In the spectrum while the right column is folded away (requested by the author,
    // 13 Dec 2026): always switching (RX while receiving, TX while transmitting), without
    // the Status group. namePrefix keeps the object names apart from the column's.
    property bool overlay: false
    // Colour roles: on the band scope always the dark ones (Theme.onScope).
    readonly property var roles: overlay ? Theme.onScope : Theme
    property string namePrefix: ""
    // Which part a place of a column shows (requested by the author, 17 Dec 2026):
    // "all", or only "rx", "tx" or "status". RX or TX alone are always visible and
    // do not switch.
    property string part: "all"
    readonly property bool showRx: part === "all" || part === "rx"
    // A receiver has no TX group, and nothing to switch with (DESIGN.md 4.11).
    readonly property bool showTx: (part === "all" || part === "tx") && !radio.receiveOnly
    readonly property bool showStatus: !overlay && (part === "all" || part === "status")
                                       && !radio.activeRadio.web // no beacon and no device of one's own there
    // Settings > Darstellung: group names as headings, and switching RX/TX (the RX
    // group while receiving, the TX group while transmitting). Both apply together:
    // when switching, the shown group keeps its name (requested by the author, 12 Dec 2026).
    readonly property bool names: Theme.store.instrumentNames
    readonly property bool switching: overlay || Theme.store.instrumentSwitch
    property bool keyed: tx ? tx.onAir : false
    // VU meters: MIC for microphone or TX audio, AF for the receive audio.
    // 0 dB corresponds to -18 dBFS (reference level per EBU R68); 15
    // segments of 3 dB from -27 to +18 dB: green up to 0 dB, then yellow, the
    // top two (above +12 dB, i.e. above -6 dBFS) red.
    readonly property real vuRefDbfs: -18
    function vuOf(dbfs) { return dbfs - vuRefDbfs }
    function vuFraction(dbfs) { return dbfs <= -100 ? -1 : Math.max(0, Math.min(1, (vuOf(dbfs) + 27) / 45)) }
    function vuText(dbfs) {
        if (dbfs <= -100)
            return "–"
        const v = Math.round(vuOf(dbfs))
        return (v > 0 ? "+" : v < 0 ? "−" : "") + Math.abs(v)
    }
    function vuColor(index) {
        const edge = -27 + (index + 1) * 3
        return edge <= 0 ? root.roles.good : edge <= 12 ? root.roles.warn : root.roles.bad
    }

    // RX: AF, Pegel, S, S/N - TX: ALC, MIC, PO, PTT (only with the PTT timer on) -
    // Status: Bake, FPGA, RF. When switching RX and TX share one place, as high as
    // the taller of the two, so nothing below jumps when the PTT switches.
    component GroupName: Label {
        color: root.roles.dim
        font.bold: true
        // In the spectrum the box has its own 6 px padding: without the extra 4 px
        // the name sits 6 px below the edge like the rows left, right and below.
        topPadding: root.overlay ? 0 : 4
    }
    Item {
        objectName: root.namePrefix + "rxTxGroups"
        Layout.fillWidth: true
        visible: root.showRx || root.showTx
        readonly property bool switching: root.switching && root.showRx && root.showTx
        implicitHeight: switching ? Math.max(rxGroup.implicitHeight, txGroup.implicitHeight)
                      : !root.showTx ? rxGroup.implicitHeight
                      : !root.showRx ? txGroup.implicitHeight
                      : rxGroup.implicitHeight + root.spacing + txGroup.implicitHeight
        ColumnLayout {
            id: rxGroup
            objectName: root.namePrefix + "rxGroup"
            visible: root.showRx
            width: parent.width
            spacing: root.spacing
            // Hidden by opacity, not visible: the layout keeps its height.
            opacity: !parent.switching || !root.keyed ? 1 : 0
            enabled: opacity > 0
            GroupName { objectName: root.namePrefix + "groupNameRx"; visible: root.names; text: "RX" }
        Meter {
            roles: root.roles
            objectName: root.namePrefix + "afMeter"
            label: "AF"
            readonly property real dbfs: root.radio.afLevelDbfs
            fraction: root.vuFraction(dbfs)
            valueText: root.vuText(dbfs)
            colorAt: root.vuColor
            segments: 15
            unit: "dB"
            tip: qsTr("RX-Pegel (0 dB = −18 dBFS)")
        }
        // Receive level in the channel filter before the AGC (RxChain::levelDbfs), as a bar
        // from -120 to 0 dBFS.
        Meter {
            roles: root.roles
            objectName: root.namePrefix + "meterText"
            label: qsTr("Pegel")
            fraction: root.radio.levelDbfs > -299 ? Math.max(0, Math.min(1, (root.radio.levelDbfs + 120) / 120)) : -1
            valueText: root.radio.levelDbfs > -299 ? Theme.num(root.radio.levelDbfs, 1) : "–"
            unit: "dBFS"
            tip: qsTr("Pegel im Kanalfilter, vor AGC")
        }
        // S-meter as in LogRunner: one segment per S unit, above that one per 10 dB
        // up to S9+60, 15 in total; the six above S9 red as on the front panel.
        Meter {
            roles: root.roles
            objectName: root.namePrefix + "sMeter"
            label: "S"
            readonly property var sm: root.radio.sMeter || ({})
            segments: 15
            colorAt: index => index >= 9 ? root.roles.bad : root.roles.meter
            fraction: sm.s === undefined ? -1 : Math.min(1, (sm.s + (sm.plus_db || 0) / 10) / 15)
            valueText: sm.s === undefined ? "–" : (sm.plus_db > 0 ? "9+" + sm.plus_db : String(Math.round(sm.s)))
        }
        Meter {
            roles: root.roles
            label: "S/N"
            fraction: isNaN(root.radio.snrDb) ? -1 : Math.max(0, Math.min(1, root.radio.snrDb / 40))
            valueText: isNaN(root.radio.snrDb) ? "–" : Theme.num(root.radio.snrDb, 1)
            unit: "dB"
        }
        }
        ColumnLayout {
            id: txGroup
            objectName: root.namePrefix + "txGroup"
            visible: root.showTx
            width: parent.width
            y: parent.switching || !root.showRx ? 0 : rxGroup.implicitHeight + root.spacing
            spacing: root.spacing
            opacity: !parent.switching || root.keyed ? 1 : 0
            enabled: opacity > 0
            GroupName { objectName: root.namePrefix + "groupNameTx"; visible: root.names; text: "TX" }
        Meter {
            roles: root.roles
            label: "ALC"
            readonly property var m: root.m
            fraction: m.alc_db === undefined ? -1 : Math.max(0, Math.min(1, m.alc_db / 10))
            valueText: m.alc_db === undefined ? "–" : Theme.num(m.alc_db, 1)
            unit: "dB"
        }
        Meter {
            roles: root.roles
            objectName: root.namePrefix + "micMeter"
            label: "MIC"
            readonly property real dbfs: root.tx ? root.tx.micLevelDbfs : -120
            fraction: root.vuFraction(dbfs)
            valueText: root.vuText(dbfs)
            colorAt: root.vuColor
            segments: 15
            unit: "dB"
            tip: qsTr("TX-Pegel (0 dB = −18 dBFS)")
        }
        // PO in dBm instead of percent: peak power at the Pluto output = set power
        // (it applies at full drive) + 20*log10(peak after the limiter). The bar
        // covers the same range as the power control (power_min_dbm to
        // power_max_dbm).
        Meter {
            roles: root.roles
            objectName: root.namePrefix + "poMeter"
            label: "PO"
            // Not readonly: tst_app feeds measured values in here (as with Tune-PWR).
            property var m: root.m
            readonly property bool known: m.peak !== undefined && m.power_dbm !== undefined && m.peak > 0
            readonly property real dbm: known ? m.power_dbm + 20 * Math.log10(m.peak) : NaN
            readonly property real low: m.power_min_dbm !== undefined ? m.power_min_dbm : -40
            readonly property real high: m.power_max_dbm !== undefined ? m.power_max_dbm : 0
            fraction: m.peak === undefined ? -1
                      : (!known || high <= low ? 0 : Math.max(0, Math.min(1, (dbm - low) / (high - low))))
            valueText: known ? Theme.num(dbm, 1) : "–"
            unit: "dBm"
            tip: qsTr("PEP am Pluto-Ausgang")
        }
        // PTT timer: the time left of this transmission, only when the timer is on.
        // Full while receiving; green from 50 % left, yellow below, red in the last 5 %.
        Meter {
            roles: root.roles
            id: pttMeter
            objectName: root.namePrefix + "pttMeter"
            label: "PTT"
            visible: limitS > 0
            readonly property int limitS: root.radio.pttMaxMinutes * 60
            readonly property bool keyed: root.tx ? root.tx.ptt : false
            property double keyedAt: 0
            property int leftS: limitS
            function update() {
                leftS = keyed ? Math.max(0, Math.ceil(limitS - (Date.now() - keyedAt) / 1000)) : limitS
            }
            onKeyedChanged: { keyedAt = keyed ? Date.now() : 0; update() }
            onLimitSChanged: update()
            Timer { interval: 250; repeat: true; running: pttMeter.keyed; onTriggered: pttMeter.update() }
            segments: 20
            peakHold: false
            inertia: false
            colorAt: index => index < 1 ? root.roles.bad : index < 10 ? root.roles.warn : root.roles.good
            fraction: limitS > 0 ? leftS / limitS : -1
            valueText: Math.floor(leftS / 60) + ":" + String(leftS % 60).padStart(2, "0")
            unit: "min"
            tip: qsTr("PTT-Restzeit")
        }
        }
    }
    GroupName { objectName: root.namePrefix + "groupNameStatus"; visible: root.names && root.showStatus; text: qsTr("Status") }
    RowLayout {
        objectName: root.namePrefix + "beaconRow"
        visible: root.showStatus
        spacing: 6
        Label { text: qsTr("Bake"); color: root.roles.dim; Layout.preferredWidth: 44 }
        Rectangle {
            implicitWidth: 10; implicitHeight: 10; radius: 5
            color: root.bc.correction === false ? root.roles.dim
                 : root.bc.locked ? root.roles.good : root.bc.lock === undefined ? root.roles.border : root.roles.warn
        }
        Label {
            color: root.roles.text
            text: root.bc.lock === undefined ? "–"
                : root.bc.correction === false ? qsTr("Korrektur deaktiviert") : Choices.beaconState(root.bc.lock)
        }
    }
    Meter {
        roles: root.roles
        objectName: root.namePrefix + "fpgaMeter"
        label: "FPGA"
        visible: root.showStatus
        inertia: false
        fraction: root.health.fpga_temp_c === undefined ? -1 : Math.max(0, Math.min(1, root.health.fpga_temp_c / 100))
        valueText: root.health.fpga_temp_c === undefined ? "–" : Theme.num(root.health.fpga_temp_c, 1)
        unit: "°C"
    }
    Meter {
        roles: root.roles
        objectName: root.namePrefix + "rfTempMeter"
        label: "RF"
        visible: root.showStatus
        inertia: false
        fraction: root.health.rf_temp_c === undefined ? -1 : Math.max(0, Math.min(1, root.health.rf_temp_c / 100))
        valueText: root.health.rf_temp_c === undefined ? "–" : Theme.num(root.health.rf_temp_c, 1)
        unit: "°C"
    }
}
