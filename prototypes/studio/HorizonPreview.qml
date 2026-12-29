import QtQuick
import QtQuick.Controls.Basic

Item {
    id: root
    required property var model
    property bool scene: false
    property int selected: 0
    readonly property real gap: model.values[3] < 0 ? 12 : model.values[3]
    readonly property int count: model.values[5] ? 4 : 3
    readonly property real tileWidth: (width - 2 * 18 - (count - 1) * gap) / count
    readonly property real tileHeight: Math.min(height - 36, tileWidth * 0.78, 190) * (model.values[0] / 420)
    readonly property real stripHeight: tileHeight + 32
    readonly property real stripTop: model.values[7] ? height-stripHeight : 0
    component Landscape: Canvas {
        onPaint: {
            const c=getContext("2d")
            c.reset()
            const w=width,h=height
            c.scale(w/800,h/460)
            const sky=c.createLinearGradient(0,0,0,360)
            sky.addColorStop(0,"#233765")
            sky.addColorStop(.53,"#958bc9")
            sky.addColorStop(.84,"#f7b598")
            sky.addColorStop(1,"#f9d7ae")
            c.fillStyle=sky
            c.fillRect(0,0,800,460)
            c.fillStyle="#fff2cc"
            c.beginPath()
            c.arc(556,238,47,0,Math.PI*2)
            c.fill()
            for (let j=0;j<4;j++) {
                c.fillStyle=["#807fb3","#515783","#313d69","#172341"][j]
                c.beginPath()
                c.moveTo(0,460)
                for (let i=0;i<=800;i+=4) {
                    const y=245+46*j + 36*Math.sin(i*.009+3*j) + 12*Math.cos(.027*i+j) + 5*Math.cos(.05*i) + 2*Math.sin(.23*i)
                    c.lineTo(i,y)
                }
                c.lineTo(800,460)
                c.fill()
            }
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
    }

    Rectangle { anchors.fill: parent; color: "#202a41"; radius: 10; visible: !root.scene }
    Landscape { anchors.fill: parent; visible: root.scene }
    Rectangle {
        visible: root.scene
        width: parent.width
        y: root.stripTop
        height: root.stripHeight
        color: "#dd11192b"
    }
    Repeater {
        model: root.count
        delegate: AbstractButton {
            id: tile
            required property int index
            readonly property bool empty: index===3
            x: 18 + index * (width + root.gap)
            y: root.stripTop+16
            width: root.tileWidth
            height: root.tileHeight
            Accessible.name: root.model.t("Área ", "Workspace ")+(index+1)
            onClicked: {
                root.selected=index
                root.model.go(1)
            }
            background: Rectangle {
                radius: root.model.values[1]*.55
                color: "#303e59"
                border.width: tile.activeFocus ? 3 : tile.hovered ? root.model.values[6] : tile.index===root.selected ? 3 : 1
                border.color: tile.activeFocus || tile.hovered ? "#84ceff" : tile.index===root.selected ? "#cebaff" : "#72819e"
            }
            contentItem: Item {
                anchors.fill: parent
                anchors.margins: 6
                Landscape { anchors.fill: parent; visible: !tile.empty }
                Repeater {
                    model: tile.empty ? 0 : tile.index===2 ? 1 : 2
                    delegate: Rectangle {
                        required property int index
                        readonly property bool editor: tile.index===0 && index===0
                        x: index===0 ? 6 : parent.width*.57
                        y: 6
                        width: tile.index===2 ? parent.width-12 : index===0 ? parent.width*.57-10 : parent.width*.43-6
                        height: Math.max(15,parent.height-12)
                        radius: 4
                        color: editor ? "#141d31" : index===0 ? "#edf0ff" : "#24314b"
                        opacity: root.model.values[2]/100
                        clip: true
                        Rectangle { x: 5; y: 6; width: 4; height: 4; radius: 2; color: "#c79bea" }
                        Repeater {
                            model: 8
                            delegate: Rectangle {
                                required property int index
                                x: 6+(index%3===0 ? 0 : 5)
                                y: 16+index*7
                                height: 2.5
                                radius: 1
                                width: Math.max(0,(parent.width-16)*[.7,.95,.5,.8][index%4])
                                color: editor ? ["#b099ea","#70bddd","#608197"][index%3] : "#8da2c8"
                            }
                        }
                    }
                }
                Text { anchors.centerIn: parent; visible: tile.empty; text: "+"; font.pixelSize: 24; color: "#dde5f8" }
            }
            Rectangle {
                z: 3
                visible: root.model.values[4] && !tile.empty
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 7
                color: "#ed11182a"
                radius: 4
                width: 26
                height: 20
                Text { anchors.centerIn: parent; color: "white"; text: tile.index+1; font.pixelSize: 12 }
            }
        }
    }
}
