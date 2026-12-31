.pragma library

// Localized messages for stable engine/validation codes. Every code needs both languages.
var messages = {
    applied: ["Aplicado nesta sessão, mas ainda não salvo", "Applied to this session, but not saved yet"],
    nothing_to_apply: ["Nada a aplicar: os valores já estão ativos", "Nothing to apply: values are already live"],
    undone: ["Alterações desfeitas. Os valores originais voltaram.", "Changes undone. The original values are back."],
    nothing_to_undo: ["Nada a reverter nesta sessão", "Nothing to undo in this session"],
    refreshed: ["Valores atuais relidos do Hyprland", "Current values re-read from Hyprland"],
    partial_read: ["Alguns valores não puderam ser lidos", "Some values could not be read"],
    read_failed: ["Falha ao ler o valor atual", "Failed to read the current value"],
    conflict: ["O valor mudou fora do Horizon Studio; valores atualizados, revise e aplique de novo", "The value changed outside Horizon Studio; values refreshed, review and apply again"],
    external_change: ["Alterado externamente após a aplicação; não foi sobrescrito", "Changed externally after applying; not overwritten"],
    reverted: ["A aplicação falhou e tudo foi restaurado", "Applying failed and everything was restored"],
    rollback_failed: ["Não foi possível confirmar a restauração. Atualize e confira os valores.", "Could not confirm restoration. Refresh and check the values."],
    write_uncertain: ["Escrita sem confirmação. Pode terminar mais tarde. Atualize e revise os valores.", "Write unconfirmed. It may finish later. Refresh and review the values."],
    refresh_required: ["Atualize e confira o valor antes de aplicar novamente.", "Refresh and check the value before applying again."],
    write_rejected: ["O Hyprland rejeitou o valor", "Hyprland rejected the value"],
    verify_failed: ["A releitura não confirmou o valor", "Readback did not confirm the value"],
    timeout: ["O hyprctl não respondeu a tempo", "hyprctl did not respond in time"],
    process_failed: ["Não foi possível executar o hyprctl", "Could not run hyprctl"],
    missing_option: ["Opção não registrada (plugin carregado?)", "Option not registered (is the plugin loaded?)"],
    malformed_response: ["Resposta inválida do hyprctl", "Invalid response from hyprctl"],
    wrong_option: ["Resposta para outra opção", "Response for a different option"],
    wrong_type: ["Tipo inesperado na resposta", "Unexpected type in response"],
    unknown_key: ["Parâmetro desconhecido", "Unknown setting"],
    not_writable: ["Parâmetro somente leitura nesta versão", "Setting is read-only in this version"],
    invalid_type: ["Digite um número", "Enter a number"],
    not_finite: ["Digite um número finito", "Enter a finite number"],
    not_integer: ["Digite um número inteiro", "Enter a whole number"],
    out_of_range: ["Valor fora do intervalo permitido", "Value outside the allowed range"],
    baseline_missing: ["Valor atual ainda não lido", "Current value not read yet"],
    invalid_payload: ["Dados inválidos", "Invalid data"],
    rollback_failed_key: ["Não restaurado", "Not restored"],
    busy: ["Aguarde a operação em andamento", "Wait for the running operation"],
    saved: ["Salvo. Continua valendo depois de reiniciar.", "Saved. It stays after a restart."],
    nothing_to_save: ["Nada a salvar", "Nothing to save"],
    removed: ["Removido do arquivo. O valor da sua configuração volta quando o Hyprland recarregar.", "Removed from the file. Your configuration's value returns when Hyprland reloads."],
    restored: ["Backup restaurado e valores conferidos", "Backup restored and values checked"],
    saved_not_active: ["Salvo no arquivo, mas o valor ativo é outro. Recarregue o Hyprland. Se continuar assim, carregue o arquivo do Studio por último.", "Saved to the file, but a different value is active. Reload Hyprland. If it stays, load the Studio file last."],
    restored_not_active: ["Backup restaurado no arquivo. Recarregue o Hyprland para ativá-lo.", "Backup restored to the file. Reload Hyprland to activate it."],
    not_integrated: ["A sua configuração ainda não carrega o arquivo do Studio. Veja Perfis e backups.", "Your configuration does not load the Studio file yet. See Profiles & backups."],
    session_pending: ["Salve ou desfaça as alterações da sessão antes de remover ou restaurar.", "Save or undo the session changes before removing or restoring."],
    file_conflict: ["O arquivo do Studio mudou enquanto isso. Revise as opções salvas e tente de novo.", "The Studio file changed meanwhile. Review the saved settings and try again."],
    file_busy: ["Outra janela do Studio está salvando. Tente de novo.", "Another Studio window is saving. Try again."],
    file_verify_failed: ["O arquivo gravado não corresponde ao esperado. Restaure um backup.", "The written file does not match what was expected. Restore a backup."],
    unrecognized: ["O arquivo do Studio foi editado à mão e não será sobrescrito. Restaure um backup para voltar a salvar.", "The Studio file was edited by hand and will not be overwritten. Restore a backup to save again."],
    newer_format: ["O arquivo foi criado por uma versão mais nova do Studio", "The file was created by a newer Studio version"],
    unreadable: ["Não foi possível ler o arquivo do Studio", "Could not read the Studio file"],
    backup_failed: ["Não foi possível criar o backup. Nada foi alterado.", "Could not create the backup. Nothing was changed."],
    backup_missing: ["O backup não existe mais", "The backup no longer exists"],
    backup_invalid: ["O backup não pode ser restaurado", "The backup cannot be restored"],
    profile_created: ["Perfil criado com os valores ativos", "Profile created with the active values"],
    profile_created_partial: ["Perfil criado, mas sem os ajustes que não foram lidos ou estão fora do intervalo", "Profile created, but without the settings that were not read or are out of range"],
    profile_updated: ["Perfil atualizado com os valores ativos. A versão anterior foi guardada.", "Profile updated with the active values. The earlier version was kept."],
    profile_updated_partial: ["Perfil atualizado, mas sem os ajustes que não foram lidos ou estão fora do intervalo", "Profile updated, but without the settings that were not read or are out of range"],
    profile_renamed: ["Perfil renomeado", "Profile renamed"],
    profile_removed: ["Perfil apagado. Dá para recuperá-lo nas versões anteriores.", "Profile deleted. You can recover it from the earlier versions."],
    profile_recovered: ["Perfil recuperado. Os valores ativos não mudaram.", "Profile recovered. The active values did not change."],
    profile_imported: ["Perfil importado. Nada foi aplicado.", "Profile imported. Nothing was applied."],
    profile_exported: ["Perfil exportado e conferido em", "Profile exported and checked at"],
    profile_unread: ["Alguns ajustes do perfil ficaram fora do rascunho, porque o valor atual não foi lido", "Some settings of the profile stayed out of the draft, because their current value was not read"],
    profile_unrecognized: ["O arquivo não é um perfil do Horizon Studio", "The file is not a Horizon Studio profile"],
    profile_invalid: ["O perfil tem dados inválidos. Nada foi alterado.", "The profile has invalid data. Nothing was changed."],
    profile_unreadable: ["Não foi possível ler o arquivo escolhido. Nada foi alterado.", "Could not read the chosen file. Nothing was changed."],
    profile_empty: ["O perfil ficaria sem nenhum ajuste", "The profile would have no settings"],
    profile_name_invalid: ["Use um nome de 1 a 60 caracteres", "Use a name of 1 to 60 characters"],
    profile_name_taken: ["Já existe um perfil com esse nome", "There is already a profile with this name"],
    profile_conflict: ["O perfil mudou enquanto isso. Confira e tente de novo.", "The profile changed meanwhile. Check it and try again."],
    profile_busy: ["Outra janela do Studio está gravando um perfil. Tente de novo.", "Another Studio window is writing a profile. Try again."],
    profile_verify_failed: ["O perfil gravado não corresponde ao esperado. Recupere uma versão anterior.", "The written profile does not match what was expected. Recover an earlier version."],
    profile_export_failed: ["Não foi possível gravar na pasta Documentos", "Could not write to the Documents folder"],
    invalid_rules: ["As regras têm um app ou grupo que não pode ser usado", "The rules have an app or group that cannot be used"],
    write_failed: ["Não foi possível gravar o arquivo. O anterior foi mantido.", "Could not write the file. The previous one was kept."]
}

