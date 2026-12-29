import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: app
    property bool scene: false
    property bool pt: true
    property bool dark: !scene
    property int page: 0
    property bool reviewing: false
    property bool technical: false
    property bool applied: false
    readonly property var start: [280,12,100,-1,true,false,3,false]
    readonly property var defaults: [250,12,100,-1,false,true,3,false]
    property var live: start.slice()
    property var values: start.slice()
    readonly property var changes: values.map((v,i)=>i).filter(i=>values[i]!==live[i])
    readonly property var categories: pt ? ["Aparência","Áreas de trabalho","Avançado"] : ["Appearance","Workspaces","Advanced"]
    readonly property var icons: ["◐","▥","≡"]
    readonly property bool narrow: width<1010
    readonly property int margin: narrow ? 16 : 28
    readonly property var rows: [
        ["Altura do painel","Panel height","Define o tamanho da faixa de miniaturas.","Sets the height of the workspace strip.","panelHeight",160,420," px","tamanho faixa altura strip size"],
        ["Cantos das áreas","Workspace corners","Arredonda os cantos das miniaturas.","Rounds the corners of workspace thumbnails.","workspaceRounding",0,32," px","curva arredondamento radius"],
        ["Opacidade das janelas","Window opacity","Mostra o fundo através das janelas.","Lets the wallpaper show through windows.","workspaceWindowOpacity",20,100,"%","transparência transparencia fade opacity"],
        ["Espaço entre áreas","Workspace gap","Automático usa a margem (12 px na prévia).","Automatic uses the margin (12 px in preview).","workspaceGap",-1,36," px","distância separação spacing gap"],
        ["Números das áreas","Workspace numbers","Identifica cada área na prévia.","Labels each workspace in the preview.","workspaceLabelMode",0,1,"","rótulo número label"],
        ["Área extra","Extra workspace","Exibe um espaço vazio no final.","Shows an empty slot at the end.","showNewWorkspace",0,1,"","novo vazio empty new"],
        ["Borda ao passar o mouse","Hover border","Realça a área sob o ponteiro.","Highlights the workspace under the pointer.","workspaceHoverBorderSize",0,10," px","hover realce pointer"],
        ["Painel na base","Bottom panel","Posiciona a faixa na parte inferior.","Places the strip at the bottom.","onBottom",0,1,"","posição embaixo inferior bottom"]
    ]
    readonly property var results: rows.map((r,i)=>i).filter(i=> {
        if (reviewing) return changes.includes(i)
        if (search.text.trim()) return normalize(rows[i].join(" ")).includes(normalize(search.text.trim()))
        return page===0 ? i<3 : page===1 ? i>=3 && i<6 : i>=6
    })
    function t(p,e) { return pt?p:e }
    function normalize(s) { return s.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g,"") }
    function label(i) { return rows[i][pt?0:1] }
    function format(i,v) {
        if (typeof v==="boolean") return v?t("Sim","On"):t("Não","Off")
        return v===-1?t("Automático","Automatic"):v+rows[i][7]
    }
    function go(p) { scroll.contentItem.contentY=0; page=p; reviewing=false; search.clear() }
    function edit(i,v) { const a=values.slice(); a[i]=v; values=a }
    function review() { scroll.contentItem.contentY=0; search.clear(); reviewing=true }
    function restore() { values=defaults.slice(); review() }
    function discard() { values=live.slice(); reviewing=false }
    function applyDemo() { live=values.slice(); applied=true; reviewing=false }
    function undoDemo() { live=start.slice(); values=start.slice(); applied=false }
    function sample() { edit(0,310); edit(2,80); edit(3,20) }
    color: theme.base
    HorizonTheme { id: theme; dark: app.dark }
    Shortcut { sequence: "Ctrl+K"; onActivated: { search.forceActiveFocus(); search.selectAll() } }
    Shortcut { sequence: "Escape"; onActivated: app.go(app.page) }

    component Copy: Text {
        font.family: theme.family
        font.pixelSize: theme.body
        color: theme.ink
        verticalAlignment: Text.AlignVCenter
        textFormat: Text.PlainText
        wrapMode: Text.WordWrap
    }
    component Action: Button {
        id: btn
        property bool primary: false
        property bool flatStyle: false
        property bool marked: false
        property bool alignLeft: false
        focusPolicy: Qt.StrongFocus
        horizontalPadding: 12
        verticalPadding: 8
        implicitHeight: 38
        font.family: theme.family
        font.pixelSize: 13
        contentItem: Copy {
            text: btn.text
            font.pixelSize: 13
            font.weight: btn.primary || btn.marked ? Font.DemiBold : Font.Medium
            color: btn.primary ? theme.accentInk : btn.marked ? theme.accent : theme.ink
            horizontalAlignment: btn.alignLeft ? Text.AlignLeft : Text.AlignHCenter
        }
        background: Rectangle {
            color: btn.primary ? theme.accent : btn.marked || btn.hovered ? theme.selected : btn.flatStyle ? "transparent" : theme.panel
            radius: theme.radius
            border.width: btn.visualFocus ? 2 : 0
            border.color: theme.focus
            opacity: btn.down ? .76 : 1
        }
    }
    component Brand: RowLayout {
        spacing: 10
        Image { source: "../../assets/brand/logo.svg"; sourceSize.width: 36; sourceSize.height: 27; Layout.alignment: Qt.AlignVCenter }
        Copy { text: "Hyprspace"; font.pixelSize: 18; font.weight: Font.DemiBold }
    }
    component Rule: Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.line }
    component Tabs: Repeater {
        model: app.categories
        delegate: Action {
            required property string modelData
            required property int index
            text: (app.scene ? "" : app.icons[index]+"    ")+modelData
            alignLeft: !app.scene
            marked: app.page===index && !app.reviewing && !search.text
            flatStyle: true
            Layout.fillWidth: !app.scene
            onClicked: app.go(index)
        }
    }
    component ViewHeader: RowLayout {
        Copy { text: app.t("Prévia simulada","Simulated preview"); color: theme.secondary; font.pixelSize: 13; font.weight: Font.Medium }
        Item { Layout.fillWidth: true }
        Copy { text: app.t("Monitor 1","Display 1"); font.pixelSize: 12; color: theme.secondary }
    }
    component Setting: ColumnLayout {
        id: setting
        required property int modelData
        readonly property int i: modelData
        readonly property var field: app.rows[i]
        readonly property var current: app.values[i]
        readonly property bool modified: app.changes.includes(i)
        readonly property bool compact: width<550 && !app.reviewing
        spacing: 8
        Rule {}
        GridLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: 6
            columns: setting.compact ? 1 : 2
            columnSpacing: 20
            rowSpacing: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Copy {
                    Layout.fillWidth: true
                    text: (setting.modified?"●  ":"")+app.label(setting.i)
                    color: setting.modified?theme.accent:theme.ink
                    font.weight: Font.DemiBold
                }
                Copy {
                    Layout.fillWidth: true
                    text: app.reviewing ? app.format(setting.i,app.live[setting.i])+"   →   "+app.format(setting.i,setting.current) : setting.field[app.pt?2:3]
                    color: theme.secondary
                    font.pixelSize: 13
                }
                Copy {
                    Layout.fillWidth: true
                    visible: app.technical && !app.reviewing
                    text: setting.field[4]
                    font.family: "monospace"
                    font.pixelSize: 12
                    color: theme.secondary
                }
            }
            RowLayout {
                Layout.fillWidth: setting.compact
                spacing: 8
                Slider {
                    id: slider
                    visible: !app.reviewing && typeof setting.current==="number"
                    Layout.preferredWidth: app.narrow ? 106 : 145
                    Layout.fillWidth: setting.compact
                    from: setting.field[5]
                    to: setting.field[6]
                    stepSize: 1
                    value: Number(setting.current)
                    onMoved: app.edit(setting.i,Math.round(value))
                    Accessible.name: app.label(setting.i)
                    background: Rectangle {
                        x: slider.leftPadding
                        y: slider.height/2-2
                        width: slider.availableWidth
                        height: 4
                        radius: 2
                        color: theme.edge
                        Rectangle { width: slider.visualPosition*parent.width; height: 4; radius: 2; color: theme.accent }
                    }
                    handle: Rectangle {
                        x: slider.leftPadding+slider.visualPosition*(slider.availableWidth-width)
                        y: (slider.height-height)/2
                        width: 16; height: 16; radius: 8
                        color: theme.accent
                        border.width: slider.visualFocus ? 3 : 0
                        border.color: theme.focus
                    }
                }
                Copy {
                    visible: !app.reviewing && typeof setting.current==="number"
                    Layout.preferredWidth: setting.current===-1 ? 88 : 62
                    text: app.format(setting.i,setting.current)
                    horizontalAlignment: Text.AlignRight
                    font.weight: Font.Medium
                }
                Action {
                    visible: !app.reviewing && typeof setting.current==="boolean"
                    text: app.format(setting.i,setting.current)
                    marked: !!setting.current
                    Accessible.name: app.label(setting.i)+" "+text
                    onClicked: app.edit(setting.i,!setting.current)
                }
                Item { Layout.fillWidth: true; visible: setting.compact && (app.reviewing || typeof setting.current==="boolean") }
                Action {
                    text: app.reviewing ? app.t("Remover","Remove") : "↺"
                    flatStyle: true
                    Accessible.name: app.reviewing ? text+" "+app.label(setting.i) : app.t("Padrão de ","Default for ")+app.label(setting.i)
                    ToolTip.visible: hovered || visualFocus
                    ToolTip.text: app.reviewing ? app.t("Remover do rascunho","Remove from draft") : app.t("Padrão · ","Default · ")+app.format(setting.i,app.defaults[setting.i])
                    onClicked: {
                        app.edit(setting.i,app.reviewing ? app.live[setting.i] : app.defaults[setting.i])
                        if (!app.changes.length) app.reviewing=false
                    }
                }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            visible: !app.scene
            Layout.preferredWidth: app.narrow?202:232
            Layout.fillHeight: true
            color: theme.panel
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 5
                Brand { Layout.leftMargin: 8; Layout.topMargin: 6 }
                Copy { text: "HORIZON   /   STUDIO"; font.letterSpacing: 1.1; color: theme.secondary; font.pixelSize: 11; Layout.leftMargin: 10; Layout.bottomMargin: 30 }
                Copy { Layout.fillWidth: true; text: app.t("PERSONALIZAR","CUSTOMIZE"); font.letterSpacing: 1; color: theme.secondary; font.pixelSize: 11; Layout.leftMargin: 12; Layout.bottomMargin: 5 }
                Tabs {}
                Item { Layout.fillHeight: true }
                Rule {}
                Action { text: app.t("Padrões da prévia","Preview defaults"); flatStyle: true; alignLeft: true; onClicked: app.restore() }
                Copy { text: app.t("Protótipo local","Local prototype"); Layout.leftMargin: 12; color: theme.secondary; font.pixelSize: 12 }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: app.margin
                Layout.topMargin: 15
                Layout.bottomMargin: 14
                spacing: 8
                Brand { visible: app.scene }
                Item { visible: app.scene; Layout.fillWidth: true }
                TextField {
                    id: search
                    objectName: "search"
                    Layout.fillWidth: !app.scene
                    Layout.preferredWidth: 315
                    Layout.minimumWidth: 180
                    implicitHeight: 39
                    leftPadding: 14
                    rightPadding: suffix.width+20
                    color: theme.ink
                    selectionColor: theme.accent
                    selectedTextColor: theme.accentInk
                    font.family: theme.family
                    font.pixelSize: 13
                    placeholderText: app.t("Buscar ajustes","Find a setting")
                    placeholderTextColor: theme.secondary
                    onTextEdited: { scroll.contentItem.contentY=0; app.reviewing=false }
                    background: Rectangle { radius: theme.radius; color: theme.panel; border.color: search.activeFocus?theme.focus:theme.line; border.width: search.activeFocus?2:1 }
                    Copy { id: suffix; text: "Ctrl K"; visible: !search.text; color: theme.secondary; anchors.right: parent.right; anchors.rightMargin: 13; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 12 }
                }
                Item { visible: !app.scene; Layout.fillWidth: true; Layout.preferredWidth: 80 }
                Action { text: app.dark ? app.t("Claro","Light") : app.t("Escuro","Dark"); onClicked: app.dark=!app.dark }
                Action { text: app.pt?"EN":"PT"; Accessible.name: app.t("English","Português"); onClicked: app.pt=!app.pt }
            }
            Rule {}
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: app.margin
                Layout.topMargin: 12
                Layout.bottomMargin: 8
                visible: app.scene
                Tabs {}
                Item { Layout.fillWidth: true }
                Action { text: app.t("Padrões da prévia","Preview defaults"); flatStyle: true; onClicked: app.restore() }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0
                ColumnLayout {
                    visible: app.scene
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: app.margin
                    Layout.topMargin: 12
                    spacing: 12
                    ViewHeader { Layout.fillWidth: true }
                    HorizonPreview {
                        scene: true
                        model: app
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(width*9/16,app.height*.54)
                    }
                    Copy {
                        Layout.fillWidth: true
                        text: app.t("Selecione uma miniatura para ajustar as áreas de trabalho.","Select a thumbnail to adjust workspaces.")
                        font.pixelSize: 13
                        color: theme.secondary
                    }
                    Item { Layout.fillHeight: true }
                }
                Rectangle { visible: app.scene; Layout.fillHeight: true; width: 1; color: theme.line }
                ScrollView {
                    id: scroll
                    Layout.preferredWidth: app.scene ? (app.narrow?348:385) : 540
                    Layout.fillWidth: !app.scene
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ColumnLayout {
                        width: scroll.availableWidth-2*app.margin
                        x: app.margin
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 18
                            Layout.bottomMargin: 5
                            Copy {
                                Layout.fillWidth: true
                                text: app.reviewing?app.t("Revisar alterações","Review changes"):search.text?app.t("Resultados","Results"):app.categories[app.page]
                                font.pixelSize: app.scene ? 20 : theme.heading
                                font.weight: Font.DemiBold
                            }
                            Action {
                                visible: app.page===2 && !app.reviewing
                                text: app.t("Chaves","Keys")
                                marked: app.technical
                                onClicked: app.technical=!app.technical
                            }
                        }
                        ViewHeader { visible: !app.scene && !app.reviewing; Layout.fillWidth: true }
                        HorizonPreview {
                            visible: !app.scene && !app.reviewing
                            model: app
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(188,app.height*.23)
                            Layout.bottomMargin: 12
                        }
                        Copy {
                            visible: app.reviewing || !app.results.length
                            Layout.fillWidth: true
                            text: app.reviewing?app.t("Só nesta simulação. O desktop e os arquivos permanecem intactos.","Simulation only. Your desktop and files stay unchanged."):app.t("Nenhum ajuste encontrado.","No matching settings.")
                            color: theme.secondary
                        }
                        Repeater { model: app.results; delegate: Setting { Layout.fillWidth: true } }
                        Item { height: 12 }
                    }
                }
            }
            Rule {}
            RowLayout {
                Layout.margins: app.margin
                Layout.topMargin: 13
                Layout.bottomMargin: 13
                spacing: 8
                Copy {
                    Layout.fillWidth: true
                    color: app.changes.length?theme.accent:theme.secondary
                    text: app.changes.length ?
                         (app.changes.length+" "+(app.changes.length===1?app.t("alteração","change"):app.t("alterações","changes"))+app.t(" no rascunho"," in draft")) :
                         app.applied ? app.t("Aplicado na simulação","Applied in simulation") : app.t("Simulação · sem alterações","Simulation · no changes")
                    font.pixelSize: 13
                }
                Action {
                    flatStyle: true
                    visible: app.changes.length>0
                    text: app.reviewing ? app.t("Voltar","Back") : app.t("Descartar","Discard")
                    onClicked: { if (app.reviewing) app.reviewing=false; else app.discard() }
                }
                Action {
                    primary: app.changes.length>0
                    text: app.changes.length ? (app.reviewing ? app.t("Simular aplicação","Simulate apply"):app.t("Revisar","Review")) :
                          app.applied ? app.t("Desfazer","Undo") : app.t("Testar exemplo","Try an example")
                    onClicked: {
                        if (!app.changes.length) { if (app.applied) app.undoDemo(); else app.sample() }
                        else if (app.reviewing) app.applyDemo()
                        else app.review()
                    }
                }
            }
        }
    }
}
