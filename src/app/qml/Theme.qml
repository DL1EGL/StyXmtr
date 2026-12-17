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
        // Order of the groups of the right column, comma-separated keys. Empty or
        // incomplete: the rest in the default order (sidebarOrder below).
        property string sidebarOrder1: ""
        property string sidebarOrder2: ""
        // Modes that the Mode menu does not offer, comma-separated. The omitted
        // ones are stored, so that a new mode appears by itself.
        property string hiddenModes1: ""
        property string hiddenModes2: ""
        // Date and time as the group "Clock" in the right column (Settings >
        // Darstellung > Hauptfenster, requested by the author, 13 Dec 2026): on or
        // off per layout, off by default; "utc" or "local" for both layouts.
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
    // Clock in the right column, the tick each layout its own.
    readonly property bool clockShown: layout === 2 ? store.clockShown2 : store.clockShown1
    function setClockShown(on) { store["clockShown" + layout] = on }
    // The groups of the right column in the default order: in layout 1 the buttons of
    // the two panel rows as two more, in layout 2 they stand above the areas. The
    // clock always last; it is a group of the order only while it is shown.
    function allSidebarKeysOf(lay) {
        const keys = ["instruments", "bandMode", "receive", "vfo", "audio", "transmit"]
        return (lay === 2 ? keys : keys.concat(["panelRow1", "panelRow2"])).concat(["clock"])
    }
    function sidebarKeysOf(lay, clock) {
        return allSidebarKeysOf(lay).filter(key => key !== "clock" || clock)
    }
    readonly property var sidebarGroupKeys: sidebarKeysOf(layout, clockShown)
    // The stored order over all groups, the hidden clock included: unknown and
    // repeated keys dropped, missing ones appended in the default order.
    readonly property var sidebarFullOrder: {
        const stored = layout === 2 ? store.sidebarOrder2 : store.sidebarOrder1
        const all = allSidebarKeysOf(layout)
        const out = []
        for (const key of (stored || "").split(","))
            if (all.indexOf(key) >= 0 && out.indexOf(key) < 0)
                out.push(key)
        for (const key of all)
            if (out.indexOf(key) < 0)
                out.push(key)
        return out
    }
    // The order of the groups shown.
    readonly property var sidebarOrder: sidebarFullOrder.filter(key => sidebarGroupKeys.indexOf(key) >= 0)
    // Gives a group the position (0 to 5, in layout 1 to 7, one more with the clock).
    // Every number exists once: the group that had it takes the old position of this
    // one. A hidden clock keeps its place among the others, so it comes back there.
    function setSidebarPosition(key, position) {
        const order = sidebarOrder.slice()
        const from = order.indexOf(key)
        if (from < 0 || position < 0 || position >= order.length || from === position)
            return
        order[from] = order[position]
        order[position] = key
        let next = 0
        const full = sidebarFullOrder.map(k => sidebarGroupKeys.indexOf(k) >= 0 ? order[next++] : k)
        // The clock last is its default place: not stored, so the order reads as before.
        if (full[full.length - 1] === "clock")
            full.pop()
        const joined = full.join(",")
        store["sidebarOrder" + layout] = joined === sidebarKeysOf(layout, false).join(",") ? "" : joined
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