function message(code, pt) {
    var m = messages[code]
    if (!m)
        return (pt ? "Erro: " : "Error: ") + code
    return pt ? m[0] : m[1]
}

// Why a setting cannot be edited in the session, or "" when it can.
function readOnlyReason(entry, pt) {
    if (entry.sessionWritable)
        return ""
    if (entry.effect === "unsupported")
        return pt ? "Não implementado pelo plugin" : "Not implemented by the plugin"
    if (entry.effect === "reload")
        return pt ? "Só é aplicado ao recarregar a configuração, o que descarta valores da sessão. Ainda não editável no Studio."
                  : "Only applied on config reload, which discards session values. Not editable in Studio yet."
    if (entry.effect === "layout")
        return pt ? "Altera regras de workspace e área reservada. Ainda não editável no Studio."
                  : "Changes workspace rules and reserved area. Not editable in Studio yet."
    if (entry.kind === "Color")
        return pt ? "Cores são somente leitura, para não mascarar o tema Noctalia"
                  : "Colors are read-only, so the Noctalia theme is not masked"
    return pt ? "Texto ainda não editável no Studio" : "Text is not editable in Studio yet"
}

// Section titles inside a page, in display order.
var groups = {
    strip: ["Faixa", "Strip"],
    spacing: ["Espaçamento", "Spacing"],
    gaps: ["Janelas com a visão aberta", "Windows while open"],
    panel: ["Painel", "Panel"],
    thumbs: ["Miniaturas", "Thumbnails"],
    borders: ["Bordas", "Borders"],
    labels: ["Rótulos", "Labels"],
    placement: ["Onde as janelas abrem", "Where windows open"],
    shown: ["O que aparece", "What is shown"],
    opening: ["Abrir e fechar", "Opening and closing"],
    changes: ["Mudanças nas áreas", "Workspace changes"],
    dragging: ["Arraste", "Dragging"],
    curves: ["Curvas", "Curves"],
    closing: ["Fechar", "Closing"],
    windrag: ["Arrastar janelas", "Dragging windows"],
    wsdrag: ["Arrastar áreas", "Dragging workspaces"],
    scroll: ["Rolagem", "Scrolling"],
    gestures: ["Gestos", "Gestures"],
    desktop: ["Tela", "Screen"],
    layers: ["Camadas", "Layers"],
    effects: ["Efeitos", "Effects"]
}

