import QtQuick
import QtQuick.Controls.Basic

Switch {
    id: control
    focusPolicy: Qt.StrongFocus
    padding: 4
    implicitWidth: text === "" ? indicator.implicitWidth + 2 * padding : contentItem.implicitWidth + 2 * padding
    implicitHeight: 32
    spacing: 10
    opacity: enabled ? 1 : 0.45
    indicator: Rectangle {
        x: control.text === "" ? control.leftPadding : control.width - width - control.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: 40
        implicitHeight: 22
        radius: 11
        color: control.checked ? Theme.accent : "transparent"
        border.width: control.visualFocus ? 3 : control.checked ? 0 : 2
        border.color: control.visualFocus ? Theme.focus : Theme.edge
        Rectangle {
            width: 14; height: 14; radius: 7
            anchors.verticalCenter: parent.verticalCenter
            x: control.checked ? parent.width - width - 4 : 4
            color: control.checked ? Theme.accentInk : Theme.edge
            Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
        }
    }
    contentItem: HText {
        visible: control.text !== ""
        rightPadding: visible ? control.indicator.width + control.spacing : 0
        text: control.text
        font.pixelSize: Theme.help
        wrapMode: Text.NoWrap
    }
}
