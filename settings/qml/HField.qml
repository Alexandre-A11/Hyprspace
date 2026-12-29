import QtQuick
import QtQuick.Controls.Basic

// Single-line text entry on the page surface.
TextField {
    id: field
    signal searchRequested()

    implicitHeight: 36
    leftPadding: 12
    rightPadding: 12
    selectByMouse: true
    color: Theme.ink
    placeholderTextColor: Theme.secondary
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentInk
    font.family: Theme.family
    font.pixelSize: Theme.help
    opacity: enabled ? 1 : 0.6
    background: Rectangle {
        radius: Theme.radius
        color: Theme.panel
        border.width: field.activeFocus ? 2 : 1
        border.color: field.activeFocus ? Theme.focus : Theme.line
    }
    // Text inputs keep Ctrl+K for themselves (delete to end of line).
    Keys.onPressed: event => {
        if (event.key === Qt.Key_K && event.modifiers === Qt.ControlModifier) {
            event.accepted = true
            field.searchRequested()
        }
    }
}
