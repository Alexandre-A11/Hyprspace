import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Strings.js" as Strings

// Horizon Studio content. Owns the draft; the controller owns live values, the session
// journal and saved overrides. All validation goes through controller.validate (C++).
Rectangle {
    id: studioRoot

    required property var controller
    property bool pt: false
    signal languageToggled()
    signal themeToggled()
    signal draftCleared()

    property int page: 0
    property bool advanced: false
    property bool reviewing: false
    property var draft: ({})
    property string status: ""
    property var lastResult: null // operation behind `status`, to retranslate it
    property var operationErrors: ({})
    property bool statusIsError: false

    readonly property var live: controller.values
    readonly property var readErrors: controller.readErrors
    readonly property bool busy: controller.busy
    readonly property var sessionKeys: controller.journalKeys
    readonly property var storage: controller.storage
    readonly property var savedValues: storage.values || ({})
    readonly property bool integrated: storage.integrated === true
    readonly property string query: search.text.trim()
    readonly property bool storagePage: page === 9 && query === "" && !reviewing
    readonly property bool rulesPage: page === 8 && query === "" && !reviewing
    property size monitor: Qt.size(Screen.width, Screen.height) // where this window is, from Qt
    readonly property bool narrow: width < 1010
    readonly property int margin: narrow ? 16 : 28
    readonly property int sidebar: narrow ? 202 : 232
    readonly property real rowWidth: width - sidebar - 2 * margin // known before layout runs
    readonly property var catalog: controller.catalog
    readonly property var byKey: {
        const m = {}
        for (const e of catalog)
            m[e.key] = e
        return m
    }
    readonly property bool draftReadable: Object.keys(draft).every(k => hasLive(k))
    readonly property int pendingCount: Object.keys(draft).length
    readonly property int unreadCount: controller.loaded ? catalog.filter(e => !hasLive(e.key)).length : 0
    readonly property var pages: pt
        ? ["Visão geral", "Aparência", "Layout", "Áreas de trabalho", "Animações", "Interações", "Monitores", "Desempenho", "Janelas e apps", "Perfis e backups"]
        : ["Overview", "Appearance", "Layout", "Workspaces", "Animations", "Interactions", "Monitors", "Performance", "Windows & apps", "Profiles & backups"]
    readonly property var pageOrder: [0, 1, 2, 3, 8, 4, 5, 6, 7, 9] // as listed in the sidebar
    readonly property var glyphs: ["overview", "appearance", "layout", "workspaces", "animations", "interactions", "monitors", "performance", "windows", "storage"]
    readonly property var filtered: {
        if (reviewing)
            return Strings.sorted(catalog.filter(e => draft[e.key] !== undefined))
        if (query !== "")
            return Strings.sorted(catalog.filter(e => Strings.matches(e, query)))
        if (page === 0)
            return Strings.essentials.map(k => byKey[k])
        return Strings.sorted(catalog.filter(e => e.category === page && (advanced || !e.advanced)))
    }
    readonly property int hiddenCount: reviewing || query !== "" || page === 0 || advanced ? 0
        : catalog.filter(e => e.category === page && e.advanced).length

    onPtChanged: if (status !== "" && lastResult) report(lastResult)
    onPendingCountChanged: { if (pendingCount === 0) reviewing = false; Qt.callLater(settleFocus) }
    onReviewingChanged: { scroll.toTop(); Qt.callLater(settleFocus) }
    onBusyChanged: Qt.callLater(settleFocus)
    onPageChanged: scroll.toTop()

    function t(p, e) { return pt ? p : e }
    function counted(n, one, many) { return n + " " + (n === 1 ? one : many) }
    function hasLive(k) { return live[k] !== undefined }
    function val(k) {
        if (draft[k] !== undefined)
            return draft[k]
        if (live[k] !== undefined)
            return live[k]
        return byKey[k] ? byKey[k].default : undefined
    }
    function go(index) {
        search.clear()
        reviewing = false
        page = index
    }
    // Returns "" on success or a stable error code.
    function edit(k, v) {
        if (!hasLive(k))
            return "baseline_missing"
        const r = controller.validate(k, v)
        if (!r.ok)
            return r.code
        const d = Object.assign({}, draft)
        if (controller.same(k, r.value, live[k]))
            delete d[k]
        else
            d[k] = r.value
        draft = d
        clearStatus()
        return ""
    }
    function leaveOut(k) {
        const d = Object.assign({}, draft)
        delete d[k]
        draft = d
        clearStatus()
    }
    function discard() {
        draft = ({})
        clearStatus()
        draftCleared()
    }
    // Whether the last focused control showed a focus ring, so its successor does too.
    property bool byKeyboard: false
    readonly property Item focusedItem: Window.activeFocusItem
    onFocusedItemChanged: {
        if (focusedItem && focusedItem.visualFocus === true)
            byKeyboard = true
        else if (focusedItem && focusedItem.focusReason === Qt.MouseFocusReason)
            byKeyboard = false
    }
    // When the focused control disappears, move to the calmest neighbour, never to a
    // button that would write on a second Enter.
    function settleFocus() {
        const now = Window.activeFocusItem
        if (busy || !Window.window || (now && now.visible && now.enabled && now !== Window.window.contentItem))
            return
        const next = [back, undo, pageButtons.itemAt(pageOrder.indexOf(page))].find(b => b && b.visible && b.enabled)
        if (next)
            next.forceActiveFocus(byKeyboard ? Qt.TabFocusReason : Qt.OtherFocusReason)
    }
    function focusSearch() {
        search.forceActiveFocus()
        search.selectAll()
    }
    function review() {
        search.clear()
        reviewing = true
    }
    // Settings whose live value was read and differs from `values`.
    function differences(values) {
        return Object.keys(values).filter(k => hasLive(k) && !controller.same(k, values[k], live[k]))
    }
    // Drafts a profile, replacing the current draft; nothing is applied.
    function useProfile(profile) {
        const d = {}
        for (const k of differences(profile.values))
            d[k] = profile.values[k]
        draft = d
        clearStatus()
        if (pendingCount > 0)
            review()
        const unread = Object.keys(profile.values).filter(k => !hasLive(k))
        if (unread.length > 0)
            report({ ok: false, code: "profile_unread", subject: profile.name, leftOut: unread })
    }
    // Drafts the default of every editable setting; nothing is applied.
    function draftDefaults() {
        const d = {}
        for (const e of catalog)
            if (e.sessionWritable && hasLive(e.key) && !controller.same(e.key, live[e.key], e.default))
                d[e.key] = controller.validate(e.key, e.default).value
        draft = d
        clearStatus()
        if (pendingCount > 0)
            review()
    }
    function clearStatus() {
        status = ""
        lastResult = null
        operationErrors = ({})
    }
    function report(result) {
        lastResult = result
        const errors = Object.keys(result.errors || {})
        const leftOut = result.leftOut || []
        const count = Math.max(errors.length, leftOut.length)
        // Problems in a profile file say nothing about the settings on screen.
        operationErrors = result.code.indexOf("profile_") === 0 ? {} : result.errors || {}
        statusIsError = !result.ok
        let text = Strings.message(result.code, pt)
        if (result.code === "profile_invalid" && result.key)
            text = Strings.message(result.errors[result.key], pt) + ". " + text
        if (result.key)
            text = (byKey[result.key] ? Strings.pick(byKey[result.key].name, pt) : result.key) + ": " + text
        if (result.code === "profile_exported" && result.detail)
            text += " " + result.detail
        if (result.subject)
            text = result.subject + ": " + text
        if (count > 1 && (!result.ok || leftOut.length > 0))
            text += t(" (" + count + " ajustes)", " (" + count + " settings)")
        status = text
    }

    color: Theme.base

    Shortcut { sequence: "Ctrl+K"; onActivated: studioRoot.focusSearch() }
    Shortcut {
        sequence: "Escape"
        enabled: search.text !== "" || studioRoot.reviewing
        onActivated: { if (search.text !== "") search.clear(); else studioRoot.reviewing = false }
    }

    Connections {
        target: studioRoot.controller
        function onFinished(operation, result) {
            if (operation === "apps")
                return // touches no setting; the rules page shows a failure
            studioRoot.operationErrors = ({})
            if (operation === "apply" && result.ok)
                studioRoot.draft = ({})
            // Drop draft entries that now equal the live value (e.g. after a conflict refresh).
            const d = Object.assign({}, studioRoot.draft)
            for (const k of Object.keys(d))
                if (studioRoot.controller.same(k, d[k], studioRoot.live[k]))
                    delete d[k]
            studioRoot.draft = d
            if (operation !== "refresh" || !result.ok || result.journalDropped.length > 0)
                studioRoot.report(result)
            else
                studioRoot.clearStatus()
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.preferredWidth: studioRoot.sidebar
            Layout.fillHeight: true
            color: Theme.panel
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 2
                RowLayout {
                    Layout.leftMargin: 8
                    Layout.topMargin: 6
                    spacing: 10
                    Image { source: "qrc:/horizon/brand/logo.svg"; sourceSize.width: 36; sourceSize.height: 27 }
                    HText { text: "Hyprspace"; font.pixelSize: 18; font.weight: Font.DemiBold }
                }
                HText {
                    Layout.leftMargin: 10
                    Layout.bottomMargin: studioRoot.height < 700 ? 8 : 22
                    text: "HORIZON  /  STUDIO"
                    font.pixelSize: 11
                    font.letterSpacing: 1.1
                    color: Theme.secondary
                }
                Repeater {
                    id: pageButtons
                    model: studioRoot.pageOrder
                    delegate: HButton {
                        required property int modelData
                        objectName: "page:" + modelData
                        Layout.fillWidth: true
                        alignLeft: true
                        quiet: true
                        glyph: studioRoot.glyphs[modelData]
                        text: studioRoot.pages[modelData]
                        marked: studioRoot.page === modelData && studioRoot.query === "" && !studioRoot.reviewing
                        onClicked: studioRoot.go(modelData)
                    }
                }
                Item { Layout.fillHeight: true }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line; Layout.bottomMargin: 4 }
                HButton {
                    objectName: "defaults"
                    Layout.fillWidth: true
                    alignLeft: true
                    quiet: true
                    glyph: "reset"
                    text: studioRoot.t("Rever padrões", "Review defaults")
                    tip: studioRoot.t("Prepara um rascunho com os valores padrão, sem aplicar", "Prepares a draft with the default values, without applying it")
                    enabled: studioRoot.controller.loaded && !studioRoot.busy
                    onClicked: studioRoot.draftDefaults()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: studioRoot.margin
                Layout.rightMargin: studioRoot.margin
                Layout.topMargin: 14
                Layout.bottomMargin: 14
                spacing: 8
                TextField {
                    id: search
                    objectName: "search"
                    Layout.fillWidth: true
                    Layout.maximumWidth: 620
                    implicitHeight: 38
                    leftPadding: 38
                    rightPadding: 62
                    selectByMouse: true
                    color: Theme.ink
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.accentInk
                    font.family: Theme.family
                    font.pixelSize: Theme.help
                    placeholderText: studioRoot.t("Buscar ajustes", "Find a setting")
                    placeholderTextColor: Theme.secondary
                    Accessible.name: placeholderText
                    onTextChanged: { if (text !== "") studioRoot.reviewing = false; scroll.toTop() }
                    background: Rectangle {
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: search.activeFocus ? 2 : 1
                        border.color: search.activeFocus ? Theme.focus : Theme.line
                    }
                    Glyph { name: "search"; color: Theme.secondary; anchors { left: parent.left; leftMargin: 11; verticalCenter: parent.verticalCenter } }
                    HText {
                        visible: search.text === ""
                        text: "Ctrl K"
                        color: Theme.secondary
                        font.pixelSize: Theme.caption
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                    }
                }
                Item { Layout.fillWidth: true }
                HButton {
                    objectName: "refresh"
                    glyph: "refresh"
                    enabled: !studioRoot.busy
                    tip: studioRoot.t("Reler os valores do Hyprland", "Read the values from Hyprland again")
                    Accessible.name: studioRoot.t("Atualizar", "Refresh")
                    onClicked: studioRoot.controller.refresh()
                }
                HButton {
                    objectName: "theme"
                    glyph: Theme.dark ? "light" : "dark"
                    tip: Theme.dark ? studioRoot.t("Usar tema claro", "Use the light theme") : studioRoot.t("Usar tema escuro", "Use the dark theme")
                    Accessible.name: tip
                    onClicked: studioRoot.themeToggled()
                }
                HButton {
                    objectName: "language"
                    text: studioRoot.pt ? "EN" : "PT"
                    tip: studioRoot.pt ? "English" : "Português (Brasil)"
                    Accessible.name: tip
                    onClicked: studioRoot.languageToggled()
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: studioRoot.margin
                Layout.rightMargin: studioRoot.margin
                Layout.topMargin: studioRoot.height < 700 ? 10 : 18
                spacing: 12
                HText {
                    objectName: "title"
                    text: studioRoot.reviewing ? studioRoot.t("Revisar alterações", "Review changes")
                          : studioRoot.query !== "" ? studioRoot.t("Resultados", "Results") : studioRoot.pages[studioRoot.page]
                    font.pixelSize: Theme.heading
                    font.weight: Font.DemiBold
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                HText {
                    objectName: "reading"
                    visible: text !== ""
                    text: !studioRoot.controller.loaded ? studioRoot.t("Lendo valores…", "Reading values…")
                          : studioRoot.unreadCount > 0 ? studioRoot.t(studioRoot.counted(studioRoot.unreadCount, "valor não lido", "valores não lidos"),
                                                                      studioRoot.counted(studioRoot.unreadCount, "value not read", "values not read")) : ""
                    color: Theme.warning
                    font.pixelSize: Theme.caption
                    wrapMode: Text.NoWrap
                }
                HSwitch {
                    objectName: "advanced"
                    visible: !studioRoot.reviewing && !studioRoot.storagePage
                    text: studioRoot.t("Avançado", "Advanced")
                    checked: studioRoot.advanced
                    onToggled: studioRoot.advanced = checked
                }
            }

            RowLayout {
                visible: preview.visible
                Layout.fillWidth: true
                Layout.leftMargin: studioRoot.margin
                Layout.rightMargin: studioRoot.margin
                Layout.topMargin: 6
                HText { text: studioRoot.t("Prévia simulada", "Simulated preview"); font.pixelSize: Theme.help; font.weight: Font.Medium; color: Theme.secondary; Layout.fillWidth: true }
                HText { text: studioRoot.t("Monitor desta janela · ", "Monitor of this window · ") + studioRoot.monitor.width + " × " + studioRoot.monitor.height; font.pixelSize: Theme.caption; color: Theme.secondary }
            }
            PreviewStrip {
                id: preview
                objectName: "preview"
                visible: !studioRoot.reviewing && !studioRoot.storagePage && !studioRoot.rulesPage // windows opening are not in it
                studio: studioRoot
                Layout.fillWidth: true
                Layout.leftMargin: studioRoot.margin
                Layout.rightMargin: studioRoot.margin
                Layout.topMargin: 6
                Layout.bottomMargin: 8
                Layout.preferredHeight: Math.max(120, Math.min(220, studioRoot.height * .23))
                onWorkspaceChosen: studioRoot.go(1)
            }

            StoragePanel {
                objectName: "storagePanel"
                visible: studioRoot.storagePage
                studio: studioRoot
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            HScroll {
                id: scroll
                objectName: "settingsList"
                visible: !studioRoot.storagePage
                Layout.fillWidth: true
                Layout.fillHeight: true
                ColumnLayout {
                    x: studioRoot.margin
                    width: scroll.availableWidth - 2 * studioRoot.margin
                    spacing: 0
                    HText {
                        visible: text !== ""
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        Layout.bottomMargin: 12
                        color: Theme.secondary
                        text: studioRoot.reviewing ? studioRoot.t("Aplicar vale para esta sessão. Depois você decide se quer salvar.",
                                                                  "Applying affects this session. Afterwards you decide whether to save.")
                              : studioRoot.filtered.length === 0 && studioRoot.query !== "" ? studioRoot.t("Nenhum ajuste encontrado. Tente outra palavra.", "No setting found. Try another word.")
                              : studioRoot.filtered.length === 0 ? studioRoot.t("Todos os ajustes desta página são avançados.", "Every setting on this page is advanced.")
                              : studioRoot.page === 0 && studioRoot.query === "" ? studioRoot.t("Os ajustes mais procurados, reunidos aqui.", "The settings people look for most, in one place.") : ""
                    }
                    Repeater {
                        model: studioRoot.filtered
                        delegate: ColumnLayout {
                            id: slot
                            required property int index
                            required property var modelData
                            readonly property bool heads: !studioRoot.reviewing && studioRoot.query === "" && studioRoot.page > 0
                                                          && (index === 0 || studioRoot.filtered[index - 1].group !== modelData.group)
                            Layout.fillWidth: true
                            spacing: 0
                            HText {
                                visible: slot.heads
                                text: (Strings.groups[slot.modelData.group] || ["", ""])[studioRoot.pt ? 0 : 1]
                                color: Theme.secondary
                                font.pixelSize: Theme.help
                                font.weight: Font.DemiBold
                                Layout.topMargin: slot.index === 0 ? 4 : 20
                                Layout.bottomMargin: 8
                            }
                            SettingRow { entry: slot.modelData; studio: studioRoot; reviewing: studioRoot.reviewing }
                        }
                    }
                    AppRulesSection {
                        objectName: "appRules"
                        visible: studioRoot.rulesPage
                        studio: studioRoot
                        Layout.fillWidth: true
                    }
                    HButton {
                        visible: studioRoot.hiddenCount > 0
                        Layout.topMargin: 10
                        quiet: true
                        text: studioRoot.t("Mostrar mais " + studioRoot.counted(studioRoot.hiddenCount, "ajuste avançado", "ajustes avançados"),
                                           "Show " + studioRoot.counted(studioRoot.hiddenCount, "more advanced setting", "more advanced settings"))
                        onClicked: studioRoot.advanced = true
                    }
                    Item { implicitHeight: 16 }
                }
            }

            // Single status and action area. One next step at a time: review, apply, save.
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: studioRoot.margin
                Layout.rightMargin: studioRoot.margin
                Layout.topMargin: 12
                Layout.bottomMargin: 12
                spacing: 8
                Glyph {
                    visible: studioRoot.status !== "" && studioRoot.statusIsError
                    name: "warning"
                    color: Theme.danger
                }
                HText {
                    objectName: "status"
                    Layout.fillWidth: true
                    Layout.minimumHeight: 36
                    font.pixelSize: Theme.help
                    text: studioRoot.status !== "" ? studioRoot.status
                          : studioRoot.pendingCount > 0 ? studioRoot.t(studioRoot.counted(studioRoot.pendingCount, "alteração no rascunho", "alterações no rascunho"),
                                                                       studioRoot.counted(studioRoot.pendingCount, "change in draft", "changes in draft"))
                          : studioRoot.controller.canUndo ? studioRoot.t(studioRoot.counted(studioRoot.sessionKeys.length, "alteração aplicada nesta sessão, ainda não salva", "alterações aplicadas nesta sessão, ainda não salvas"),
                                                                         studioRoot.counted(studioRoot.sessionKeys.length, "change applied to this session, not saved yet", "changes applied to this session, not saved yet"))
                          : studioRoot.t("Sem alterações", "No changes")
                    color: studioRoot.status !== "" && studioRoot.statusIsError ? Theme.danger
                           : studioRoot.pendingCount > 0 ? Theme.accent
                           : studioRoot.controller.canUndo ? Theme.warning
                           : studioRoot.status !== "" ? Theme.success : Theme.secondary
                    wrapMode: Text.Wrap // profile names may have no spaces
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
                BusyIndicator { running: studioRoot.busy; visible: running; implicitWidth: 26; implicitHeight: 26; palette.dark: Theme.accent }
                HButton {
                    objectName: "discard"
                    visible: studioRoot.pendingCount > 0 && !studioRoot.reviewing
                    quiet: true
                    text: studioRoot.t("Descartar", "Discard")
                    enabled: studioRoot.pendingCount > 0 && !studioRoot.busy
                    onClicked: studioRoot.discard()
                }
                HButton {
                    id: back
                    objectName: "back"
                    visible: studioRoot.reviewing
                    quiet: true
                    text: studioRoot.t("Voltar", "Back")
                    onClicked: studioRoot.reviewing = false
                }
                HButton {
                    objectName: "review"
                    visible: studioRoot.pendingCount > 0 && !studioRoot.reviewing
                    primary: true
                    text: studioRoot.t("Revisar", "Review")
                    enabled: !studioRoot.busy
                    onClicked: studioRoot.review()
                }
                HButton {
                    objectName: "apply"
                    visible: studioRoot.reviewing
                    primary: true
                    text: studioRoot.t("Aplicar nesta sessão", "Apply to this session")
                    enabled: studioRoot.pendingCount > 0 && studioRoot.draftReadable && !studioRoot.busy
                    onClicked: studioRoot.controller.apply(studioRoot.draft)
                }
                HButton {
                    id: undo
                    objectName: "undo"
                    visible: studioRoot.controller.canUndo && studioRoot.pendingCount === 0
                    quiet: true
                    text: studioRoot.t("Desfazer", "Undo")
                    tip: studioRoot.t("Volta aos valores anteriores à primeira aplicação", "Returns to the values from before the first apply")
                    enabled: studioRoot.controller.canUndo && studioRoot.pendingCount === 0 && !studioRoot.busy
                    onClicked: studioRoot.controller.undo()
                }
                HButton {
                    objectName: "save"
                    visible: studioRoot.controller.canUndo && studioRoot.pendingCount === 0 && studioRoot.integrated
                    primary: true
                    text: studioRoot.t("Salvar", "Save")
                    tip: studioRoot.t("Mantém as alterações depois de reiniciar. O Hyprland pode recarregar a configuração.",
                                      "Keeps the changes after a restart. Hyprland may reload its configuration.")
                    enabled: studioRoot.integrated && studioRoot.controller.canUndo && studioRoot.pendingCount === 0 && !studioRoot.busy
                    onClicked: studioRoot.controller.save()
                }
                HButton {
                    objectName: "enableSaving"
                    visible: studioRoot.controller.canUndo && studioRoot.pendingCount === 0 && !studioRoot.integrated && !studioRoot.storagePage
                    primary: true
                    text: studioRoot.t("Ativar salvamento", "Enable saving")
                    onClicked: studioRoot.go(9)
                }
            }
        }
    }
}
