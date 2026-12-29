import QtQuick
import QtQuick.Controls.Basic

Button {
    id: button

    property bool primary: false
    property bool quiet: false   // no surface until hovered
    property bool marked: false  // current choice
    property bool alignLeft: false
    property string glyph: ""
    property string tip: ""

    focusPolicy: Qt.StrongFocus
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    horizontalPadding: 12
    verticalPadding: 8
    implicitHeight: 36
    opacity: enabled ? 1 : 0.45

    ToolTip {
        visible: button.tip !== "" && (button.hovered || button.visualFocus)
        delay: 500
        margins: 8
        padding: 8
        contentItem: HText { text: button.tip; font.pixelSize: Theme.caption }
        background: Rectangle { radius: 6; color: Theme.panel; border.color: Theme.edge }
    }

    contentItem: Row {
        spacing: 10
        leftPadding: button.alignLeft ? 0 : Math.max(0, (button.availableWidth - content.width) / 2)
        Row {
            id: content
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                visible: button.glyph !== ""
                name: button.glyph
                color: label.color
            }
            HText {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                visible: button.text !== ""
                text: button.text
                wrapMode: Text.NoWrap
                font.pixelSize: Theme.help
                font.weight: button.primary || button.marked ? Font.DemiBold : Font.Medium
                color: button.primary ? Theme.accentInk : button.marked ? Theme.accent : Theme.ink
            }
        }
    }
    background: Rectangle {
        radius: Theme.radius
        color: button.primary ? Theme.accent
             : button.marked || (button.hovered && button.enabled) ? Theme.selected
             : button.quiet ? "transparent" : Theme.panel
        border.width: button.visualFocus ? 2 : button.primary || button.quiet || button.marked ? 0 : 1
        border.color: button.visualFocus ? Theme.focus : Theme.line
        opacity: button.down ? 0.76 : 1
    }
}
