import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Strings.js" as Strings

// Profiles, saved overrides and their backups. Storage state comes from controller.storage; every action
// goes through the controller, which rejects stale or unsafe requests.
HScroll {
    id: panel

    required property var studio
    readonly property bool pt: studio.pt
    readonly property var storage: studio.storage
    readonly property var saved: storage.values || ({})
    readonly property var backups: storage.backups || []
    readonly property bool readable: storage.state === "loaded" || storage.state === "missing"
    // Changing the file reloads Hyprland, which would discard session-only values.
    readonly property bool canChange: studio.integrated && !studio.busy && !studio.controller.canUndo
    property string confirming: ""

    function t(p, e) { return studio.t(p, e) }

    component Title: HText { font.pixelSize: 16; font.weight: Font.DemiBold; Layout.fillWidth: true }
    component Info: HText { font.pixelSize: Theme.help; color: Theme.secondary; Layout.fillWidth: true }
    component Rule: Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

    ColumnLayout {
        x: panel.studio.margin
        width: panel.availableWidth - 2 * panel.studio.margin
        spacing: 8

        Rectangle {
            objectName: "integrationCard"
            visible: panel.studio.controller.loaded && !panel.studio.integrated
            Layout.fillWidth: true
            Layout.topMargin: 14
            implicitHeight: setup.implicitHeight + 32
            radius: 10
            color: Theme.panel
            border.color: Theme.warning
            ColumnLayout {
                id: setup
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
                spacing: 8
                Title { text: panel.t("Ative o salvamento", "Enable saving") }
                Info {
                    text: panel.t("O Studio não altera a sua configuração. Adicione esta linha ao final do hyprland.lua, depois do carregamento do Hyprspace. Em seguida, recarregue o Hyprland e atualize os valores aqui.",
                                  "Studio does not change your configuration. Add this line at the end of hyprland.lua, after Hyprspace is loaded. Then reload Hyprland and refresh the values here.")
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    HField {
                        id: line
                        objectName: "integrationLine"
                        Layout.fillWidth: true
                        readOnly: true
                        font.family: "monospace"
                        text: panel.storage.line || ""
                        Accessible.name: panel.t("Linha de carregamento", "Loading line")
                        onSearchRequested: panel.studio.focusSearch()
                    }
                    HButton {
                        text: panel.t("Copiar", "Copy")
                        onClicked: { line.selectAll(); line.copy(); line.deselect() }
                    }
                }
            }
        }

        ProfileSection {
            objectName: "profileSection"
            studio: panel.studio
            Layout.fillWidth: true
            Layout.topMargin: 14
        }

        Title { text: panel.t("Opções salvas", "Saved settings"); Layout.topMargin: 22 }
        Info {
            objectName: "savedInfo"
            readonly property int count: Object.keys(panel.saved).length
            text: !panel.studio.controller.loaded ? panel.t("Lendo…", "Reading…")
                  : !panel.readable ? Strings.message(panel.storage.state, panel.pt)
                  : count === 0 ? panel.t("Nenhuma opção salva. Todos os valores vêm da sua configuração.",
                                          "No saved settings. Every value comes from your configuration.")
                  : panel.t("Estes valores têm prioridade sobre a sua configuração. Remover um deles devolve o controle a ela.",
                            "These values take priority over your configuration. Removing one hands control back to it.")
            color: panel.readable || !panel.studio.controller.loaded ? Theme.secondary : Theme.danger
        }
        Info {
            objectName: "sessionHint"
            visible: panel.studio.controller.canUndo && panel.studio.integrated
            text: Strings.message("session_pending", panel.pt)
            color: Theme.warning
        }
        Repeater {
            model: Object.keys(panel.saved)
            delegate: ColumnLayout {
                id: savedRow
                required property string modelData
                readonly property var entry: panel.studio.byKey[modelData]
                Layout.fillWidth: true
                spacing: 6
                Rule {}
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    HText { text: Strings.pick(savedRow.entry.name, panel.pt); font.weight: Font.Medium; Layout.fillWidth: true }
                    HText { text: Strings.valueText(savedRow.entry, panel.saved[savedRow.modelData], panel.pt); color: Theme.secondary }
                    HButton {
                        objectName: "remove:" + savedRow.modelData
                        quiet: true
                        text: panel.t("Remover", "Remove")
                        enabled: panel.canChange
                        onClicked: panel.studio.controller.removeSaved(savedRow.modelData)
                        Accessible.name: text + " " + Strings.pick(savedRow.entry.name, panel.pt)
                    }
                }
            }
        }

        Title { text: "Backups"; Layout.topMargin: 22 }
        Info {
            text: panel.backups.length === 0
                  ? panel.t("Ainda não há backups. Um é criado antes de cada alteração do arquivo.", "No backups yet. One is made before every change to the file.")
                  : panel.t("Restaurar substitui todas as opções salvas. O estado atual também vira um backup.",
                            "Restoring replaces every saved setting. The current state becomes a backup too.")
        }
        Repeater {
            model: panel.backups
            delegate: ColumnLayout {
                id: backupRow
                required property var modelData
                required property int index
                readonly property bool asking: panel.confirming === modelData.name
                Layout.fillWidth: true
                spacing: 6
                Rule {}
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    HText {
                        text: Qt.formatDateTime(backupRow.modelData.time, panel.pt ? "dd/MM/yyyy HH:mm:ss" : "yyyy-MM-dd HH:mm:ss")
                        font.weight: Font.Medium
                        wrapMode: Text.NoWrap
                    }
                    HText {
                        text: !backupRow.modelData.valid ? panel.t("editado à mão ou danificado", "hand-edited or damaged")
                              : panel.t(panel.studio.counted(backupRow.modelData.count, "opção", "opções"), panel.studio.counted(backupRow.modelData.count, "setting", "settings"))
                        color: Theme.secondary
                        Layout.fillWidth: true
                    }
                    HButton {
                        visible: backupRow.asking
                        quiet: true
                        text: panel.t("Cancelar", "Cancel")
                        onClicked: panel.confirming = ""
                    }
                    HButton {
                        objectName: "restore:" + backupRow.index
                        quiet: !backupRow.asking
                        primary: backupRow.asking
                        text: backupRow.asking ? panel.t("Confirmar", "Confirm") : panel.t("Restaurar", "Restore")
                        enabled: panel.canChange && backupRow.modelData.valid
                        onClicked: {
                            const name = backupRow.modelData.name
                            if (backupRow.asking) {
                                panel.confirming = ""
                                panel.studio.controller.restoreBackup(name)
                            } else {
                                panel.confirming = name
                            }
                        }
                    }
                }
            }
        }

        Rule { Layout.topMargin: 16 }
        Info {
            text: panel.t("Arquivo: ", "File: ") + (panel.storage.path || "")
            font.pixelSize: Theme.caption
            wrapMode: Text.WrapAnywhere
            Layout.bottomMargin: 16
        }
    }
}
