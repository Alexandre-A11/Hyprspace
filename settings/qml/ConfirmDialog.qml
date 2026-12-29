import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Popup {
    id: dialog
    property string title: ""
    property string message: ""
    property string cancelText: ""
    property string acceptText: ""
    signal accepted()

    modal: true
    focus: true
    anchors.centerIn: parent
    width: Math.min(420, parent ? parent.width - 48 : 420)
    padding: 20
    onOpened: cancel.forceActiveFocus()
    background: Rectangle { radius: 12; color: Theme.base; border.color: Theme.line }
    Overlay.modal: Rectangle { color: "#99060a14" }
    contentItem: ColumnLayout {
        spacing: 12
        HText { text: dialog.title; font.pixelSize: 17; font.weight: Font.DemiBold; Layout.fillWidth: true }
        HText { text: dialog.message; color: Theme.secondary; Layout.fillWidth: true }
        RowLayout {
            Layout.topMargin: 6
            Item { Layout.fillWidth: true }
            HButton { id: cancel; objectName: "dialogCancel"; text: dialog.cancelText; onClicked: dialog.close() }
            HButton { objectName: "dialogAccept"; text: dialog.acceptText; primary: true; onClicked: { dialog.close(); dialog.accepted() } }
        }
    }
}
