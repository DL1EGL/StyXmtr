// Main window with the StyXmtr palette (Main.qml:83-95). The program sets the
// Fusion style itself: QQuickStyle::setStyle("Fusion") before loading.
import QtQuick
import QtQuick.Controls

ApplicationWindow {
    color: Theme.window
    palette.window: Theme.window
    palette.windowText: Theme.text
    palette.base: Theme.field
    palette.alternateBase: Theme.pane
    palette.text: Theme.text
    palette.button: Theme.button
    palette.buttonText: Theme.text
    palette.highlight: Theme.highlight
    palette.highlightedText: Theme.highlightText
    palette.mid: Theme.border
    palette.dark: Theme.shadow
    palette.light: Theme.light
    palette.placeholderText: Theme.placeholder
}
