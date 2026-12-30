// The detail view as in LogRunner: on the left the IF around the VFO, on the right the AF.
// Each half has spectrum and waterfall, below them display, ref. level and range.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtCore
import StyxMTR

RowLayout {
    id: root
    objectName: "detailView"
    required property var radio
    readonly property var view: radio.detailView || ({})
    readonly property bool wfm: radio.mode === "WFM"
    spacing: 16

    Settings {
        id: store
        category: "ui/detail"
        property string ifView: "all"
        property real ifRange: 60
        property real ifRef: 0
        property string audioView: "all"
        property real audioRange: 60
        property real audioRef: 0
        // Waveform: level (full scale) and time per division.
        property int waveLevel: 0
        property int waveDiv: 10
        // Split between curve and waterfall per half (LogRunner: 15 to 85 %, 38 %).
        property real ifSplit: 0.38
        property real audioSplit: 0.38
        // Span slider: IF ±kHz around the VFO, AF 0 to kHz.
        property real ifSpanKhz: 6
        property real audioSpanKhz: 3.25
        // WFM separately: IF up to +-100 kHz, AF up to 20 kHz.
        property real wfmIfSpanKhz: 100
        property real wfmAudioSpanKhz: 20
        // Keys of the digital modes whose guide lines are hidden, comma-separated.
        property string guidesHidden: ""
        onWaveDivChanged: root.radio.setWaveDivMs(waveDiv)
    }
    // The service is told the span and samples more finely at a small span.
    readonly property real ifViewHz: (wfm ? store.wfmIfSpanKhz : store.ifSpanKhz) * 1000
    readonly property real audioViewHz: (wfm ? store.wfmAudioSpanKhz : store.audioSpanKhz) * 1000
    onIfViewHzChanged: radio.setDetailViews(ifViewHz, audioViewHz)
    onAudioViewHzChanged: radio.setDetailViews(ifViewHz, audioViewHz)
    Component.onCompleted: {
        radio.setWaveDivMs(store.waveDiv)
        radio.setDetailViews(ifViewHz, audioViewHz)
    }

    // Guide lines in USB-D and LSB-D: where the signal of a digital mode has to lie
    // so that its decoder catches it.
    readonly property bool lsb: radio.mode === "LSB-D"
    readonly property var guides: lsb || radio.mode === "USB-D" ? radio.digitalGuides : []
    readonly property var guidesHidden: store.guidesHidden.split(",").filter(k => k !== "")
    readonly property var guidesShown: guides.filter(g => guidesHidden.indexOf(g.key) < 0)
    function showGuide(key, on) {
        store.guidesHidden = guidesHidden.filter(k => k !== key).concat(on ? [] : [key]).join(",")
    }

    function kHz(hz, digits) {
        return Theme.num((hz / 1000), digits)
    }

    Repeater {
        model: ["if", "audio"]
        delegate: ColumnLayout {
            id: half
            required property string modelData
            readonly property bool isIf: modelData === "if"
            // What the rig delivers, and the section the span slider shows.
            readonly property real dataSpan: (isIf ? root.view.if_span_hz : root.view.audio_span_hz) || 3250
            readonly property real span: Math.min(dataSpan, spanKhz * 1000)
            readonly property real spanKhz: root.wfm ? (isIf ? store.wfmIfSpanKhz : store.wfmAudioSpanKhz)
                                                     : (isIf ? store.ifSpanKhz : store.audioSpanKhz)
            readonly property var floorDb: isIf ? root.view.if_floor_db : root.view.audio_floor_db
            readonly property real range: isIf ? store.ifRange : store.audioRange
            readonly property real ref: isIf ? store.ifRef : store.audioRef
            readonly property bool wave: !isIf && store.audioView === "wave"
            // AF as a spectrogram: frequency vertical, time horizontal, the newest
            // column on the right, one per poll (100 ms).
            readonly property bool spectrogram: !isIf && store.audioView === "spectrogram"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 4

            RowLayout {
                spacing: 8
                // As high as the text alone, so that both halves start level.
                Layout.preferredHeight: caption.implicitHeight
                Label {
                    id: caption
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    color: Theme.dim
                    text: half.isIf ? qsTr("±%1 kHz um den VFO").arg(root.kHz(half.span, 2)) : half.wave ? qsTr("NF (ms)") : qsTr("NF (kHz)")
                }
                // The legend of the guide lines, for both halves.
                Repeater {
                    model: half.isIf ? root.guides : []
                    delegate: GuideKey {
                        required property var modelData
                        objectName: "detailGuide_" + modelData.key
                        text: modelData.label
                        lineColor: Theme.guideColors[modelData.key]
                        checked: root.guidesHidden.indexOf(modelData.key) < 0
                        onClicked: root.showGuide(modelData.key, !checked)
                        ToolTip.visible: hovered
                        ToolTip.delay: 800
                        ToolTip.text: qsTr("Hilfslinien %1: Signalränder in die Streifen legen (±%2 Hz)").arg(modelData.label).arg(modelData.reachHz)
                    }
                }
            }
            Wave {
                objectName: "audioWave"
                visible: half.wave
                Layout.fillWidth: true
                implicitHeight: 150
                wave: root.view.audio_wave || ""
                fullScale: Math.pow(10, store.waveLevel / 20)
                triggered: !!root.view.wave_triggered
            }
            Trace {
                id: trace
                objectName: half.isIf ? "detailIfTrace" : "detailAudioTrace"
                visible: !half.wave
                Layout.fillWidth: true
                implicitHeight: 150
                // No row without a measured noise floor: the fallback scale (-120 dB)
                // coloured the first frame after switching on red.
                points: half.floorDb !== undefined && half.floorDb !== null
                        ? ((half.isIf ? root.view.if_points : root.view.audio_points) || "") : ""
                dbBase: root.view.db_base !== undefined ? root.view.db_base : -130
                dbStep: root.view.db_step !== undefined ? root.view.db_step : 0.5
                // As in the PlutoTRX DetailView (the Python predecessor): level = 16 + (dB - floor + ref) * 144 / range,
                // so the noise floor lies at level 16 of 160; ref. level raises the display.
                bottomDb: (half.floorDb !== undefined && half.floorDb !== null ? half.floorDb : -120) - half.ref
                          - half.range * 16 / 144
                rangeDb: half.range * 160 / 144
                smoothing: Theme.smoothing; colors: Theme.scopeColors
                adaptRate: 0.06 // colour tracking of the waterfall as in the PlutoTRX DetailView
                autoLevels: Theme.store.waterfallLevels !== "fixed" // Bandscope > Levels
                // After tuning the IF moves: then start over (as in PlutoTRX).
                smoothKey: half.isIf ? (root.view.if_center_hz || 0) : 0
                // Frame number: identical frames (silence in RADE) count as well.
                frame: (half.isIf ? root.view.if_seq : root.view.audio_seq) ?? -1
                // AF: the 1 kHz line dashed, only in the view "Spectrum" (requested by
                // the author, 11 Dec 2026), as a reference for the tone height.
                // From the store, not from the own `view`: all properties of Trace share
                // one change signal, so writing marker re-ran this binding (binding loop).
                // While the VFO line is dragged the image stands still at the frequency it
                // was grabbed at, and the line moves through it.
                centerHz: half.isIf ? root.radio.frequencyHz : 0
                anchorHz: vfoDrag.active ? vfoDrag.hz0 : 0
                widthHz: 2 * half.dataSpan
                readonly property real dragged: vfoDrag.active
                                                ? (root.radio.frequencyHz - vfoDrag.hz0) / (2 * half.dataSpan) : 0
                marker: half.isIf ? 0.5 + dragged : store.audioView === "spectrum" ? 1000 / half.dataSpan : -1
                markerDashed: !half.isIf
                // The VFO line red, the filter (FIL 0 to FIL 3) from start to end
                // dashed red with a light area in between.
                // filter_low/filter_high: Hz around the VFO, as the rig reports them.
                // The 1 kHz line in the AF half green (`good`), so that it is not taken
                // for the VFO or a filter edge (requested by the author, 11 Dec 2026;
                // before that `scaleLine`, at first `vfoMarker`).
                markerColor: half.isIf ? "#ff503c" : Theme.good
                readonly property var rx: root.radio.rx
                readonly property bool hasFilter: half.isIf && !root.wfm && !!rx
                                                  && rx.filter_low !== undefined && rx.filter_high !== undefined
                                                  && rx.filter_high > rx.filter_low
                passFrom: hasFilter ? Math.max(0, 0.5 + dragged + rx.filter_low / (2 * half.dataSpan)) : -1
                passTo: hasFilter ? Math.max(0, 0.5 + dragged + rx.filter_high / (2 * half.dataSpan)) : -1
                // IF: around the VFO, mirrored in LSB-D. AF: the pitch, the same in both.
                guides: root.guidesShown.map(g => {
                    const at = hz => half.isIf ? 0.5 + dragged + (root.lsb ? -hz : hz) / (2 * half.dataSpan)
                                               : hz / half.dataSpan
                    return { low: at(g.lowHz), high: at(g.highHz), color: Theme.guideColors[g.key],
                             reach: g.reachHz / (half.isIf ? 2 * half.dataSpan : half.dataSpan) }
                })
                view: half.isIf ? store.ifView : store.audioView
                spanHz: half.isIf ? 0 : half.span
                split: half.isIf ? store.ifSplit : store.audioSplit
                viewFrom: half.isIf ? 0.5 - half.span / (2 * half.dataSpan) : 0
                viewTo: half.isIf ? 0.5 + half.span / (2 * half.dataSpan) : half.span / half.dataSpan

                SplitHandle {
                    visible: trace.view === "all"
                    fraction: trace.split
                    minimum: 0.15
                    maximum: 0.85
                    standard: 0.38
                    z: 1
                    onMoved: f => half.isIf ? (store.ifSplit = f) : (store.audioSplit = f)
                }

                // Tuning as in PlutoTRX (DetailView tuneAt): crosshair as pointer, a click
                // tunes to 10 Hz precision, the mouse wheel in 10 Hz steps.
                VfoDrag {
                    id: vfoDrag
                    objectName: half.isIf ? "detailVfoGrab" : ""
                    radio: root.radio
                    usable: half.isIf
                }
                MouseArea {
                    id: tuneArea
                    objectName: half.isIf ? "detailTuneArea" : ""
                    anchors.fill: parent
                    enabled: half.isIf && root.radio.connected
                    hoverEnabled: true
                    preventStealing: vfoDrag.held
                    // Grip of the VFO line in the middle, 4 px on either side.
                    function nearVfo(x) { return vfoDrag.allowed && Math.abs(x - width / 2) <= 4 }
                    cursorShape: !enabled ? Qt.ArrowCursor
                                 : vfoDrag.active || (containsMouse && nearVfo(mouseX)) ? Qt.SizeHorCursor : Qt.CrossCursor
                    onPressed: function (mouse) {
                        vfoDrag.swallow = false
                        if (nearVfo(mouse.x))
                            vfoDrag.begin(mouse.x, root.radio.frequencyHz - half.span, root.radio.frequencyHz + half.span, width)
                    }
                    onPositionChanged: function (mouse) {
                        if (vfoDrag.held)
                            vfoDrag.moveTo(mouse.x)
                    }
                    onReleased: if (vfoDrag.held) vfoDrag.finish()
                    onCanceled: vfoDrag.cancel()
                    onClicked: function (mouse) {
                        if (vfoDrag.swallow)
                            return
                        const hz = root.radio.frequencyHz + (mouse.x / width - 0.5) * 2 * half.span
                        root.radio.setFrequency(Math.round(hz / 10) * 10)
                    }
                    // Mouse wheel and Magic Mouse in whole notches (StepWheel).
                    StepWheel {
                        enabled: tuneArea.enabled
                        onSteps: count => root.radio.setFrequency(Math.round(root.radio.frequencyHz / 10) * 10 + count * 10)
                    }
                    ToolTip.visible: enabled && containsMouse && !vfoDrag.active
                    ToolTip.delay: 800
                    ToolTip.text: qsTr("Klick: VFO hierher")
                }
            }
            // Axis: IF in 0.25 kHz steps, AF in 0.2 kHz steps from 0 to 3.2 kHz.
            // Every step gets a tick; every n-th one is labelled, as densely as it
            // stays readable (at least 44 pixels for the IF, 30 for the AF). The
            // waveform shows milliseconds in divisions.
            Item {
                id: axis
                Layout.fillWidth: true
                implicitHeight: 18
                readonly property real stepHz: half.wave || half.spectrogram ? 0 : (half.isIf ? 250 : 200)
                // Spectrogram: seconds per pixel from the columns (one per device pixel,
                // at most the history) and the poll interval (100 ms, radio.cpp).
                readonly property real secondsPerPixel: width > 0
                    ? 0.1 * Math.min(Math.round(width * Screen.devicePixelRatio), trace.historyRows) / width : 0
                readonly property real lowHz: half.isIf ? -half.span : 0
                readonly property real highHz: half.span
                readonly property real fullLow: half.isIf ? -half.span : 0
                readonly property real fullHigh: half.isIf ? half.span : half.span
                function xOf(hz) { return (hz - fullLow) / (fullHigh - fullLow) * width }
                readonly property var ticks: {
                    if (half.spectrogram) {
                        if (!(secondsPerPixel > 0))
                            return []
                        const steps = [1, 2, 5, 10, 15, 30, 60, 120]
                        const step = steps.find(s => s / secondsPerPixel >= 44) || 120
                        const out = []
                        for (let t = 0; t * 1 <= width * secondsPerPixel + 1e-9; t += step)
                            out.push({ x: t / secondsPerPixel, label: t === 0 ? "0" : "−" + t + " s" }) // new on the left
                        return out
                    }
                    if (half.wave) {
                        const out = []
                        for (let i = 0; i <= 10; ++i)
                            out.push({ x: i / 10 * width, label: i % 2 !== 0 ? "" : i === 0 ? "0" : "−" + Math.round(i * store.waveDiv) + " ms" }) // new on the left
                        return out
                    }
                    if (!(stepHz > 0) || !(fullHigh > fullLow) || width <= 0)
                        return []
                    const first = Math.ceil(lowHz / stepHz - 1e-9)
                    const last = Math.floor(highHz / stepHz + 1e-9)
                    const pixels = stepHz / (fullHigh - fullLow) * width
                    let stride = 1
                    // IF values like "+8,00" need more space than AF values like "0,2".
                    const minimum = half.isIf ? 44 : 30
                    while (stride * pixels < minimum)
                        stride *= 2
                    const digits = half.isIf ? 2 : 1
                    const out = []
                    for (let k = first; k <= last; ++k) {
                        const hz = k * stepHz
                        const text = k === 0 ? "0" : (half.isIf && hz > 0 ? "+" : "") + root.kHz(hz, digits)
                        out.push({ x: xOf(hz), label: k % stride === 0 ? text : "" })
                    }
                    return out
                }
                Repeater {
                    model: axis.ticks
                    delegate: Item {
                        required property var modelData
                        x: modelData.x
                        Rectangle {
                            width: 1
                            height: modelData.label !== "" ? 5 : 3
                            color: Theme.dim
                        }
                        Label {
                            visible: modelData.label !== ""
                            y: 5
                            x: Math.max(-parent.x, Math.min(axis.width - parent.x - width, -width / 2))
                            color: Theme.dim
                            font.pixelSize: 11
                            text: modelData.label
                        }
                    }
                }
            }
            // All controls in one row: value fixed, the sliders share the rest.
            // If the half is too narrow, e.g. at a window width of 1260 px, the labels
            // are shortened (…) instead of the half overlapping the other one.
            RowLayout {
                objectName: half.isIf ? "detailIfControls" : "detailAudioControls"
                Layout.fillWidth: true
                spacing: 8
                CtlChoice {
                    label: ""
                    // "Spectrogram" needs more space than "Waterfall" (like the time selection, 104).
                    boxWidth: half.isIf ? 84 : 104
                    options: [["all", "All"], ["spectrum", "Spectrum"], ["waterfall", "Waterfall"]]
                             .concat(half.isIf ? [] : [["spectrogram", "Spectrogram"], ["wave", "Waveform"]])
                    value: half.isIf ? store.ifView : store.audioView
                    onChosen: v => half.isIf ? (store.ifView = v) : (store.audioView = v)
                }
                CtlChoice {
                    visible: half.wave
                    label: qsTr("Pegel")
                    labelWidth: -1
                    boxWidth: 84
                    options: [[0, "0 dB"], [-10, "−10 dB"], [-20, "−20 dB"], [-30, "−30 dB"]]
                    value: store.waveLevel
                    onChosen: v => store.waveLevel = v
                }
                CtlChoice {
                    visible: half.wave
                    label: qsTr("Zeit")
                    labelWidth: -1
                    boxWidth: 104
                    options: [1, 3, 10, 30, 100, 300].map(ms => [ms, ms + " ms/Div"])
                    value: store.waveDiv
                    onChosen: v => store.waveDiv = v
                }
                CtlSlider {
                    objectName: half.isIf ? "detailIfSpan" : "detailAudioSpan"
                    visible: !half.wave
                    label: qsTr("Span")
                    labelWidth: -1
                    sliderWidth: 68
                    valueWidth: 56
                    stretch: true
                    shrinkLabel: true
                    Layout.fillWidth: true
                    from: root.wfm ? (half.isIf ? 5 : 1) : 0.5
                    to: root.wfm ? (half.isIf ? 100 : 20) : 6
                    stepSize: root.wfm ? (half.isIf ? 5 : 0.5) : 0.25
                    decimals: root.wfm && half.isIf ? 0 : 2
                    unit: " kHz"
                    value: half.spanKhz
                    onMoved: v => {
                        if (root.wfm) {
                            if (half.isIf) store.wfmIfSpanKhz = v; else store.wfmAudioSpanKhz = v
                        } else {
                            if (half.isIf) store.ifSpanKhz = v; else store.audioSpanKhz = v
                        }
                    }
                }
                // Ref. level before range, as above the large band scope.
                CtlSlider {
                    visible: !half.wave
                    label: qsTr("Ref.-Pegel")
                    labelWidth: -1
                    sliderWidth: 68
                    valueWidth: 44
                    stretch: true
                    shrinkLabel: true
                    Layout.fillWidth: true
                    from: -40; to: 40; stepSize: 1; signed: true; unit: " dB"
                    value: half.ref
                    onMoved: v => half.isIf ? (store.ifRef = v) : (store.audioRef = v)
                }
                CtlSlider {
                    visible: !half.wave
                    label: qsTr("Umfang")
                    labelWidth: -1
                    sliderWidth: 68
                    valueWidth: 44
                    stretch: true
                    shrinkLabel: true
                    Layout.fillWidth: true
                    from: 20; to: 120; stepSize: 5; unit: " dB"
                    value: half.range
                    onMoved: v => half.isIf ? (store.ifRange = v) : (store.audioRange = v)
                }
            }
        }
    }
}
