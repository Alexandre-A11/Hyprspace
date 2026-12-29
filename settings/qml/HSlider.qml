import QtQuick
import QtQuick.Controls.Basic

Slider {
    id: slider
    focusPolicy: Qt.StrongFocus
    implicitHeight: 32
    opacity: enabled ? 1 : 0.45
    snapMode: Slider.SnapAlways
    background: Rectangle {
        x: slider.leftPadding
        y: (slider.height - height) / 2
        width: slider.availableWidth
        height: 4
        radius: 2
        color: Theme.edge
        Rectangle { width: slider.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
    }
    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: (slider.height - height) / 2
        width: 16; height: 16; radius: 8
        color: Theme.accent
        border.width: slider.visualFocus ? 3 : 0
        border.color: Theme.focus
        scale: slider.pressed ? 1.15 : 1
    }
}
