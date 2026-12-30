// Renders the section icons from src/app/icons/*.svg to PNG (16, 32 and 48 px).
// The PNGs are built into the program, so the Pi needs no Qt SVG package.
// Usage from the repository root folder:
//     C:\Qt\6.8.3\msvc2022_64\bin\qml.exe tools\render_icons.qml
import QtQuick
import QtQuick.Window

Window {
    id: root
    width: 64; height: 64
    visible: true
    color: "transparent"
    readonly property var names: ["audio", "beacon_sync", "detail", "freedv", "memory", "mm_beacon",
        "receive", "s_plot", "transmit", "tune", "voice_keyer", "waterfall", "recording", "transcription", "user", "hamdrm", "alt_modem", "cw"]
    readonly property var scales: [1, 2, 3]
    readonly property url dir: Qt.resolvedUrl("../src/app/icons/")
    property int job: 0

    Item {
        id: canvas
        width: 16 * root.scales[root.job % 3]
        height: width
        Image {
            id: img
            anchors.fill: parent
            sourceSize.width: canvas.width
            sourceSize.height: canvas.height
            smooth: true
            source: root.dir + root.names[Math.floor(root.job / 3)] + ".svg"
            onStatusChanged: if (status === Image.Ready) grabTimer.restart()
        }
    }
    Timer {
        id: grabTimer
        interval: 50
        onTriggered: canvas.grabToImage(result => {
            const s = root.scales[root.job % 3]
            const name = root.names[Math.floor(root.job / 3)] + (s > 1 ? "@" + s + "x" : "") + ".png"
            const path = decodeURIComponent(root.dir.toString().replace(/^file:\/\/\/?/, "")) + name
            if (!result.saveToFile(path))
                console.error("nicht gespeichert:", path)
            if (root.job + 1 >= root.names.length * 3)
                Qt.quit()
            else
                root.job++
        })
    }
}
