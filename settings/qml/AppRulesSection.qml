import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Strings.js" as Strings

// Where each app opens. Every change goes to the draft as one text setting, so it follows
// the same review, apply, undo and save as any other.
ColumnLayout {
    id: section

    required property var studio
    readonly property string key: "workspaceAppRules"
    readonly property bool pt: studio.pt
    readonly property var controller: studio.controller
    readonly property bool editable: studio.hasLive(key) && !studio.busy
    readonly property var parsed: controller.appRules(String(studio.val(key) || ""))
    readonly property var rules: parsed.rules
    readonly property var groups: {
        const names = []
        for (const r of rules)
            if (r.placement === "group" && !names.some(n => Strings.sameApp(n, r.group)))
                names.push(r.group)
        return names
    }
    // Open apps that have no rule yet.
    readonly property var candidates: controller.openApps.filter(a => !rules.some(r => Strings.sameApp(r.app, a.app)))
    property bool listWanted: false
    property bool listFailed: false

    spacing: 0

    function t(p, e) { return studio.t(p, e) }
    function store(list) { return studio.edit(key, controller.appRulesText(list)) }
    function change(index, fields) {
        return store(rules.map((r, i) => i === index ? Object.assign({}, r, fields) : r))
    }
    function add(app) {
        if (app.trim() === "" || rules.some(r => Strings.sameApp(r.app, app.trim())))
            return false
        // With every window apart, a rule is usually an exception.
        const placement = Number(studio.val("workspacePerWindow")) !== 0 ? "here" : "own"
        return store(rules.concat([{ app: app.trim(), placement: placement, group: "" }])) === ""
    }
    // Adding or removing may destroy the button that asked for it.
    function addOpen(app) {
        add(app)
        Qt.callLater(studio.settleFocus)
    }
    function remove(index) {
        store(rules.filter((r, i) => i !== index))
        Qt.callLater(studio.settleFocus)
    }
    function freeGroupName() {
        for (let n = 1; ; ++n) {
            const name = t("Grupo ", "Group ") + n
            if (!groups.some(g => Strings.sameApp(g, name)))
                return name
        }
    }
    // Renames the group for every app in it.
    function renameGroup(from, to) {
        return store(rules.map(r => r.placement === "group" && Strings.sameApp(r.group, from) ? Object.assign({}, r, { group: to }) : r))
    }
    function readList() {
        listWanted = !(controller.loaded && controller.readApps())
    }

    onVisibleChanged: if (visible) Qt.callLater(readList)

    Connections {
        target: section.controller
        function onBusyChanged() {
            if (section.listWanted && section.visible && !section.controller.busy)
                Qt.callLater(section.readList)
        }
        function onFinished(operation, result) {
            if (operation === "apps")
                section.listFailed = !result.ok
        }
    }

    HText {
        objectName: "rulesNotClean"
        visible: !section.parsed.clean
        Layout.fillWidth: true
        Layout.bottomMargin: 8
        font.pixelSize: Theme.help
        color: Theme.warning
        text: section.t("Parte das regras escritas na sua configuração não foi entendida e está sendo ignorada. Editar aqui guarda só as que aparecem na lista.",
                        "Some of the rules written in your configuration were not understood and are being ignored. Editing here keeps only the ones listed.")
    }

    Repeater {
        model: section.rules.length
        delegate: ColumnLayout {
            id: rule
            required property int index
            readonly property var entry: section.rules[index] || ({ app: "", placement: "own", group: "" })
            readonly property string shownName: Strings.appName(entry.app)
            readonly property bool grouped: entry.placement === "group"
            readonly property bool compact: section.studio.rowWidth < 700
            Layout.fillWidth: true
            spacing: 8

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }
            GridLayout {
                Layout.fillWidth: true
                columns: rule.compact ? 1 : 2
                columnSpacing: 20
                rowSpacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    HText { objectName: "ruleName:" + rule.index; text: rule.shownName; font.weight: Font.DemiBold; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    HText {
                        visible: !Strings.sameApp(rule.entry.app, rule.shownName)
                        text: rule.entry.app
                        font.family: "monospace"
                        font.pixelSize: Theme.caption
                        color: Theme.secondary
                        wrapMode: Text.WrapAnywhere
                        Layout.fillWidth: true
                    }
                }
                Row {
                    spacing: 4
                    Repeater {
                        model: Strings.placements
                        delegate: HButton {
                            required property var modelData
                            objectName: "rule:" + rule.index + ":" + modelData.value
                            text: Strings.pick(modelData, section.pt)
                            horizontalPadding: 10
                            marked: rule.entry.placement === modelData.value
                            enabled: section.editable
                            Accessible.role: Accessible.RadioButton
                            Accessible.checked: marked
                            Accessible.name: rule.shownName + ": " + text
                            onClicked: {
                                if (modelData.value === rule.entry.placement)
                                    return
                                section.change(rule.index, { placement: modelData.value,
                                                             group: modelData.value === "group" ? section.groups[0] || section.freeGroupName() : "" })
                            }
                        }
                    }
                    HButton {
                        objectName: "ruleRemove:" + rule.index
                        quiet: true
                        text: section.t("Remover", "Remove")
                        enabled: section.editable
                        Accessible.name: text + " " + rule.shownName
                        onClicked: section.remove(rule.index)
                    }
                }
            }
            Flow {
                visible: rule.grouped
                Layout.fillWidth: true
                spacing: 6
                HText { text: section.t("Grupo", "Group"); color: Theme.secondary; font.pixelSize: Theme.help; height: 36; verticalAlignment: Text.AlignVCenter; rightPadding: 4 }
                Repeater {
                    model: rule.grouped ? section.groups.length : 0
                    delegate: HButton {
                        required property int index
                        readonly property string name: section.groups[index] || ""
                        objectName: "ruleGroup:" + rule.index + ":" + index
                        text: name
                        horizontalPadding: 10
                        marked: Strings.sameApp(rule.entry.group, name)
                        enabled: section.editable
                        Accessible.role: Accessible.RadioButton
                        Accessible.checked: marked
                        Accessible.name: rule.shownName + ": " + name
                        onClicked: section.change(rule.index, { group: name })
                    }
                }
                HButton {
                    objectName: "ruleNewGroup:" + rule.index
                    quiet: true
                    text: section.t("Novo grupo", "New group")
                    // Alone in its group, a new one would change nothing.
                    enabled: section.editable && section.rules.filter(r => r.placement === "group" && Strings.sameApp(r.group, rule.entry.group)).length > 1
                    Accessible.name: rule.shownName + ": " + text
                    onClicked: section.change(rule.index, { group: section.freeGroupName() })
                }
                HText { text: section.t("Nome do grupo", "Group name"); color: Theme.secondary; font.pixelSize: Theme.help; height: 36; verticalAlignment: Text.AlignVCenter; leftPadding: 10; rightPadding: 4 }
                HField {
                    id: groupName
                    objectName: "ruleGroupName:" + rule.index
                    width: 200
                    maximumLength: 40
                    text: rule.entry.group
                    enabled: section.editable
                    Accessible.name: section.t("Nome do grupo de ", "Name of the group of ") + rule.shownName
                    onEditingFinished: {
                        const name = text.trim()
                        if (name !== "" && name !== rule.entry.group)
                            section.renameGroup(rule.entry.group, name)
                        text = Qt.binding(() => rule.entry.group)
                    }
                    onSearchRequested: section.studio.focusSearch()
                }
            }
            HText {
                objectName: "ruleHelp:" + rule.index
                Layout.fillWidth: true
                Layout.bottomMargin: 10
                font.pixelSize: Theme.caption
                color: Theme.secondary
                readonly property string others: !rule.grouped ? "" : section.rules.filter((r, i) => i !== rule.index && r.placement === "group" && Strings.sameApp(r.group, rule.entry.group))
                                                                                 .map(r => Strings.appName(r.app)).join(", ")
                text: rule.entry.placement === "own" ? section.t("Cada janela abre em uma área livre.", "Each window opens in a free workspace.")
                      : rule.entry.placement === "here" ? section.t("Abre na área em que você está, sem se separar.", "Opens in the workspace you are in, without being separated.")
                      : others === "" ? section.t("Abre na área do grupo. Ponha outros apps no mesmo grupo para ficarem juntos.", "Opens in the workspace of its group. Put other apps in the same group to keep them together.")
                      : section.t("Abre na mesma área de ", "Opens in the same workspace as ") + others + "."
            }
        }
    }

    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 12
        HText { text: section.t("Adicionar um app aberto", "Add an open app"); font.weight: Font.DemiBold; Layout.fillWidth: true }
        HButton {
            objectName: "appsRefresh"
            quiet: true
            glyph: "refresh"
            tip: section.t("Reler as janelas abertas", "Read the open windows again")
            Accessible.name: tip
            onClicked: section.readList()
        }
    }
    HText {
        objectName: "appsHint"
        visible: text !== ""
        Layout.fillWidth: true
        font.pixelSize: Theme.help
        color: section.listFailed ? Theme.danger : Theme.secondary
        text: section.listFailed ? section.t("Não foi possível listar as janelas abertas.", "Could not list the open windows.")
              : section.candidates.length === 0 ? section.t("Todos os apps abertos já têm regra. Abra outro e atualize a lista, ou digite o nome abaixo.",
                                                            "Every open app already has a rule. Open another one and refresh the list, or type its name below.") : ""
    }
    Flow {
        visible: section.candidates.length > 0
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: section.candidates.length
            delegate: HButton {
                required property int index
                readonly property var entry: section.candidates[index] || ({ app: "", title: "" })
                objectName: "appAdd:" + index
                text: Strings.appName(entry.app)
                tip: entry.app + (entry.title ? "\n" + entry.title : "")
                enabled: section.editable
                Accessible.name: section.t("Adicionar ", "Add ") + text
                onClicked: section.addOpen(entry.app)
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 12
        spacing: 8
        HField {
            id: other
            objectName: "appOther"
            Layout.fillWidth: true
            Layout.maximumWidth: 360
            maximumLength: 80
            placeholderText: section.t("Outro app (classe da janela)", "Another app (window class)")
            Accessible.name: placeholderText
            onAccepted: if (section.editable && section.add(text)) clear()
            onSearchRequested: section.studio.focusSearch()
        }
        HButton {
            objectName: "appOtherAdd"
            text: section.t("Adicionar", "Add")
            enabled: section.editable && other.text.trim() !== "" && !section.rules.some(r => Strings.sameApp(r.app, other.text.trim()))
            onClicked: if (section.add(other.text)) other.clear()
        }
    }
}
