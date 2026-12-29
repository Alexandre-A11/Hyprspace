import QtQuick
import QtQuick.Controls.Basic
import "Strings.js" as Strings

// Simulated monitor with the overview strip, drawn to scale from the draft with the
// plugin's own layout rules. Synthetic content only: it never reads the desktop.
// Blur, animations and dragging are not simulated.
Item {
    id: preview

    required property var studio
    property int selected: 0
    signal workspaceChosen()

    readonly property real screenWidth: studio.monitor.width
    readonly property real screenHeight: studio.monitor.height
    // Zoom out when the panel would not leave some desktop visible.
    readonly property real zoom: Math.min(width / screenWidth, (height - 18) / Math.max(1, n("panelHeight")))

    function n(key) { return Number(studio.val(key)) }
    function on(key) { return n(key) !== 0 }
    function tone(key) { return Strings.colorText(studio.val(key)) }
    function spacing(key) { return Math.max(0, n(key) < 0 ? n("workspaceMargin") : n(key)) }
    function borderSize(key) { return Math.max(0, n(key) < 0 ? n("workspaceBorderSize") : n(key)) }

    readonly property bool labelled: on("workspaceLabelMode")
    readonly property int labelPosition: n("workspaceLabelPosition")
    readonly property real labelReserve: !labelled || labelPosition === 1 ? 0
        : Math.ceil(n("workspaceLabelFontSize") * 1.6 + 2 * n("workspaceLabelPadding") + 4)
    readonly property real available: Math.max(0, n("panelHeight") - 2 * spacing("panelPaddingY") - labelReserve)
    readonly property real tileHeight: n("workspaceHeight") <= 0 ? available : Math.min(n("workspaceHeight"), available)
    readonly property real tileWidth: tileHeight * screenWidth / screenHeight
    readonly property real gap: spacing("workspaceGap")
    readonly property int count: on("showNewWorkspace") ? 4 : 3
    readonly property real groupWidth: count * tileWidth + (count - 1) * gap
    readonly property real firstX: on("centerAligned") ? (screenWidth - groupWidth) / 2 : spacing("panelPaddingX")
    readonly property real tileY: (n("panelHeight") - tileHeight - labelReserve) / 2
                                  + (labelled && labelPosition === 0 ? labelReserve : 0)

    // Painted once at a fixed size and scaled, so dragging a slider only moves textures.
    component Landscape: Item {
        id: landscape
        property real radius: 0
        property int resolution: 480
        Canvas {
            // Coarse steps (under a pixel on screen) keep resizing from repainting every frame.
            readonly property int corner: 4 * Math.round(landscape.radius / Math.max(0.01, scale) / 4)
            width: landscape.resolution
            height: Math.round(landscape.resolution * preview.screenHeight / preview.screenWidth)
            scale: landscape.width / width
            transformOrigin: Item.TopLeft
            onCornerChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                if (corner > 0) {
                    c.beginPath()
                    c.roundedRect(0, 0, width, height, corner, corner)
                    c.clip()
                }
                c.scale(width / 800, height / 460)
                const sky = c.createLinearGradient(0, 0, 0, 360)
                sky.addColorStop(0, "#233765")
                sky.addColorStop(.53, "#958bc9")
                sky.addColorStop(.84, "#f7b598")
                sky.addColorStop(1, "#f9d7ae")
                c.fillStyle = sky
                c.fillRect(0, 0, 800, 460)
                c.fillStyle = "#fff2cc"
                c.beginPath()
                c.arc(556, 238, 47, 0, Math.PI * 2)
                c.fill()
                for (let j = 0; j < 4; j++) {
                    c.fillStyle = ["#807fb3", "#515783", "#313d69", "#172341"][j]
                    c.beginPath()
                    c.moveTo(0, 460)
                    for (let i = 0; i <= 800; i += 10)
                        c.lineTo(i, 245 + 46 * j + 36 * Math.sin(i * .009 + 3 * j) + 12 * Math.cos(.027 * i + j) + 5 * Math.cos(.05 * i))
                    c.lineTo(800, 460)
                    c.fill()
                }
            }
        }
    }

    Rectangle { anchors.fill: parent; radius: 10; color: Theme.panel; border.color: Theme.line }

    Item {
        id: screen
        width: Math.min(parent.width, preview.screenWidth * preview.zoom)
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        clip: true

        Landscape {
            resolution: 1280
            width: parent.width
            height: width * preview.screenHeight / preview.screenWidth
            y: preview.on("onBottom") ? parent.height - height : 0
        }

        Item {
            id: panel
            readonly property real z_: preview.zoom
            y: preview.on("onBottom") ? parent.height - height : 0
            width: parent.width
            height: preview.n("panelHeight") * z_

            Rectangle {
                anchors.fill: parent
                radius: preview.n("panelRounding") * panel.z_
                color: preview.tone("panelColor")
                opacity: preview.n("panelOpacity")
            }
            Rectangle {
                visible: preview.on("panelBorderWidth")
                width: parent.width
                height: Math.max(1, preview.n("panelBorderWidth") * panel.z_)
                y: preview.on("onBottom") ? 0 : parent.height - height
                color: preview.tone("panelBorderColor")
            }

            Repeater {
                model: preview.count
                delegate: AbstractButton {
                    id: tile
                    required property int index
                    readonly property bool empty: index === 3
                    readonly property bool current: index === preview.selected
                    readonly property bool lit: hovered || visualFocus
                    readonly property real radius: preview.n("workspaceRounding") * panel.z_
                    readonly property real line: panel.z_ * (hovered && preview.n("workspaceHoverBorderSize") > 0 ? preview.n("workspaceHoverBorderSize")
                                                 : preview.borderSize(current ? "workspaceActiveBorderSize" : "workspaceInactiveBorderSize"))
                    readonly property color lineColor: hovered ? preview.tone("workspaceHoverBorder")
                                                       : preview.tone(current ? "workspaceActiveBorder" : "workspaceInactiveBorder")

                    objectName: "previewTile:" + index
                    visible: !current || preview.on("drawActiveWorkspace")
                    x: (preview.firstX + index * (preview.tileWidth + preview.gap)) * panel.z_
                    y: preview.tileY * panel.z_
                    width: preview.tileWidth * panel.z_
                    height: preview.tileHeight * panel.z_
                    Accessible.name: preview.studio.t("Área de trabalho ", "Workspace ") + (index + 1)
                    onClicked: { preview.selected = index; preview.workspaceChosen() }

                    background: Rectangle { radius: tile.radius; color: tile.empty ? "#33ffffff" : "transparent" }
                    contentItem: Item {
                        Item {
                            anchors.fill: parent
                            clip: true
                            Landscape {
                                anchors.fill: parent
                                radius: Math.min(tile.radius, height / 2)
                                visible: !preview.on("hideBackgroundLayers")
                                opacity: preview.n("workspaceWallpaperOpacity")
                            }
                            Repeater {
                                model: tile.empty ? 0 : tile.index === 2 ? 1 : 2
                                delegate: Rectangle {
                                    id: win
                                    required property int index
                                    readonly property real edge: parent.height * .06
                                    readonly property bool darkWindow: tile.index === 0 || index === 1
                                    x: index === 0 ? edge : parent.width * .56
                                    y: edge
                                    width: tile.index === 2 ? parent.width - 2 * edge : index === 0 ? parent.width * .56 - 2 * edge : parent.width * .44 - edge
                                    height: parent.height - 2 * edge
                                    radius: preview.n("windowRounding") * panel.z_
                                    color: darkWindow ? "#1b2438" : "#edf0ff"
                                    opacity: preview.n("workspaceWindowOpacity")
                                    clip: true
                                    Repeater {
                                        model: 7
                                        delegate: Rectangle {
                                            required property int index
                                            x: win.width * (index % 3 === 0 ? .08 : .14)
                                            y: win.height * (.14 + index * .11)
                                            width: win.width * [.5, .7, .36, .6][index % 4]
                                            height: Math.max(1.5, win.height * .022)
                                            radius: 1
                                            color: win.darkWindow ? ["#b099ea", "#70bddd", "#608197"][index % 3] : "#8da2c8"
                                        }
                                    }
                                }
                            }
                        }
                        // The plugin draws borders outside the thumbnail.
                        Rectangle {
                            objectName: "previewBorder:" + tile.index
                            anchors.fill: parent
                            anchors.margins: -border.width
                            radius: tile.radius > 0 ? tile.radius + border.width : 0
                            color: "transparent"
                            border.width: tile.visualFocus ? 3 : tile.line
                            border.color: tile.visualFocus ? Theme.focus : tile.lineColor
                        }
                        HText { anchors.centerIn: parent; visible: tile.empty; text: "+"; font.pixelSize: 22; color: "#f2f4ff" }
                    }
                    HText {
                        visible: preview.labelled
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: preview.labelPosition === 0 ? -height - 2 * panel.z_ - pad
                           : preview.labelPosition === 1 ? parent.height - height - pad - 4 * panel.z_
                           : parent.height + 2 * panel.z_ + pad
                        readonly property real pad: preview.n("workspaceLabelPadding") * panel.z_
                        readonly property string number: String(tile.index + 1)
                        readonly property string title: preview.studio.t(["Código", "Web", "Notas", "4"][tile.index], ["Code", "Web", "Notes", "4"][tile.index])
                        text: preview.n("workspaceLabelMode") === 1 || tile.empty ? number
                              : preview.n("workspaceLabelMode") === 2 ? title : number + " - " + title
                        wrapMode: Text.NoWrap
                        font.pixelSize: Math.max(8, preview.n("workspaceLabelFontSize") * panel.z_)
                        color: preview.tone(tile.hovered ? "workspaceLabelHoverColor" : tile.current ? "workspaceLabelActiveColor" : "workspaceLabelColor")
                    }
                }
            }
        }
    }
}
