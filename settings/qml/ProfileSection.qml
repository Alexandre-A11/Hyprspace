import QtCore
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import "Strings.js" as Strings

// Named profiles and their earlier versions. Using one only fills the draft, so it goes
// through the same review and apply as any other change.
ColumnLayout {
    id: section

    required property var studio
    readonly property bool pt: studio.pt
    readonly property var controller: studio.controller
    readonly property var items: controller.profiles.items || []
    readonly property var copies: controller.profiles.copies || []
    readonly property bool ready: controller.loaded && !studio.busy
    // Exports go to one known place: Qt's own folder picker marks a folder it does not use.
    readonly property url documents: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
    property string expanded: ""   // profile whose actions are open
    property string confirming: "" // "<action>:<id>" waiting for a second click
    property bool showCopies: false

    spacing: 8

    function t(p, e) { return studio.t(p, e) }
    // Runs `action` on the second click only.
    function confirmed(what, action) {
        if (confirming === what) {
            confirming = ""
            action()
        } else {
            confirming = what
        }
    }
    function importFrom(url) { controller.importProfile(url) }
    function exportTo(id, url) { controller.exportProfile(id, url) }
    function create() {
        if (nameField.text.trim() !== "")
            controller.createProfile(nameField.text)
    }

    Connections {
        target: section.controller
        function onFinished(operation, result) {
            section.confirming = ""
            if (operation === "profile" && result.ok && result.code.indexOf("profile_created") === 0)
                nameField.clear()
        }
    }

    FileDialog {
        id: importDialog
        currentFolder: section.documents
        title: section.t("Importar perfil", "Import profile")
        nameFilters: [section.t("Perfis do Horizon Studio (*.json)", "Horizon Studio profiles (*.json)")]
        acceptLabel: section.t("Importar", "Import")
        rejectLabel: section.t("Cancelar", "Cancel")
        onAccepted: section.importFrom(selectedFile)
    }

    HText { text: section.t("Perfis", "Profiles"); font.pixelSize: 16; font.weight: Font.DemiBold; Layout.fillWidth: true }
    HText {
        Layout.fillWidth: true
        font.pixelSize: Theme.help
        color: Theme.secondary
        text: section.t("Guarde os valores ativos com um nome e volte a eles quando quiser. Usar um perfil prepara um rascunho para você revisar. Cores e textos não entram, porque vêm do seu tema.",
                        "Keep the active values under a name and return to them whenever you like. Using a profile prepares a draft for you to review. Colors and text are not included, because they come from your theme.")
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 4
        spacing: 8
        HField {
            id: nameField
            objectName: "profileName"
            Layout.fillWidth: true
            Layout.maximumWidth: 360
            maximumLength: 60
            placeholderText: section.t("Nome do novo perfil", "Name of the new profile")
            Accessible.name: placeholderText
            onAccepted: section.create()
            onSearchRequested: section.studio.focusSearch()
        }
        HButton {
            objectName: "profileCreate"
            text: section.t("Criar", "Create")
            enabled: section.ready && nameField.text.trim() !== ""
            onClicked: section.create()
        }
        Item { Layout.fillWidth: true }
        HButton {
            objectName: "profileImport"
            quiet: true
            text: section.t("Importar…", "Import…")
            enabled: section.ready
            onClicked: importDialog.open()
        }
    }
    HText {
        objectName: "profileDraftHint"
        visible: section.studio.pendingCount > 0
        Layout.fillWidth: true
        font.pixelSize: Theme.help
        color: Theme.warning
        text: section.t("O rascunho não entra em um perfil novo. Aplique as alterações antes, se quiser incluí-las.",
                        "The draft does not go into a new profile. Apply the changes first to include them.")
    }

    Repeater {
        model: section.items
        delegate: ColumnLayout {
            id: row
            required property var modelData
            readonly property string pid: modelData.id
            readonly property bool usable: modelData.state === "loaded"
            readonly property bool open: section.expanded === pid
            readonly property var changes: usable ? section.studio.differences(modelData.values) : []
            readonly property string shownName: modelData.name || pid + ".json"
            Layout.fillWidth: true
            spacing: 6

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    HText { objectName: "profile:" + row.pid; text: row.shownName; font.weight: Font.Medium; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    HText {
                        objectName: "profileState:" + row.pid
                        Layout.fillWidth: true
                        font.pixelSize: Theme.caption
                        color: !row.usable ? Theme.danger : row.changes.length === 0 ? Theme.success : Theme.secondary
                        text: !row.usable ? Strings.message(row.modelData.state, section.pt)
                              : row.changes.length === 0 ? section.t("Em uso: igual aos valores ativos", "In use: same as the active values")
                              : section.t(section.studio.counted(row.changes.length, "ajuste diferente do ativo", "ajustes diferentes dos ativos"),
                                          section.studio.counted(row.changes.length, "setting differs from the active values", "settings differ from the active values"))
                    }
                }
                HButton {
                    visible: section.confirming === "use:" + row.pid
                    quiet: true
                    text: section.t("Cancelar", "Cancel")
                    onClicked: section.confirming = ""
                }
                HButton {
                    objectName: "profileUse:" + row.pid
                    readonly property bool asking: section.confirming === "use:" + row.pid
                    visible: row.usable && row.changes.length > 0
                    primary: asking
                    text: asking ? section.t("Substituir o rascunho", "Replace the draft") : section.t("Usar", "Use")
                    Accessible.name: text + " " + row.shownName
                    enabled: section.ready
                    onClicked: {
                        const profile = row.modelData
                        if (section.studio.pendingCount > 0)
                            section.confirmed("use:" + row.pid, () => section.studio.useProfile(profile))
                        else
                            section.studio.useProfile(profile)
                    }
                }
                HButton {
                    objectName: "profileMore:" + row.pid
                    quiet: true
                    marked: row.open
                    text: row.open ? section.t("Menos", "Less") : section.t("Mais", "More")
                    Accessible.name: text + " " + row.shownName
                    onClicked: { section.confirming = ""; section.expanded = row.open ? "" : row.pid }
                }
            }

            // Occasional actions, out of the way until asked for.
            Flow {
                visible: row.open
                Layout.fillWidth: true
                Layout.bottomMargin: 8
                spacing: 8
                HField {
                    id: rename
                    objectName: "profileRename:" + row.pid
                    visible: row.usable
                    width: 240
                    maximumLength: 60
                    text: row.modelData.name
                    enabled: section.ready
                    Accessible.name: section.t("Novo nome", "New name")
                    onAccepted: if (renameButton.enabled) renameButton.clicked()
                    onSearchRequested: section.studio.focusSearch()
                }
                HButton {
                    id: renameButton
                    objectName: "profileRenameButton:" + row.pid
                    visible: row.usable
                    text: section.t("Renomear", "Rename")
                    enabled: section.ready && rename.text.trim() !== "" && rename.text !== row.modelData.name
                    onClicked: section.controller.renameProfile(row.pid, rename.text)
                }
                HButton {
                    objectName: "profileUpdate:" + row.pid
                    readonly property string what: "update:" + row.pid
                    visible: row.usable
                    primary: section.confirming === what
                    text: primary ? section.t("Confirmar atualização", "Confirm update") : section.t("Atualizar com os valores ativos", "Update with the active values")
                    enabled: section.ready && row.changes.length > 0
                    onClicked: section.confirmed(what, () => section.controller.updateProfile(row.pid))
                }
                HButton {
                    objectName: "profileExport:" + row.pid
                    visible: row.usable
                    text: section.t("Exportar", "Export")
                    tip: section.t("Grava uma cópia em Documentos, sem substituir nenhum arquivo", "Writes a copy to Documents without replacing any file")
                    enabled: section.ready
                    onClicked: section.exportTo(row.pid, section.documents)
                }
                HButton {
                    objectName: "profileRemove:" + row.pid
                    readonly property string what: "remove:" + row.pid
                    primary: section.confirming === what
                    text: primary ? section.t("Confirmar exclusão", "Confirm deletion") : section.t("Apagar", "Delete")
                    enabled: section.ready
                    onClicked: section.confirmed(what, () => section.controller.removeProfile(row.pid))
                }
                HButton {
                    visible: section.confirming === "update:" + row.pid || section.confirming === "remove:" + row.pid
                    quiet: true
                    text: section.t("Cancelar", "Cancel")
                    onClicked: section.confirming = ""
                }
            }
        }
    }

    HButton {
        objectName: "profileCopies"
        visible: section.copies.length > 0
        quiet: true
        text: section.showCopies ? section.t("Ocultar versões anteriores", "Hide earlier versions")
              : section.t("Mostrar " + section.studio.counted(section.copies.length, "versão anterior", "versões anteriores"),
                          "Show " + section.studio.counted(section.copies.length, "earlier version", "earlier versions"))
        onClicked: section.showCopies = !section.showCopies
    }
    HText {
        visible: section.showCopies && section.copies.length > 0
        Layout.fillWidth: true
        font.pixelSize: Theme.help
        color: Theme.secondary
        text: section.t("Guardadas antes de cada mudança ou exclusão. Recuperar traz o perfil de volta, sem mexer nos valores ativos.",
                        "Kept before every change or deletion. Recovering brings the profile back without touching the active values.")
    }
    Repeater {
        model: section.showCopies ? section.copies : []
        delegate: RowLayout {
            id: copy
            required property var modelData
            required property int index
            Layout.fillWidth: true
            spacing: 12
            HText { text: copy.modelData.name; font.weight: Font.Medium; wrapMode: Text.Wrap; Layout.fillWidth: true }
            HText { text: Qt.formatDateTime(copy.modelData.time, section.pt ? "dd/MM/yyyy HH:mm:ss" : "yyyy-MM-dd HH:mm:ss"); color: Theme.secondary; wrapMode: Text.NoWrap }
            HButton {
                objectName: "profileRecover:" + copy.index
                quiet: true
                text: section.t("Recuperar", "Recover")
                Accessible.name: text + " " + copy.modelData.name
                enabled: section.ready
                onClicked: section.controller.recoverProfile(copy.modelData.ref)
            }
        }
    }
}
