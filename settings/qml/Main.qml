import QtQuick
import QtQuick.Controls.Basic
import QtCore

ApplicationWindow {
    id: root
    visible: true
    width: 1180; height: 820
    minimumWidth: 850; minimumHeight: 600
    title: "Hyprspace Settings | Horizon Studio"
    color: Theme.base
    // Reaches what Studio does not draw itself, such as the file picker.
    palette {
        window: Theme.base; windowText: Theme.ink
        base: Theme.base; alternateBase: Theme.panel; text: Theme.ink; placeholderText: Theme.secondary
        button: Theme.selected; buttonText: Theme.ink; brightText: Theme.ink
        light: Theme.panel; midlight: Theme.selected; mid: Theme.line; dark: Theme.edge
        highlight: Theme.mark; highlightedText: Theme.ink
    }

    property bool leaving: false

    onClosing: function(event) {
        if (leaving)
            return
        if (session.busy) {
            event.accepted = false
            page.statusIsError = false
            page.lastResult = null
            page.status = page.t("Operação em andamento. Confira o resultado antes de fechar.",
                                 "Operation in progress. Review the result before closing.")
        } else if (page.pendingCount > 0 || session.canUndo) {
            event.accepted = false
            leave.open()
        }
    }

    Settings {
        id: prefs
        property bool portuguese: Qt.locale().name.startsWith("pt")
        property bool dark: Qt.styleHints.colorScheme !== Qt.ColorScheme.Light
    }
    Binding { target: Theme; property: "dark"; value: prefs.dark }

    StudioPage {
        id: page
        anchors.fill: parent
        controller: session
        pt: prefs.portuguese
        onLanguageToggled: prefs.portuguese = !prefs.portuguese
        onThemeToggled: prefs.dark = !prefs.dark
    }

    ConfirmDialog {
        id: leave
        objectName: "leaveDialog"
        title: page.t("Fechar sem salvar?", "Close without saving?")
        message: page.pendingCount > 0
                 ? page.t("As alterações no rascunho serão perdidas.", "The changes in the draft will be lost.")
                   + (session.canUndo ? " " + page.t("As já aplicadas continuam ativas só até o Hyprland recarregar.", "Those already applied stay active only until Hyprland reloads.") : "")
                 : page.t("As alterações aplicadas continuam ativas só até o Hyprland recarregar.", "The applied changes stay active only until Hyprland reloads.")
        cancelText: page.t("Continuar aqui", "Stay here")
        acceptText: page.t("Fechar", "Close")
        onAccepted: { root.leaving = true; root.close() }
    }
}
