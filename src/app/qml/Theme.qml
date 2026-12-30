// The UI colours as roles: dark, light or following the system. Every
// colour in QML comes from here - no fixed values in the controls. The
// waterfall stays dark in both themes, as on every receiver: weak signals
// disappear on a light background.
pragma Singleton
import QtQuick
import QtCore

QtObject {
    id: theme

    // A slider under Settings > Darstellung > Feinansicht moved: the fine tuning
    // view shows itself so the change can be seen (Main.qml).
    signal fineTunePreview()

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
        // The fine tuning view while tuning with 100 Hz or less (Settings >
        // Darstellung, requested by the author, 19 Dec 2026; on by default). Like
        // language and colour design not part of a layout, always free to switch.
        property bool fineTuneShown: true
        // Status line below the large frequency display (Settings > Darstellung,
        // requested by the author, 21 Dec 2026): "off", "list" or "tiles".
        // Part of the layout (requested by the author, 21 Dec 2026), the same for
        // both base forms; off in the three standard layouts. Off by default: in two
        // rows it takes about 40 px, and in layout 2 the lower area then no longer
        // fits a 1000 px window.
        property string statusLine: "off"
        // The small band scopes of all memory receivers (Settings > Darstellung >
        // Memory-Receiver, requested by the author, 20 Dec 2026): ref. level, range and
        // the spectrum's share above the waterfall, the defaults of the detail view.
        // Like the fine tuning view not part of a layout.
        // The same for the fine tuning view (requested by the author, 20 Dec 2026);
        // spectrum and waterfall half and half by default.
        property real fineTuneRef: 0
        property real fineTuneRange: 60
        property real fineTuneSplit: 0.5
        // Digital modes without guide lines in the fine tuning view (keys of
        // Radio::digitalGuides, comma-separated); a new one appears by itself.
        property string fineTuneGuidesHidden: ""
        property real memoryRxRef: 0
        property real memoryRxRange: 60
        property real memoryRxSplit: 0.38
        property bool instrumentSwitch: false
        // "sidebarStyle" (Klassisch or Gruppen) is gone since 18 Dec 2026: only groups.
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
        // Panel-Reihe 1 the same (requested by the author, 18 Dec 2026); off = the
        // displays one below the other. Defaults as before: layout 1 any number,
        // layout 2 one display at a time.
        property bool panelRow1Exclusive1: false
        property bool panelRow1Exclusive2: true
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
        // How many columns the area User-Btn shows, 1 to 5, each layout its own
        // (Settings > User, requested by the author, 18 Dec 2026; before always 4).
        // Three by default (requested by the author, 19 Dec 2026; for a while 4,
        // then 5).
        property int userColumnCount1: 3
        property int userColumnCount2: 3
        // The columns of User-Btn keep the standard width of the groups (250 like
        // the Bedienspalte, 280 with a memory receiver) instead of sharing the width
        // (Settings > User-Btn, requested by the author, 21 Dec 2026). Each layout its
        // own, off by default.
        property bool userFixedWidth1: false
        property bool userFixedWidth2: false
        // The table of the special frequencies as JSON, for every layout; empty as long
        // as the operator has not changed it (then Choices.defaultSpecialFrequencies).
        property string specialFrequencies: ""
        // Modes that the Mode menu does not offer, comma-separated. The omitted
        // ones are stored, so that a new mode appears by itself.
        property string hiddenModes1: ""
        property string hiddenModes2: ""
        // Date and time as the group "Clock" (requested by the author, 13 Dec 2026):
        // "utc" or "local" for both layouts. The ticks are from before 17 Dec 2026,
        // when the clock was switched on here; only read for the default places.
        // Since 18 Dec 2026 the groups "Clock Local" and "Clock UTC" replace the
        // zone setting; clockZone is only read to turn a stored "clock" into one of them.
        property bool clockShown1: false
        property bool clockShown2: false
        property string clockZone: "utc"
        // How many of the memory receivers MR1 … MR8 the column shows, 1 to 8
        // (Settings > Darstellung, requested by the author, 17 Dec 2026).
        property int memoryReceivers: 8
        // "memoryRxLayout" (MR oben or Eine Tastenreihe) is gone since 18 Dec 2026:
        // only one row of buttons with MR1 first.
        // Named layouts (requested by the author, 18 Dec 2026): everything on the
        // page Darstellung except language, colour design and the fine view, under a name.
        // The three standard layouts are fixed in the program (Theme.standardLayouts).
        // ownLayouts: the operator's own as JSON [{name, values}]. layoutName: the
        // layout in effect, standard or own; "" only before the first start with
        // the standard layouts (then setUpLayouts chooses one).
        property string ownLayouts: ""
        property string layoutName: ""
    }
    // The current layout; a stored layout 3 (Zoom, removed) counts as 2.
    readonly property int layout: store.layout >= 2 ? 2 : 1

    // -- Named layouts --------------------------------------------------------
    // A layout holds every value of the page Darstellung except language,
    // colour design and the fine view, plus the columns of User-Btn. Keys without a suffix apply to
    // both base forms; those of layoutKeysPerForm carry the base form (1 or 2) in
    // the store and none in a saved layout.
    readonly property var layoutKeysCommon: ["spotRows", "scopeHeight", "pointerStep",
        "instrumentNames", "instrumentSwitch", "meterStyle", "meterInertia",
        "memoryReceivers", "statusLine"]
    readonly property var layoutKeysPerForm: ["fullScreen", "panelRow1Exclusive", "panelRow2Exclusive", "sidebarOrder",
        "sidebarLeft", "sidebarRight", "userColumns", "userColumnCount", "userFixedWidth", "hiddenModes", "clockShown"]
    // The standard layouts (requested by the author, 19 Dec 2026): the author's
    // three layouts of that evening, fixed and the same on every installation. They
    // cannot be changed or deleted; whoever wants another saves a copy under a new
    // name. They replace "Layout 1" and "Layout 2", which each installation froze
    // from its own values at the first start (18 Dec 2026).
    readonly property var standardLayouts: [
        { name: "Layout StyXmtr Def#1", values: { layout: 1, spotRows: 2, scopeHeight: 420, pointerStep: 1,
            instrumentNames: false, instrumentSwitch: false, meterStyle: "fine", meterInertia: "strong",
            memoryReceivers: 2, statusLine: "off", fullScreen: false, panelRow1Exclusive: false, panelRow2Exclusive: false,
            sidebarOrder: "", sidebarLeft: "callsign,memoryRx,panelRow1,panelRow2,,,",
            sidebarRight: "clockUtc,instruments,bandMode,receive,vfo,audio,transmit",
            userColumns: "receive,transmit,audio,,", userColumnCount: 3, userFixedWidth: false,
            hiddenModes: "LSB,LSB-D,CW-R,CW-D,CW-R-D,AM,FM,WFM", clockShown: false } },
        { name: "Layout StyXmtr Def#2", values: { layout: 2, spotRows: 2, scopeHeight: 420, pointerStep: 1,
            instrumentNames: true, instrumentSwitch: true, meterStyle: "fine", meterInertia: "off",
            memoryReceivers: 4, statusLine: "off", fullScreen: false, panelRow1Exclusive: true, panelRow2Exclusive: true,
            sidebarOrder: "", sidebarLeft: "clockLocal,memoryRx,,,,,",
            sidebarRight: "clockUtc,instruments,bandMode,receive,vfo,audio,transmit",
            userColumns: "", userColumnCount: 3, userFixedWidth: false,
            hiddenModes: "LSB,LSB-D,USB-D,CW-R,WFM,FM,AM,CW-R-D,CW-D", clockShown: false } },
        { name: "Layout StyXmtr Def#3", values: { layout: 2, spotRows: 2, scopeHeight: 420, pointerStep: 100,
            instrumentNames: true, instrumentSwitch: false, meterStyle: "continuous", meterInertia: "strong",
            memoryReceivers: 2, statusLine: "off", fullScreen: false, panelRow1Exclusive: true, panelRow2Exclusive: true,
            sidebarOrder: "", sidebarLeft: "callsign,instrumentsRx,bandMode,receive,memoryRx,,",
            sidebarRight: "clockUtc,instrumentsTx,vfo,audio,transmit,,",
            userColumns: "", userColumnCount: 3, userFixedWidth: false,
            hiddenModes: "LSB,LSB-D,USB-D,CW-R,CW-D,CW-R-D,AM,FM,WFM", clockShown: false } }
    ]
    readonly property var baseLayoutNames: standardLayouts.map(entry => entry.name)
    // The standard layout of a form: Def#1 for layout 1, Def#2 for layout 2.
    function standardLayoutOf(form) { return baseLayoutNames[form === 2 ? 1 : 0] }
    function layoutValuesOf(form) {
        const values = { layout: form }
        for (const key of layoutKeysCommon)
            values[key] = store[key]
        for (const key of layoutKeysPerForm)
            values[key] = store[key + form]
        return values
    }
    // The values in effect. Read every key so that the binding follows each of
    // them; an own layout in effect stores itself on every change.
    readonly property var layoutValues: {
        const form = layout
        const values = { layout: form }
        for (const key of layoutKeysCommon)
            values[key] = store[key]
        for (const key of layoutKeysPerForm)
            values[key] = form === 2 ? store[key + "2"] : store[key + "1"]
        return values
    }
    property bool applyingLayout: false
    onLayoutValuesChanged: {
        if (applyingLayout || layoutLocked)
            return
        const own = ownLayoutList()
        const at = own.findIndex(entry => entry.name === store.layoutName)
        if (at < 0)
            return
        own[at].values = layoutValues
        store.ownLayouts = JSON.stringify(own)
    }
    function ownLayoutList() {
        try {
            const list = JSON.parse(store.ownLayouts || "[]")
            return Array.isArray(list) ? list.filter(e => e && typeof e.name === "string" && e.values) : []
        } catch (e) {
            return []
        }
    }
    // The names for the box under Darstellung > Hauptfenster: the three standard
    // layouts first, then the own ones in the order they were saved.
    readonly property var layoutNames: {
        store.ownLayouts
        return baseLayoutNames.concat(ownLayoutList().map(entry => entry.name))
    }
    readonly property string currentLayoutName: store.layoutName !== "" ? store.layoutName : standardLayoutOf(layout)
    // A standard layout in effect: the page Darstellung and the columns of User-Btn
    // are locked; "Speichern" under a new name makes an own copy to change.
    readonly property bool layoutLocked: isBaseLayoutName(currentLayoutName)
    function isBaseLayoutName(name) {
        const lower = String(name).trim().toLowerCase()
        return baseLayoutNames.some(base => base.toLowerCase() === lower)
    }
    function applyLayoutValues(values) {
        applyingLayout = true
        const form = values.layout >= 2 ? 2 : 1
        store.layout = form
        for (const key of layoutKeysCommon)
            if (values[key] !== undefined)
                store[key] = values[key]
        for (const key of layoutKeysPerForm)
            if (values[key] !== undefined)
                store[key + form] = values[key]
        applyingLayout = false
    }
    // Choose a layout by its name; false if there is none of that name.
    function selectLayout(name) {
        const base = baseLayoutNames.indexOf(name)
        if (base >= 0) {
            store.layoutName = name
            applyLayoutValues(standardLayouts[base].values)
            return true
        }
        const entry = ownLayoutList().find(e => e.name === name)
        if (!entry)
            return false
        store.layoutName = entry.name
        applyLayoutValues(entry.values)
        return true
    }
    // Save the values in effect under a name, new or over an own layout of that
    // name, and make it the one in effect. The base forms cannot be overwritten.
    function saveLayoutAs(name) {
        const clean = String(name).trim()
        if (clean === "" || isBaseLayoutName(clean))
            return false
        const own = ownLayoutList()
        const at = own.findIndex(entry => entry.name.toLowerCase() === clean.toLowerCase())
        const entry = { name: at >= 0 ? own[at].name : clean, values: layoutValues }
        if (at >= 0)
            own[at] = entry
        else
            own.push(entry)
        store.ownLayouts = JSON.stringify(own)
        store.layoutName = entry.name
        return true
    }
    // Delete an own layout; if it was in effect, the standard layout of its form
    // takes over.
    function deleteLayout(name) {
        if (isBaseLayoutName(name))
            return false
        const own = ownLayoutList()
        const rest = own.filter(entry => entry.name !== name)
        if (rest.length === own.length)
            return false
        store.ownLayouts = JSON.stringify(rest)
        if (store.layoutName === name)
            selectLayout(standardLayoutOf(layout))
        return true
    }
    // At every start. Own layouts with the name of a standard layout are dropped
    // (the author's three became the standard ones). Without a layout in effect
    // (first start, or "Layout 1"/"Layout 2" before 19 Dec 2026) or with an own one
    // that is gone: the standard layout of the form. A standard layout in effect
    // applies its fixed values, not what the store kept; the other form's own keys
    // take those of its standard layout, so switching shows it.
    function setUpLayouts() {
        const own = ownLayoutList()
        const kept = own.filter(entry => !isBaseLayoutName(entry.name))
        if (kept.length !== own.length)
            store.ownLayouts = JSON.stringify(kept)
        if (store.layoutName === "" || (!isBaseLayoutName(store.layoutName)
                                        && !kept.some(entry => entry.name === store.layoutName)))
            store.layoutName = standardLayoutOf(layout)
        if (layoutLocked) {
            const other = layout === 2 ? 1 : 2
            const otherValues = standardLayouts[baseLayoutNames.indexOf(standardLayoutOf(other))].values
            applyingLayout = true
            for (const key of layoutKeysPerForm)
                if (otherValues[key] !== undefined)
                    store[key + other] = otherValues[key]
            applyingLayout = false
            selectLayout(store.layoutName)
        }
    }
    // Full screen now, each layout its own, for this session only: taken from the
    // start setting once at the start; F11, Esc and Exit change it, the start
    // setting stays as it is. Settings reads its values before onCompleted.
    property bool sessionFullScreen1: false
    property bool sessionFullScreen2: false
    Component.onCompleted: {
        setUpLayouts()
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
    readonly property bool panelRow1Exclusive: layout === 2 ? store.panelRow1Exclusive2 : store.panelRow1Exclusive1
    function setPanelRow1Exclusive(on) { store["panelRow1Exclusive" + layout] = on }
    // The places of the two columns (requested by the author, 17 Dec 2026): seven
    // each, in both layouts. Every group may stand in both columns, within one only
    // once; the memory receivers only once in all (they hold the rig's auxiliary
    // receivers). In layout 2 the panel rows stand above the areas, not here.
    readonly property int sidebarPlaceCount: 7
    function sidebarChoicesOf(lay) {
        const keys = ["instruments", "instrumentsRx", "instrumentsTx", "instrumentsStatus",
                      "bandMode", "receive", "vfo", "audio", "transmit", "gpo"]
        return keys.concat(lay === 2 ? [] : ["panelRow1", "panelRow2"])
            .concat(["clockLocal", "clockUtc", "callsign", "memoryRx"])
    }
    // Since 18 Dec 2026 two clocks instead of one with its own zone setting
    // (requested by the author): a stored "clock" becomes the one that was set.
    readonly property string oldClock: store.clockZone === "local" ? "clockLocal" : "clockUtc"
    function renameOldClock(key) { return key === "clock" ? oldClock : key }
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
        return out.filter(key => key !== "clock" || clock).map(renameOldClock)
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
        for (const stored of text.split(",").slice(0, sidebarPlaceCount)) {
            const key = renameOldClock(stored)
            out.push(choices.indexOf(key) >= 0 && out.indexOf(key) < 0 ? key : "")
        }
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
    // The area "User-Btn": one to five columns (userColumnMax), each up to three groups
    // of the columns (userColumnPlaces, requested by the author, 21 Dec 2026; before
    // one), the same group in several columns allowed, within a column once. Not the
    // group of the memory receivers, which exists only once in its place, but each
    // receiver shown on its own: "memoryRx1" … as many as Darstellung shows
    // (requested by the author, 18 Dec 2026).
    readonly property int userColumnMax: 5
    readonly property int userColumnPlaces: 3
    readonly property bool userFixedWidth: layout === 2 ? store.userFixedWidth2 : store.userFixedWidth1
    function setUserFixedWidth(on) {
        store["userFixedWidth" + layout] = !!on
    }
    function userColumnCountOf(lay) {
        const stored = lay === 2 ? store.userColumnCount2 : store.userColumnCount1
        return Math.max(1, Math.min(userColumnMax, stored))
    }
    readonly property int userColumnCount: userColumnCountOf(layout)
    function setUserColumnCount(count) {
        if (count >= 1 && count <= userColumnMax)
            store["userColumnCount" + layout] = count
    }
    function userChoicesOf(lay) {
        const receivers = []
        const shown = Math.max(1, Math.min(8, store.memoryReceivers))
        for (let i = 1; i <= shown; ++i)
            receivers.push("memoryRx" + i)
        return sidebarChoicesOf(lay).filter(key => key !== "memoryRx").concat(receivers)
    }
    readonly property var userChoices: userChoicesOf(layout)
    // All five columns, each with its three places (a list of three keys, "" for an
    // empty place); the area shows the first userColumnCount. A column keeps its
    // groups while the count is smaller, so they come back with a larger count.
    // Stored as columns separated by "," and the places of a column by "+", empty
    // places at the end left out ("receive,transmit+vfo,audio,,").
    // Default (since 19 Dec 2026, with three columns): Empfang, Transmit, Audio
    // (for a while Instrumente, VFO, Empfang, Transmit, then Empfang, –, Transmit,
    // –, Audio).
    function userColumnsOf(lay) {
        const stored = lay === 2 ? store.userColumns2 : store.userColumns1
        const columns = stored ? stored.split(",").slice(0, userColumnMax)
                               : ["receive", "transmit", "audio", "", ""]
        while (columns.length < userColumnMax)
            columns.push("")
        const choices = userChoicesOf(lay)
        return columns.map(column => {
            const places = column.split("+").slice(0, userColumnPlaces).map(renameOldClock)
                .map(key => choices.indexOf(key) >= 0 ? key : "")
            while (places.length < userColumnPlaces)
                places.push("")
            return places
        })
    }
    readonly property var userColumns: userColumnsOf(layout)
    readonly property var userColumnsShown: userColumns.slice(0, userColumnCount)
    // Puts a group (or "" for none) into the first place of a column of the area.
    function setUserColumn(column, key) {
        setUserPlace(column, 0, key)
    }
    // Puts a group (or "" for none) into a place of a column of the area; the others
    // stay. A group already in that column swaps places with it, as in the columns
    // under Darstellung.
    function setUserPlace(column, at, key) {
        if (column < 0 || column >= userColumnMax || at < 0 || at >= userColumnPlaces
                || (key !== "" && userChoices.indexOf(key) < 0))
            return
        const next = userColumnsOf(layout).map(places => places.slice())
        const places = next[column]
        const before = key !== "" ? places.indexOf(key) : -1
        if (before >= 0 && before !== at)
            places[before] = places[at]
        places[at] = key
        store["userColumns" + layout] = next.map(p => {
            const used = p.slice()
            while (used.length > 0 && used[used.length - 1] === "")
                used.pop()
            return used.join("+")
        }).join(",")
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
    // The special frequencies: [{key, shown, hz, mode, filter, nr, flag, description}], see Choices.
    readonly property var specialFrequencies: {
        if (store.specialFrequencies === "")
            return Choices.defaultSpecialFrequencies
        try {
            const list = JSON.parse(store.specialFrequencies)
            return Array.isArray(list) ? list.filter(e => e && typeof e === "object").map(e => ({
                key: String(e.key || ""), shown: e.shown !== false, hz: Number(e.hz) || 0,
                // A table from before the column Mode: the flag FreeDV selected RADE.
                mode: e.mode === undefined ? (String(e.flag).toLowerCase() === "freedv" ? "RADE" : "")
                                           : String(e.mode),
                filter: String(e.filter || ""), nr: String(e.nr || ""),
                flag: String(e.flag || ""), description: String(e.description || "") }))
                                       : Choices.defaultSpecialFrequencies
        } catch (e) {
            return Choices.defaultSpecialFrequencies
        }
    }
    function setSpecialFrequency(index, field, value) {
        store.specialFrequencies = JSON.stringify(specialFrequencies.map(
            (e, i) => i === index ? Object.assign({}, e, { [field]: value }) : e))
    }
    function addSpecialFrequency(hz) {
        store.specialFrequencies = JSON.stringify(specialFrequencies.concat(
            [{ key: "", shown: true, hz: hz, mode: "", filter: "", nr: "", flag: "", description: "" }]))
    }
    function removeSpecialFrequency(index) {
        store.specialFrequencies = JSON.stringify(specialFrequencies.filter((e, i) => i !== index))
    }
    // The rows StyXmtr starts with as delivered again, the own ones stay.
    function resetSpecialFrequencies() {
        const own = specialFrequencies.filter(e => e.key === "")
        store.specialFrequencies = own.length === 0 ? ""
            : JSON.stringify(Choices.defaultSpecialFrequencies.concat(own))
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
    // The squelch a memory key or memory receiver holds, for its tooltip:
    // "  SQL Level 20 %", empty while off or not stored.
    function squelchText(entry) {
        if (!entry.squelch_on)
            return ""
        return "  SQL " + (entry.squelch_mode === "voice" ? "Level&Voice" : "Level") + " " + (entry.squelch || 0) + " %"
    }
    // Frequencies: groups of three before the decimal sign separated by a space
    // (no-break) instead of the language's dot or comma, the decimal sign from the
    // language: "10 489 750,000" (requested by the author, 21 Dec 2026). With `grouped`
    // the decimals too: "10 489,750 000" (requested by the author, 23 Dec 2026).
    readonly property string groupSpace: "\u00a0"
    function freq(value, decimals, grouped) {
        const fixed = Math.abs(Number(value)).toFixed(decimals)
        const point = fixed.indexOf(".")
        const whole = (point < 0 ? fixed : fixed.slice(0, point)).replace(/\B(?=(\d{3})+(?!\d))/g, groupSpace)
        const decimalPart = point < 0 ? "" : fixed.slice(point + 1)
        return (Number(value) < 0 ? "\u2212" : "") + whole
               + (point < 0 ? "" : locale.decimalPoint
                  + (grouped ? decimalPart.replace(/(\d{3})(?=\d)/g, "$1" + groupSpace) : decimalPart))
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
    // The guide lines of the digital modes in the fine tuning view (Radio::digitalGuides)
    // and the background they stand on, the same in both themes.
    readonly property var guidesHidden: store.fineTuneGuidesHidden.split(",").filter(k => k !== "")
    function showGuide(key, on) {
        store.fineTuneGuidesHidden = guidesHidden.filter(k => k !== key).concat(on ? [] : [key]).join(",")
    }
    readonly property var guideColors: ({
        rade1: "#78d2ff", rade2: "#78e6a0", hamdrm: "#f5f5fa", alt: "#ff8cf0",
        background: "#060a1a"
    })
}
