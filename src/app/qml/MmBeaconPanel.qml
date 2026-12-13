// The MM beacon tab after PlutoTRX/LogRunner (MultimediaBeacon.svelte): reception
// on the left, the MER history in the middle, DX spots, history and the received
// files on the right; a hint below. Spots, history and files open their own
// windows.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import QtWebEngine
import StyxMTR

ColumnLayout {
    id: root
    required property var radio
    readonly property var mm: radio.multimedia || ({})
    readonly property var files: mm.files || []
    readonly property var spots: mm.spots || []
    spacing: 12

    // -- MER history: at most one point per block, checked every 2 s ----------
    property var merSamples: []
    property int lastBlocks: -1
    Settings {
        id: store
        category: "ui/mmplot"
        property int minutes: 15
    }
    Timer {
        interval: 2000
        repeat: true
        running: root.radio.connected && root.visible
        onTriggered: {
            const blocks = root.mm.blocks
            if (blocks === undefined || blocks === root.lastBlocks || root.mm.mer_db === undefined || root.mm.mer_db === null)
                return
            root.lastBlocks = blocks
            const now = Date.now()
            const keep = root.merSamples.filter(s => s.t >= now - 3600000)
            keep.push({ t: now, v: root.mm.mer_db })
            root.merSamples = keep
        }
    }

    // -- History: fetch again when a file completes, otherwise every 15 s -----
    property var history: []
    readonly property int completeFiles: files.filter(f => f.complete).length
    onCompleteFilesChanged: refreshHistory()
    function refreshHistory() { history = radio.mmHistory() }
    Timer {
        interval: 15000
        repeat: true
        running: root.visible
        triggeredOnStart: true
        onTriggered: root.refreshHistory()
    }

    property string note: ""
    function openFile(name) {
        const result = radio.mmOpen(name)
        if (result.error) {
            note = qsTr("Das Fenster ließ sich nicht öffnen.") + " " + result.error
            return
        }
        note = ""
        if (result.liveUrl) {
            liveWindow.show(result.liveUrl)
            return
        }
        if (result.feedError !== undefined) {
            note = qsTr("Die HSModem-Gegenstelle läuft nicht (Port 40134 belegt, läuft HSModem?). Die Seite erscheint ohne Live-Daten.")
        }
        viewer.show(result)
    }
    function baseName(path) {
        const parts = String(path).split(/[\\/]/)
        return parts[parts.length - 1]
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true // in layout 2 as high as the other displays
        spacing: 32

        // -- Column A: reception ---------------------------------------------
        GridLayout {
            objectName: "mmReception"
            Layout.alignment: Qt.AlignTop
            columns: 2
            columnSpacing: 12
            rowSpacing: 4
            Label { Layout.columnSpan: 2; text: qsTr("Empfang"); color: Theme.dim; font.pixelSize: 11 }
            Label { text: qsTr("Bake"); color: Theme.dim }
            RowLayout {
                spacing: 6
                readonly property string beaconState: root.mm.synced ? "on" : (root.mm.mer_db !== undefined && root.mm.mer_db !== null ? "weak" : "search")
                Rectangle {
                    implicitWidth: 8; implicitHeight: 8; radius: 4
                    color: parent.beaconState === "on" ? Theme.good : parent.beaconState === "weak" ? Theme.warn : Theme.bad
                }
                Label {
                    objectName: "mmBeaconState"
                    color: Theme.text
                    text: parent.beaconState === "on" ? qsTr("empfängt") : parent.beaconState === "weak" ? qsTr("zu schwach") : qsTr("sucht")
                }
            }
            Label { text: qsTr("Rahmen"); color: Theme.dim }
            Label { color: Theme.text; font.family: Fonts.mono; text: String(root.mm.frames || 0) }
            Label { text: "MER"; color: Theme.dim }
            Label {
                color: Theme.text
                font.family: Fonts.mono
                text: root.mm.mer_db === undefined || root.mm.mer_db === null ? "–" : Theme.num(root.mm.mer_db, 1) + " dB"
                ToolTip.visible: merHover.hovered
                ToolTip.text: qsTr("Abstand der empfangenen Punkte zu ihrer Sollage. Unter etwa 11 dB kommt nur noch ein Teil der Rahmen durch.")
                HoverHandler { id: merHover }
            }
            Label { text: qsTr("Restablage"); color: Theme.dim }
            Label {
                color: Theme.text
                font.family: Fonts.mono
                text: root.mm.freq_hz === undefined || root.mm.freq_hz === null ? "–"
                      : (root.mm.freq_hz >= 0 ? "+" : "") + Theme.num(root.mm.freq_hz, 1) + " Hz"
            }
            Label { text: qsTr("Letzter Rahmen vor"); color: Theme.dim }
            Label {
                color: Theme.text
                font.family: Fonts.mono
                text: root.mm.last_frame_age_s === undefined || root.mm.last_frame_age_s === null ? "–"
                      : Math.round(root.mm.last_frame_age_s) + " s"
            }
        }

        // -- Column B: MER history -------------------------------------------
        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            Layout.fillHeight: true
            spacing: 3
            Label { text: "MER"; color: Theme.dim; font.pixelSize: 11 }
            LinePlot {
                objectName: "mmMerPlot"
                implicitWidth: 319 // 25 % wider than the earlier 255 px
                implicitHeight: 132
                Layout.fillHeight: true
                samples: root.merSamples
                minutes: store.minutes
                warnAt: 11
                // Like the other plots: dark area, light blue line.
                scopeStyle: true
                label: v => Theme.num(v, 0) + " dB"
                // Only inside the plot area (LinePlot: 46 px scale on the left, 6 px on
                // the right, 18 px time axis at the bottom), with an 8 px margin:
                // otherwise the text sticks out to the left of the plot.
                Label {
                    objectName: "mmMerHint"
                    x: 46 + 8
                    width: parent.width - 46 - 6 - 16
                    y: 6 + (parent.height - 18 - 6 - height) / 2
                    visible: root.merSamples.length === 0
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    color: Theme.dim
                    font.pixelSize: 11
                    text: qsTr("Noch kein MER gemessen. Der Verlauf beginnt mit dem ersten Block, in dem die Bake gefunden wird.")
                }
            }
            CtlChoice {
                label: qsTr("Zeitraum")
                labelWidth: -1
                boxWidth: 100
                options: [[5, "5 min"], [15, "15 min"], [60, "60 min"]]
                value: store.minutes
                onChosen: v => store.minutes = v
            }
        }

        // -- Column C: buttons and files -------------------------------------
        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: false
            Layout.preferredWidth: 300 // as in PlutoTRX (18rem)
            spacing: 6
            RowLayout {
                spacing: 6
                Button {
                    objectName: "mmSpotsButton"
                    text: ("DX spots (%1)").arg(root.spots.length)
                    onClicked: spotsWindow.show()
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Zeigt die DX-Spots aus der Multimedia-Bake in einem eigenen Fenster. Es füllt sich selbst nach, der neueste Spot steht oben.")
                }
                Button {
                    objectName: "mmHistoryButton"
                    text: ("History (%1)").arg(root.history.length)
                    onClicked: {
                        root.refreshHistory()
                        historyWindow.show()
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Öffnet alle abgelegten Dateien der Bake in einem eigenen Fenster, auch aus früheren Sitzungen. Dort zeigt Anzeigen jede Datei einzeln.")
                }
            }
            Label { text: qsTr("Dateien im Empfang"); color: Theme.dim; font.pixelSize: 11 }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 120
                color: "transparent"
                border.color: Theme.border
                radius: 4
                ListView {
                    id: fileList
                    objectName: "mmFileList"
                    anchors.fill: parent
                    anchors.margins: 4
                    clip: true
                    model: root.files
                    spacing: 2
                    ScrollBar.vertical: ScrollBar {}
                    delegate: RowLayout {
                        required property var modelData
                        width: fileList.width - 10
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideMiddle
                            color: modelData.complete ? Theme.text : Theme.dim
                            font.pixelSize: 12
                            text: modelData.name
                        }
                        Label {
                            color: Theme.dim
                            font.pixelSize: 11
                            text: qsTr("%1 von %2").arg(modelData.have).arg(modelData.frames)
                        }
                        Button {
                            readonly property bool ready: !!modelData.complete && (modelData.saved || []).length > 0
                            text: "Show"
                            font.pixelSize: 11
                            enabled: ready
                            onClicked: root.openFile(root.baseName(modelData.saved[0]))
                            ToolTip.visible: hovered && !ready
                            ToolTip.text: qsTr("Noch nicht vollständig. Fehlende Stücke kommen beim nächsten Durchlauf der Bake.")
                        }
                    }
                    Label {
                        anchors.centerIn: parent
                        visible: fileList.count === 0
                        color: Theme.dim
                        font.pixelSize: 12
                        text: qsTr("Noch keine Datei angefangen.")
                    }
                }
            }
            Label {
                visible: root.note !== ""
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.warn
                font.pixelSize: 11
                text: root.note
            }
        }
        Item { Layout.fillWidth: true }
    }

    // The explanatory text about the multimedia beacon is only in the manual,
    // section 8.3.

    // -- Window: DX spots ------------------------------------------------------
    SideWindow {
        id: spotsWindow
        objectName: "mmSpotsWindow"
        title: qsTr("DX-Spots aus der Bake")
        width: 820
        height: 600
        color: Theme.window
        readonly property var newestFirst: root.spots.slice().reverse()
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 6
            Label { color: Theme.dim; text: qsTr("%1 Spots, der neueste oben").arg(root.spots.length) }
            RowLayout {
                spacing: 10
                Label { text: "UTC"; color: Theme.dim; Layout.preferredWidth: 50 }
                Label { text: "kHz"; color: Theme.dim; Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight }
                Label { text: "DX"; color: Theme.dim; Layout.preferredWidth: 90 }
                Label { text: qsTr("Spotter"); color: Theme.dim; Layout.preferredWidth: 90 }
                Label { text: qsTr("Locator"); color: Theme.dim; Layout.preferredWidth: 60 }
                Label { text: qsTr("Kommentar"); color: Theme.dim; Layout.fillWidth: true }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: spotsWindow.newestFirst
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    width: ListView.view.width - 12
                    spacing: 10
                    Label { text: modelData.time || ""; color: Theme.text; font.family: Fonts.mono; Layout.preferredWidth: 50 }
                    Label {
                        text: modelData.freq_khz !== null && modelData.freq_khz !== undefined ? Theme.num(modelData.freq_khz, 1) : "?"
                        color: Theme.text; font.family: Fonts.mono
                        Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight
                    }
                    Label { text: modelData.dx || ""; color: Theme.text; font.bold: true; Layout.preferredWidth: 90 }
                    Label { text: modelData.spotter || ""; color: Theme.dim; Layout.preferredWidth: 90 }
                    Label { text: modelData.locator || ""; color: Theme.dim; Layout.preferredWidth: 60 }
                    Label { text: modelData.comment || ""; color: Theme.text; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
                Label {
                    anchors.centerIn: parent
                    visible: root.spots.length === 0
                    color: Theme.dim
                    text: qsTr("Noch keine Spots empfangen.")
                }
            }
        }
    }

    // -- Window: history -------------------------------------------------------
    SideWindow {
        id: historyWindow
        objectName: "mmHistoryWindow"
        title: qsTr("Historie der Multimedia-Bake")
        width: 640
        height: 560
        color: Theme.window
        Timer {
            interval: 5000
            repeat: true
            running: historyWindow.visible
            onTriggered: root.refreshHistory()
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 6
            Label { color: Theme.dim; text: qsTr("%1 Dateien, die neueste oben").arg(root.history.length) }
            ListView {
                id: historyList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: root.history
                spacing: 2
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    width: historyList.width - 12
                    spacing: 10
                    Label { text: modelData.name; color: Theme.text; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    Label {
                        color: Theme.dim
                        font.family: Fonts.mono
                        text: new Date(modelData.modified * 1000).toISOString().substring(0, 16).replace("T", " ") + " UTC"
                    }
                    Label {
                        color: Theme.dim
                        Layout.preferredWidth: 70
                        horizontalAlignment: Text.AlignRight
                        text: Theme.num((modelData.size / 1000), 1) + " kB"
                    }
                    Button { text: "Show"; onClicked: root.openFile(modelData.name) }
                }
                Label {
                    anchors.centerIn: parent
                    visible: historyList.count === 0
                    color: Theme.dim
                    text: qsTr("Noch nichts abgelegt.")
                }
            }
        }
    }

    // -- Window: a single file -------------------------------------------------
    SideWindow {
        id: viewer
        objectName: "mmViewer"
        property var file: ({})
        readonly property bool bulletin: file.kind === "bulletin"
        title: qsTr("Multimedia-Bake") + " - " + (file.name || "")
        width: 900
        height: 700
        color: bulletin ? "white" : Theme.window
        function show(result) {
            file = result
            visible = true
            raise()
            requestActivate()
            if (web.item) {
                web.item.showFile()
            }
        }
        // A web view as in PlutoTRX: .blt and HTML as a page, sanitised and with a
        // guard in front that blocks any further loading (mm_page.cpp). Created
        // only when first shown.
        Loader {
            id: web
            anchors.fill: parent
            active: viewer.visible
            sourceComponent: WebEngineView {
                function showFile() {
                    loadHtml(viewer.file.html || "", "about:blank")
                }
                Component.onCompleted: showFile()
                settings.javascriptEnabled: false
                settings.localContentCanAccessRemoteUrls: false
                settings.localContentCanAccessFileUrls: false
                // Do not follow links from the beacon in the window: open them in the system browser.
                onNavigationRequested: function (request) {
                    if (request.navigationType === WebEngineNavigationRequest.LinkClickedNavigation) {
                        request.reject()
                        Qt.openUrlExternally(request.url)
                    }
                }
            }
        }
    }

    // -- Window: qo100info.html live (as in PlutoTRX) ----------------------------
    // The page comes from the HSModem counterpart on 127.0.0.1 and gets spots,
    // skimmer, spectra and bulletins from there. Only it may run scripts.
    SideWindow {
        id: liveWindow
        objectName: "mmLiveWindow"
        property string url: ""
        title: "QO-100 Info"
        width: 1280
        height: 900
        color: "white"
        function show(target) {
            url = target
            visible = true
            raise()
            requestActivate()
            if (liveWeb.item) {
                liveWeb.item.url = target
            }
        }
        Loader {
            id: liveWeb
            anchors.fill: parent
            active: liveWindow.visible
            sourceComponent: WebEngineView {
                url: liveWindow.url
                settings.localContentCanAccessFileUrls: false
                onNavigationRequested: function (request) {
                    // Only our own page; everything else in the system browser.
                    if (!String(request.url).startsWith("http://127.0.0.1:")) {
                        request.reject()
                        Qt.openUrlExternally(request.url)
                    }
                }
            }
        }
    }
}
