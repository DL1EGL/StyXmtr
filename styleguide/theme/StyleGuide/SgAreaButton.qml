// Area button: icon 16 x 16 (tinted in the text colour), text 12 px,
// checkable, highlighted when open. Width 120 (button bar) or
// Layout.fillWidth (sidebar, two columns with spacing 6/4).
import QtQuick
import QtQuick.Controls

Button {
    font.pixelSize: 12
    icon.width: Theme.iconSize
    icon.height: Theme.iconSize
    icon.color: palette.buttonText
    checkable: true
    highlighted: checked
}
