import QtQuick
import QtQuick.Controls.Basic

// Vertical page scroller with a visible, theme-aware bar.
ScrollView {
    id: view
    clip: true
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ScrollBar.vertical: ScrollBar {
        parent: view
        x: view.width - width
        height: view.height
        padding: 3
        policy: view.contentHeight > view.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        contentItem: Rectangle {
            implicitWidth: 5
            radius: 3
            color: Theme.edge
            opacity: parent.pressed || parent.hovered ? 0.9 : 0.5
        }
    }
    // Keyboard focus always stays in view.
    readonly property Item focused: Window.activeFocusItem
    onFocusedChanged: {
        for (let i = focused; i; i = i.parent)
            if (i === contentItem.contentItem) {
                const margin = 12
                const top = focused.mapToItem(contentItem.contentItem, 0, 0).y
                const lowest = Math.max(0, contentHeight - height)
                if (top - margin < contentItem.contentY)
                    contentItem.contentY = Math.max(0, top - margin)
                else if (top + focused.height + margin > contentItem.contentY + height)
                    contentItem.contentY = Math.min(lowest, top + focused.height + margin - height)
                return
            }
    }
    function toTop() { contentItem.contentY = 0 }
}
