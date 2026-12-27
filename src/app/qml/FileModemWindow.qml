// The picture of a file modem in large, in a window of its own. It follows the panel: the
// picture that is arriving, the last one or the one chosen in the list. Closing it does
// not end the reception.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import StyxMTR

SideWindow {
    id: root
    objectName: root.prefix + "Window"
    required property var modem
    required property string prefix // of the object names and the settings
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
        category: "ui/" + root.prefix + "Window"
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

    FileModemPicture {
        anchors.fill: parent
        anchors.margins: 10
        modem: root.modem
        prefix: root.prefix
    }
}
