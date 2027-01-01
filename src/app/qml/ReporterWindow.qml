// StyXmtr-Reporter: who listens where on QO-100. One window per program (in Main.qml),
// opened from the settings. The list is fetched only while the window is open, also
// without reporting. A double-click on a row tunes there, a click on a heading sorts.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

SideWindow {
    id: root
    objectName: "reporterWindow"
    required property var radio
    readonly property var reporter: radio.reporter
    signal stationChosen(var station)
    title: "StyXmtr-Reporter"
    width: 560
    height: 480
    minimumWidth: 480
    minimumHeight: 240

    function open() {
        root.show()
        root.raise()
        root.requestActivate()
    }

    Settings {
        id: place
        category: "ui/reporterWindow"
        property int x: -1
        property int y: -1
        property int width: 560
        property int height: 480
    }
    Component.onCompleted: {
        width = place.width
        height = place.height
        if (place.x >= 0 && place.y >= 0) {
            x = place.x
            y = place.y
        }
    }
    onVisibleChanged: {
        root.reporter.setWatching(visible)
        if (visible)
            return
        place.x = x
        place.y = y
        place.width = width
        place.height = height
    }

    // Newest first, as the list comes. Equal values stay in that order.
    property string sortKey: "utc"
    property bool sortUp: false
    readonly property var rows: {
        const key = root.sortKey
        const sign = root.sortUp ? 1 : -1
        return root.reporter.stations.slice().sort((a, b) => a[key] < b[key] ? -sign : a[key] > b[key] ? sign : 0)
    }
    // A new list must not scroll away from what one is reading.
    onRowsChanged: {
        const at = list.contentY
        list.model = rows
        list.contentY = Math.max(0, Math.min(at, list.contentHeight - list.height))
    }
    function sortBy(key) {
        if (root.sortKey === key) {
            root.sortUp = !root.sortUp
        } else {
            root.sortKey = key
            root.sortUp = key !== "utc" // the time starts with the newest
        }
    }
    // The own callsign as the website shows it, without the suffix of QTOC.
    readonly property string ownCall: root.radio.txCallsign.split("-")[0]
    readonly property bool canTune: root.radio.connected && !(root.radio.transmit && root.radio.transmit.onAir)

    readonly property string stateText: {
        const at = isNaN(root.reporter.listedAt) ? "" : root.reporter.listedAt.toISOString().slice(11, 16)
        switch (root.reporter.listState) {
        case "ok": return list.count === 1 ? qsTr("Stand %1 UTC, 1 Station").arg(at)
                                           : qsTr("Stand %1 UTC, %2 Stationen").arg(at).arg(list.count)
        case "offline": return at === "" ? qsTr("Keine Verbindung zum Server")
                                         : qsTr("Keine Verbindung zum Server, Stand %1 UTC").arg(at)
        case "http": return at === "" ? qsTr("Der Server antwortet nicht wie erwartet")
                                      : qsTr("Der Server antwortet nicht wie erwartet, Stand %1 UTC").arg(at)
        default: return qsTr("Liste wird geholt …")
        }
    }

    component Heading: Label {
        id: heading
        required property string key
        objectName: "reporterHead_" + key
        color: Theme.dim
        text: title + (root.sortKey === key ? (root.sortUp ? " ▴" : " ▾") : "")
        property string title
        TapHandler { onTapped: root.sortBy(heading.key) }
    }
    TextMetrics { id: dateMetrics; font.family: Fonts.mono; text: "00.00.0000" }
    TextMetrics { id: khzMetrics; font.family: Fonts.mono; text: "10 489 999,999" }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6

        RowLayout {
            spacing: 8
            Label { text: qsTr("Meldungen der letzten"); color: Theme.dim }
            ComboBox {
                objectName: "reporterMinutes"
                readonly property var values: [5, 10, 15, 30, 60]
                implicitWidth: 120
                model: values.map(m => qsTr("%1 min").arg(m))
                currentIndex: values.indexOf(root.reporter.minutes)
                onActivated: index => root.reporter.minutes = values[index]
            }
        }

        RowLayout {
            spacing: 10
            Heading { key: "utc"; title: qsTr("Datum"); Layout.preferredWidth: dateMetrics.width }
            Label { text: "UTC"; color: Theme.dim; Layout.preferredWidth: 50 }
            Heading { key: "hz"; title: "kHz"; Layout.preferredWidth: khzMetrics.width; horizontalAlignment: Text.AlignRight }
            Heading { key: "call"; title: qsTr("Rufzeichen"); Layout.fillWidth: true }
            Heading { key: "mode"; title: qsTr("Modus"); Layout.preferredWidth: 70 }
            Item { Layout.preferredWidth: 14 } // over the scroll bar
        }

        ListView {
            id: list
            objectName: "reporterList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                Component.onCompleted: implicitWidth = 2 * implicitWidth
            }
            delegate: Item {
                id: row
                required property var modelData
                readonly property string stamp: modelData.utc.toISOString()
                readonly property bool own: modelData.call === root.ownCall
                objectName: "reporterRow_" + modelData.call
                width: ListView.view.width - 24
                height: 20
                TapHandler {
                    enabled: root.canTune
                    onDoubleTapped: root.stationChosen(row.modelData)
                }
                RowLayout {
                    anchors.fill: parent
                    spacing: 10
                    Label {
                        text: row.stamp.slice(8, 10) + "." + row.stamp.slice(5, 7) + "." + row.stamp.slice(0, 4)
                        color: Theme.dim; font.family: Fonts.mono
                        Layout.preferredWidth: dateMetrics.width
                    }
                    Label {
                        text: row.stamp.slice(11, 16)
                        color: Theme.text; font.family: Fonts.mono
                        Layout.preferredWidth: 50
                    }
                    Label {
                        text: Theme.freq(row.modelData.hz / 1000, 3)
                        color: Theme.text; font.family: Fonts.mono
                        Layout.preferredWidth: khzMetrics.width
                        horizontalAlignment: Text.AlignRight
                    }
                    // The own row stands out: the report has arrived.
                    Label {
                        text: row.modelData.call
                        textFormat: Text.PlainText
                        color: row.own ? Theme.accent : Theme.text
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: row.modelData.mode
                        textFormat: Text.PlainText
                        color: Theme.text
                        Layout.preferredWidth: 70
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: list.count === 0 && root.reporter.listState === "ok"
                color: Theme.dim
                text: qsTr("In dieser Zeit hat niemand gemeldet.")
            }
        }

        Label {
            objectName: "reporterListState"
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: ["offline", "http"].indexOf(root.reporter.listState) >= 0 ? Theme.warn : Theme.dim
            text: root.stateText
        }
    }
}
