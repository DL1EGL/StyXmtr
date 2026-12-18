// The UI colours as roles: dark, light or following the system. Every
// colour in QML comes from here - no fixed values in the controls. The
// waterfall stays dark in both themes, as on every receiver: weak signals
// disappear on a light background.
pragma Singleton
import QtQuick
import QtCore

QtObject {
    id: theme

    // "dunkel" (dark), "hell" (light) or "system"
    property string choice: store.choice
    onChoiceChanged: store.choice = choice

    readonly property bool dark: choice === "hell" ? false
                                 : choice === "dunkel" ? true
                                 : Qt.styleHints.colorScheme !== Qt.ColorScheme.Light

    // The scheme the displays show: the stored choice, or while the page
    // "Farbschemata" edits a scheme its preview (scope_schemes.h).
    readonly property string scopeColors: ScopeSchemes.previewing ? "preview" : store.scopeColors

    readonly property Settings store: Settings {
        category: "ui"
        property string choice: "dunkel"
        // Like LogRunner's display settings: rows for DX spots above the
        // waterfall and height of the waterfall display.
        property int spotRows: 2
        property int scopeHeight: 420
        // Frequency at the mouse pointer over the large band scope (Settings >
        // Darstellung): 0 = off, otherwise the step in Hz a click snaps to and
        // the pointer shows (1, 10, 100, 1000, 10000 or 100000).
        property int pointerStep: 1
        // Instruments (Settings > Darstellung), two independent ticks (since 12 Dec
        // 2026, before one choice off/on/switch, where switching hid the names):
        // the group names RX, TX and Status as headings, and the RX group while
        // receiving, the TX group while transmitting.
        property bool instrumentNames: false
        property bool instrumentSwitch: false
        // Right column: "classic" as before, or "groups" with headers to fold.
        property string sidebarStyle: "classic"
        // All level displays: "fine" boxes ("Segmente"), "continuous" or "band"; inertia "off", "mid", "strong".
        property string meterStyle: "fine"
        property string meterInertia: "off"
        // Spectrum smoothing as in PlutoTRX: off, low, mid (default), high.
        property string smoothing: "mid"
        // Colour scheme of all band scope displays (Bandscope > Colors):
        // "def1" (StyXmtr Def#1, the default since 12 Dec 2026), "def2", "def3",
        // "spectravue" or "user:<name>" (scope_schemes.h).
        property string scopeColors: "def1"
        // Colour map of the large waterfall (Bandscope > Levels): "auto" follows
        // noise and signals, "fixed" spans ref. level and range like the spectrum.
        property string waterfallLevels: "auto"
        // Arrangement of the areas below the waterfall: 1 = all stacked,
        // 2 = displays on top, controls scrolling below.
        property int layout: 1
        // Since 12 Dec 2026 each layout has its own (requested by the author): full
        // screen, Panel-Reihe 2 alone, order of the right column and the modes of the
        // Mode menu. The suffix is the layout; Theme below reads the current one.
        // Start in full screen (without frame and taskbar). Only the start: F11
        // and Esc switch for the running session and do not change it.
        property bool fullScreen1: false
        property bool fullScreen2: false
        // Panel-Reihe 2 like radio buttons: opening one closes the others
        // (off = any number at once).
        property bool panelRow2Exclusive1: false
        property bool panelRow2Exclusive2: false
        // Order of the groups of the right column until 17 Dec 2026, comma-separated
        // keys. Only read for the default of the places below (sidebarPlacesOf).
        property string sidebarOrder1: ""
        property string sidebarOrder2: ""
        // The seven places of the left and the right column (Settings > Darstellung >
        // Bedienspalte, requested by the author, 17 Dec 2026), each layout its own:
        // comma-separated keys, an empty key an empty place. Empty: the default.
        property string sidebarLeft1: ""
        property string sidebarLeft2: ""
        property string sidebarRight1: ""
        property string sidebarRight2: ""
        // The four columns of the area "User-Btn" (Settings > User, requested by the
        // author, 18 Dec 2026), each layout its own: comma-separated keys, an empty
        // key an empty column. Empty: the default.
        property string userColumns1: ""
        property string userColumns2: ""
        // Modes that the Mode menu does not offer, comma-separated. The omitted
        // ones are stored, so that a new mode appears by itself.
        property string hiddenModes1: ""
        property string hiddenModes2: ""
        // Date and time as the group "Clock" (requested by the author, 13 Dec 2026):
        // "utc" or "local" for both layouts. The ticks are from before 17 Dec 2026,
        // when the clock was switched on here; only read for the default places.
        property bool clockShown1: false
        property bool clockShown2: false
        property string clockZone: "utc"
        // How many of the memory receivers MR1 … MR8 the column shows, 1 to 8
        // (Settings > Darstellung, requested by the author, 17 Dec 2026).
        property int memoryReceivers: 8
        // Layout of one memory receiver: "stacked" (MR1 on top, then frequency line,
        // band scope and VFO > MR | speaker | MR > VFO) or "row" (MR1 first in that
        // row of buttons).
        property string memoryRxLayout: "stacked"
    }
    // The current layout; a stored layout 3 (Zoom, removed) counts as 2.
    readonly property int layout: store.layout >= 2 ? 2 : 1
    // Full screen now, each layout its own, for this session only: taken from the
    // start setting once at the start; F11, Esc and Exit change it, the start
    // setting stays as it is. Settings reads its values before onCompleted.
    property bool sessionFullScreen1: false
    property bool sessionFullScreen2: false
    Component.onCompleted: {
        sessionFullScreen1 = store.fullScreen1
        sessionFullScreen2 = store.fullScreen2
    }
    readonly property bool fullScreen: layout === 2 ? sessionFullScreen2 : sessionFullScreen1
    function setFullScreen(on) { this["sessionFullScreen" + layout] = on }
    // The check box "StyXmtr startet mit Vollbild" (Darstellung > Hauptfenster).
    readonly property bool startFullScreen: layout === 2 ? store.fullScreen2 : store.fullScreen1
    function setStartFullScreen(on) { store["fullScreen" + layout] = on }
    readonly property bool panelRow2Exclusive: layout === 2 ? store.panelRow2Exclusive2 : store.panelRow2Exclusive1
    function setPanelRow2Exclusive(on) { store["panelRow2Exclusive" + layout] = on }
    // The places of the two columns (requested by the author, 17 Dec 2026): seven
    // each, in both layouts. Every group may stand in both columns, within one only
    // once; the memory receivers only once in all (they hold the rig's auxiliary
    // receivers). In layout 2 the panel rows stand above the areas, not here.
    readonly property int sidebarPlaceCount: 7
    function sidebarChoicesOf(lay) {
        const keys = ["instruments", "instrumentsRx", "instrumentsTx", "instrumentsStatus",
                      "bandMode", "receive", "vfo", "audio", "transmit"]
        return keys.concat(lay === 2 ? [] : ["panelRow1", "panelRow2"]).concat(["clock", "callsign", "memoryRx"])
    }
    readonly property var sidebarChoices: sidebarChoicesOf(layout)
    // The order of the right column before 17 Dec 2026, the clock only if it was on.
    function oldSidebarOrderOf(lay) {
        const all = ["instruments", "bandMode", "receive", "vfo", "audio", "transmit"]
            .concat(lay === 2 ? [] : ["panelRow1", "panelRow2"]).concat(["clock"])
        const stored = lay === 2 ? store.sidebarOrder2 : store.sidebarOrder1
        const out = []
        for (const key of (stored || "").split(","))
            if (all.indexOf(key) >= 0 && out.indexOf(key) < 0)
                out.push(key)
        for (const key of all)
            if (out.indexOf(key) < 0)
                out.push(key)
        const clock = lay === 2 ? store.clockShown2 : store.clockShown1
        return out.filter(key => key !== "clock" || clock)
    }
    function sevenPlaces(list) {
        const out = list.slice(0, sidebarPlaceCount)
        while (out.length < sidebarPlaceCount)
            out.push("")
        return out
    }
    // Unknown and repeated keys become empty places.
    function parsePlaces(text, choices) {
        const out = []
        for (const key of text.split(",").slice(0, sidebarPlaceCount))
            out.push(choices.indexOf(key) >= 0 && out.indexOf(key) < 0 ? key : "")
        return sevenPlaces(out)
    }
    // Both columns of a layout, {left, right}, seven keys each ("" = empty place).
    // Default: the right column the first seven groups of the old order, the left
    // one the memory receivers and what did not fit.
    function sidebarPlacesOf(lay) {
        const choices = sidebarChoicesOf(lay)
        const old = oldSidebarOrderOf(lay)
        const storedLeft = lay === 2 ? store.sidebarLeft2 : store.sidebarLeft1
        const storedRight = lay === 2 ? store.sidebarRight2 : store.sidebarRight1
        const right = storedRight ? parsePlaces(storedRight, choices) : sevenPlaces(old.slice(0, sidebarPlaceCount))
        const left = storedLeft ? parsePlaces(storedLeft, choices)
                                : sevenPlaces(["memoryRx"].concat(old.slice(sidebarPlaceCount)))
        const twice = right.indexOf("memoryRx")
        if (twice >= 0 && left.indexOf("memoryRx") >= 0)
            right[twice] = ""
        return { left: left, right: right }
    }
    readonly property var sidebarPlaces: sidebarPlacesOf(layout)
    readonly property var sidebarLeft: sidebarPlaces.left
    readonly property var sidebarRight: sidebarPlaces.right
    // The groups shown, top to bottom, without the empty places.
    readonly property var sidebarLeftOrder: sidebarLeft.filter(key => key !== "")
    readonly property var sidebarOrder: sidebarRight.filter(key => key !== "")
    // Puts a group (or "" for none) on a place of a column ("left" or "right"). A group
    // already in that column swaps places with what stood there; the memory
    // receivers leave the other column.
    function setSidebarPlace(side, place, key) {
        if (place < 0 || place >= sidebarPlaceCount || (key !== "" && sidebarChoices.indexOf(key) < 0))
            return
        const places = sidebarPlacesOf(layout)
        const column = (side === "left" ? places.left : places.right).slice()
        const other = (side === "left" ? places.right : places.left).slice()
        if (key !== "") {
            const from = column.indexOf(key)
            if (from >= 0)
                column[from] = column[place]
        }
        column[place] = key
        if (key === "memoryRx") {
            const at = other.indexOf("memoryRx")
            if (at >= 0)
                other[at] = ""
        }
        store["sidebarLeft" + layout] = (side === "left" ? column : other).join(",")
        store["sidebarRight" + layout] = (side === "left" ? other : column).join(",")
    }
    // The area "User-Btn": four columns, each one group of the columns (the same
    // choice), the same group in several columns allowed. Not the memory receivers:
    // they exist only once, in their place.
    readonly property int userColumnCount: 4
    function userChoicesOf(lay) {
        return sidebarChoicesOf(lay).filter(key => key !== "memoryRx")
    }
    readonly property var userChoices: userChoicesOf(layout)
    function userColumnsOf(lay) {
        const stored = lay === 2 ? store.userColumns2 : store.userColumns1
        if (!stored)
            return ["instruments", "vfo", "receive", "transmit"]
        const choices = userChoicesOf(lay)
        const out = stored.split(",").slice(0, userColumnCount).map(key => choices.indexOf(key) >= 0 ? key : "")
        while (out.length < userColumnCount)
            out.push("")
        return out
    }
    readonly property var userColumns: userColumnsOf(layout)
    // Puts a group (or "" for none) into a column of the area; the others stay.
    function setUserColumn(column, key) {
        if (column < 0 || column >= userColumnCount || (key !== "" && userChoices.indexOf(key) < 0))
            return
        const next = userColumnsOf(layout).slice()
        next[column] = key
        store["userColumns" + layout] = next.join(",")
    }
    readonly property var hiddenModes: {
        const stored = layout === 2 ? store.hiddenModes2 : store.hiddenModes1
        return stored === "" ? [] : stored.split(",")
    }
    function setModeShown(mode, shown) {
        const rest = hiddenModes.filter(m => m !== mode)
        if (!shown)
            rest.push(mode)
        store["hiddenModes" + layout] = rest.join(",")
    }
    // Mixing factor per level (PlutoTRX SMOOTHING); 1 = off. Applies to all spectra.
    readonly property real smoothing: ({ off: 1, low: 0.5, mid: 0.3, high: 0.15 })[store.smoothing] || 0.3
    // One height for every control row (CtlSlider, CtlChoice, CtlCheck): this way
    // the entries of a row line up across all columns.
    readonly property int controlRow: 24 // as high as a button and a choice box; spacing 6 in the layout

    // Numbers in the selected language: decimal and thousands separators as in
    // the UI, the same everywhere (German 10.489.800,000; English
    // 10,489,800.000). Translations sets the default locale; through
    // Translations.language all displays recalculate immediately on a language change.
    readonly property var locale: { Translations.language; return Qt.locale() }
    function num(value, decimals) {
        return Number(value).toLocaleString(locale, "f", decimals)
    }

    // The colours of LogRunner (frontend/src/app.css, dark and light): surface,
    // surface-alt, text, text-muted, border, accent, success, warn, danger. What
    // LogRunner does not have (buttons, fields, transmit areas) is mixed from
    // these.
    readonly property color window: dark ? "#1a1a20" : "#ffffff"      // surface
    readonly property color pane: dark ? "#24242c" : "#f4f4f7"        // surface-alt
    readonly property color paneAlt: dark ? "#1f1f26" : "#f9f9fb"
    readonly property color field: dark ? "#24242c" : "#ffffff"       // surface-alt: sets fields apart from the window in dark mode
    readonly property color shadow: dark ? "#121217" : "#d4d4dc"
    readonly property color button: dark ? "#2c2c36" : "#ececf1"
    readonly property color buttonOn: dark ? "#5b8cff" : "#2f6fed"    // accent
    readonly property color border: dark ? "#34343f" : "#dcdce3"      // border
    readonly property color light: dark ? "#3c3c48" : "#ffffff"
    readonly property color text: dark ? "#e8e8f0" : "#1c1c22"        // text
    readonly property color textSoft: dark ? "#bfbfcb" : "#3c3c46"
    readonly property color dim: dark ? "#9696a5" : "#63636f"         // text-muted
    readonly property color placeholder: dark ? "#6e6e7c" : "#9a9aa6"
    readonly property color accent: dark ? "#5b8cff" : "#2f6fed"      // accent
    readonly property color meter: dark ? "#5b8cff" : "#2f6fed"       // accent
    // The large frequency display keeps its gold tone.
    readonly property color frequency: dark ? "#ffc857" : "#9a6a00"
    readonly property color good: dark ? "#3ba55d" : "#2f9653"        // success
    readonly property color warn: dark ? "#c98a1e" : "#a56a10"        // warn
    readonly property color warnStrong: dark ? "#e5484d" : "#d1373c"  // danger
    readonly property color bad: dark ? "#e5484d" : "#d1373c"         // danger
    readonly property color power: dark ? "#c98a1e" : "#a56a10"       // warn
    readonly property color tx: dark ? "#e5484d" : "#d1373c"          // danger
    readonly property color txIdle: dark ? "#3a2428" : "#f8e1e2"
    readonly property color txPane: dark ? "#221a1e" : "#fcf2f2"
    readonly property color popup: dark ? "#24242c" : "#ffffff"
    readonly property color highlight: dark ? "#5b8cff" : "#2f6fed"   // accent
    readonly property color highlightText: "#ffffff"                 // accent-contrast

    // The band scope stays dark in both themes, so whatever stands on it (the
    // instruments while the right column is folded away) keeps the dark values
    // of these roles. design/check_tokens.py compares them with color.theme.
    readonly property var onScope: ({
        pane: "#24242c", border: "#34343f", text: "#e8e8f0", dim: "#9696a5",
        meter: "#5b8cff", good: "#3ba55d", warn: "#c98a1e", bad: "#e5484d"
    })
}