// Settings most people look for first.
var essentials = ["panelHeight", "onBottom", "workspaceWindowOpacity", "panelOpacity", "workspaceRounding",
                  "workspaceGap", "workspaceLabelMode", "showNewWorkspace", "overrideAnimSpeed", "disableBlur"]

// Where the windows of an app open.
var placements = [
    { value: "own", pt: "Área própria", en: "Own workspace" },
    { value: "here", pt: "Onde estou", en: "Where I am" },
    { value: "group", pt: "Com um grupo", en: "With a group" }
]

// Same comparison as the plugin: ASCII letters only.
function sameApp(a, b) {
    function lower(s) { return s.replace(/[A-Z]/g, function(c) { return c.toLowerCase() }) }
    return lower(a) === lower(b)
}

// A readable name for a window class such as "org.gnome.Calculator".
function appName(app) {
    var parts = app.split(".")
    var name = app
    if (parts.length > 2 && parts.every(function(p) { return /^[\w-]+$/.test(p) })) {
        name = parts[parts.length - 1]
        if (/^(desktop|app|client)$/i.test(name))
            name = parts[parts.length - 2]
    }
    name = name.replace(/[-_]+/g, " ").trim() || app
    return name.charAt(0).toUpperCase() + name.slice(1)
}

function sentence(text) { return text.charAt(0).toLowerCase() + text.slice(1) }

function rulesText(rules, pt) {
    return rules.map(function(r) {
        return appName(r.app) + ": " + (r.placement === "group" ? (pt ? "grupo " : "group ") + r.group
                                        : sentence(pick(placements.find(function(p) { return p.value === r.placement }), pt)))
    }).join("; ")
}

function pick(pair, pt) { return pt ? pair.pt : pair.en }
function plain(text) { return text.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "") }

// Accent-insensitive search over both languages, synonyms and the exact key.
function matches(entry, query) {
    var text = plain([entry.name.pt, entry.name.en, entry.help.pt, entry.help.en, entry.keywords || "", entry.key].join(" "))
    return plain(query).trim().split(/\s+/).every(function(word) { return text.indexOf(word) >= 0 })
}

// Groups in order; editable settings before read-only ones.
function sorted(entries) {
    var order = Object.keys(groups)
    return entries.map(function(e, i) { return { e: e, i: i } }).sort(function(a, b) {
        return order.indexOf(a.e.group) - order.indexOf(b.e.group)
            || (b.e.sessionWritable ? 1 : 0) - (a.e.sessionWritable ? 1 : 0) || a.i - b.i
    }).map(function(x) { return x.e })
}

function colorText(v) {
    return typeof v === "string" ? v : "#" + (Number(v) >>> 0).toString(16).padStart(8, "0")
}

function valueText(entry, value, pt) {
    if (value === undefined)
        return "—"
    if (entry.kind === "Color") {
        var color = colorText(value)
        return color.length === 9 && color.slice(0, 3) === "#00" ? (pt ? "Transparente" : "Transparent") : color
    }
    if (entry.format === "appRules") {
        var count = String(value).split(";").filter(function(item) { return item.trim() !== "" }).length
        return count === 0 ? (pt ? "Nenhuma regra" : "No rules") : count + " " + (count === 1 ? (pt ? "regra" : "rule") : (pt ? "regras" : "rules"))
    }
    if (entry.kind === "String")
        return value === "" ? (pt ? "Vazio" : "Empty") : String(value)
    if (entry.kind === "Bool")
        return Number(value) !== 0 ? (pt ? "Ativado" : "On") : (pt ? "Desativado" : "Off")
    if (entry.special && Number(value) === entry.special.value)
        return pick(entry.special, pt)
    if (entry.options) {
        var option = entry.options.find(function(o) { return o.value === Number(value) })
        return option ? pick(option, pt) : String(value)
    }
    var shown = String(Math.round(Number(value) * (entry.scale || 1) * 1e4) / 1e4)
    return (pt ? shown.replace(".", ",") : shown) + (entry.unit ? (entry.unit === "%" ? "%" : " " + entry.unit) : "")
}
