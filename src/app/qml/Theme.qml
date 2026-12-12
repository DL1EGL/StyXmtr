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
        // All level displays: "fine" boxes or "continuous"; inertia "off", "mid", "strong".
        property string meterStyle: "fine"
        property string meterInertia: "off"
        // Spectrum smoothing as in PlutoTRX: off, low, mid (default), high.
        property string smoothing: "mid"
        // Colour scheme of all band scope displays (Bandscope > Colors):
        // "default" (PlutoTRX), "heat", "spectravue" or "user:<name>" (scope_schemes.h).
        property string scopeColors: "default"
        // Colour map of the large waterfall (Bandscope > Levels): "auto" follows
        // noise and signals, "fixed" spans ref. level and range like the spectrum.
        property string waterfallLevels: "auto"
        // Modes that the Mode menu does not offer, comma-separated. The omitted
        // ones are stored, so that a new mode appears by itself.
        property string hiddenModes: ""
        // Arrangement of the areas below the waterfall: 1 = all stacked,
        // 2 = displays on top, controls scrolling below.
        property int layout: 1
        // Full screen: without frame and taskbar.
        property bool fullScreen: false
        // Panel-Reihe 2 like radio buttons: opening one closes the others
        // (requested by the author, 12 Dec 2026; off = any number at once).
        property bool panelRow2Exclusive: false
        // Order of the groups of the right column, comma-separated keys (Settings >
        // Darstellung > Reihenfolge, requested by the author, 12 Dec 2026). Empty or
        // incomplete: the rest in the default order (sidebarOrder below).
        property string sidebarOrder: ""
    }
    // The six groups of the right column in the default order.
    readonly property var sidebarGroupKeys: ["instruments", "bandMode", "receive", "vfo", "audio", "transmit"]
    // The stored order as a complete list: unknown and repeated keys dropped,
    // missing ones appended in the default order.
    readonly property var sidebarOrder: {
        const out = []
        for (const key of (store.sidebarOrder || "").split(","))
            if (sidebarGroupKeys.indexOf(key) >= 0 && out.indexOf(key) < 0)
                out.push(key)
        for (const key of sidebarGroupKeys)
            if (out.indexOf(key) < 0)
                out.push(key)
        return out
    }
    // Gives a group the position (0 to 5). Every number exists once: the group that
    // had it takes the old position of this one.
    function setSidebarPosition(key, position) {
        const order = sidebarOrder.slice()
        const from = order.indexOf(key)
        if (from < 0 || position < 0 || position >= order.length || from === position)
            return
        order[from] = order[position]
        order[position] = key
        const joined = order.join(",")
        store.sidebarOrder = joined === sidebarGroupKeys.join(",") ? "" : joined
    }
    readonly property var hiddenModes: store.hiddenModes === "" ? [] : store.hiddenModes.split(",")
    function setModeShown(mode, shown) {
        const rest = hiddenModes.filter(m => m !== mode)
        if (!shown)
            rest.push(mode)
        store.hiddenModes = rest.join(",")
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
}
