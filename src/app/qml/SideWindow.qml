// A window of its own next to the main window (MM beacon, transcription;
// DESIGN.md 4.3): the palette of the program like the settings window. A plain
// Window gets the light Fusion palette, its buttons come out light in the dark
// theme.
import QtQuick
import QtQuick.Controls
import StyxMTR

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
