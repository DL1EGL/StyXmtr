// StyleGallery: window with the StyXmtr palette. Page "main" rebuilds the
// main window (for pixel comparison with the original), page
// "components" shows every building block in every state.
import QtQuick
import QtQuick.Controls
import StyleGuide

SgWindow {
    id: window
    property string themeChoice: "dunkel"
    property string page: "components"
    property int scrollY: 0
    visible: true
    title: "StyleGallery " + (Theme.dark ? "dunkel" : "hell")
    Component.onCompleted: Theme.choice = themeChoice
    onThemeChoiceChanged: Theme.choice = themeChoice

    Loader {
        id: pageLoader
        anchors.fill: parent
        source: window.page === "main" ? "PageMain.qml" : "PageComponents.qml"
        onLoaded: if (item.contentItem) scrollTimer.start()
    }
    // Scroll only once the page knows its height.
    Timer {
        id: scrollTimer
        interval: 300
        onTriggered: pageLoader.item.contentItem.contentY = window.scrollY
    }
}
