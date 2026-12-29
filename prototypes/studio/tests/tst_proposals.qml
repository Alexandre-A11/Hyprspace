import QtQuick
import QtTest
import ".."

Item {
    id: host
    width: 1180; height: 760
    StudioConcept { id: app; anchors.fill: parent }
    TestCase {
        name: "Concepts"
        when: windowShown
        function test_workflow() {
            keyClick(Qt.Key_K,Qt.ControlModifier)
            tryVerify(() => findChild(app,"search").activeFocus)
            app.go(0)
            app.sample()
            compare(app.changes.length,3)
            app.review()
            compare(app.results.length,3)
            app.applyDemo()
            compare(app.changes.length,0)
            app.undoDemo()
            compare(app.values,app.start)
            for (const term of ["opacidade","transparencia","opacity","workspaceWindowOpacity"]) {
                findChild(app,"search").text=term
                compare(app.results,[2])
            }
            app.go(0)
            app.restore()
            compare(app.values,app.defaults)
            app.discard()
            compare(app.values,app.start)
        }
        function checkLabels(item) {
            if (!item.visible) return
            if (item.paintedWidth !== undefined && item.text) {
                verify(item.paintedWidth <= item.width+1, item.text+" width "+item.paintedWidth+"/"+item.width)
                verify(item.paintedHeight <= item.height+1, item.text+" height "+item.paintedHeight+"/"+item.height)
                const pos=item.mapToItem(app,0,0)
                verify(pos.x >= -1 && pos.x+item.width <= app.width+1,item.text+" outside viewport")
            }
            for (const child of item.children) checkLabels(child)
        }
        function test_layout() {
            app.sample()
            app.technical=true
            for (const isScene of [false,true]) {
                app.scene=isScene
                app.dark=!isScene
                for(const size of [[850,600],[944,1034],[1280,720],[1920,1080]]) {
                    host.width=size[0]
                    host.height=size[1]
                    wait(30)
                    compare(app.width,size[0])
                    compare(app.height,size[1])
                    for(const language of [true,false]) {
                        app.pt=language
                        for(let page=0;page<4;page++) {
                            if (page===3) app.review()
                            else app.go(page)
                            wait(60)
                            verify(app.results.length>=2)
                            checkLabels(app)
                        }
                    }
                }
            }
        }
    }
}
