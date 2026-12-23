// Digital SSTV: the picture in large, in a window of its own (requested by the
// author, 23 Dec 2026). It follows the panel: the picture that is arriving, the
// last one or the one chosen in the list. Closing it does not end the reception.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

SideWindow {
    id: root
    objectName: "hamdrmWindow"
    required property var hamdrm
    title: "HamDRM"
    width: 820
    height: 560
    minimumWidth: 480
    minimumHeight: 240

    function open() {
        root.show()
        root.raise()
        root.requestActivate()
    }

    Settings {
        id: place
        category: "ui/hamdrmWindow"
        property int x: -1
        property int y: -1
        property int width: 820
        property int height: 560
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
        if (visible)
            return
        place.x = x
        place.y = y
        place.width = width
        place.height = height
    }

    HamDrmPicture {
        anchors.fill: parent
        anchors.margins: 10
        hamdrm: root.hamdrm
    }
}
