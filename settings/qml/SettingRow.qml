import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Strings.js" as Strings

// One setting: name, help, state and the control that fits its value. In review it shows
// the change instead. Read-only settings explain why.
ColumnLayout {
    id: row

    required property var entry
    required property var studio
    property bool reviewing: false

    readonly property string key: entry.key
    readonly property bool pt: studio.pt
    readonly property bool hasLive: studio.hasLive(key)
    readonly property bool pending: studio.draft[key] !== undefined
    readonly property bool unsaved: studio.sessionKeys.indexOf(key) >= 0
    readonly property bool stored: studio.savedValues[key] !== undefined
    readonly property bool editable: entry.sessionWritable && hasLive && !studio.busy
    readonly property var current: studio.val(key)
    readonly property bool numeric: (entry.kind === "Int" || entry.kind === "Float") && !entry.options
    readonly property bool compact: studio.rowWidth < 600
    readonly property string name: Strings.pick(entry.name, pt)
    property string errorCode: ""
    readonly property string error: errorCode === "" ? "" : Strings.message(errorCode, pt)

    function submit(value) {
        errorCode = studio.edit(key, value)
        return errorCode === ""
    }
    function shown(v) {
        // The review spells the rules out.
        const rules = reviewing && entry.format === "appRules" && v !== undefined ? studio.controller.appRules(v).rules : []
        return rules.length > 0 ? Strings.rulesText(rules, pt) : Strings.valueText(entry, v, pt)
    }

    spacing: 0
    Layout.fillWidth: true

    Connections {
        target: row.studio
        function onDraftCleared() { row.errorCode = "" }
    }

    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

    GridLayout {
        Layout.fillWidth: true
        Layout.topMargin: 11
        Layout.bottomMargin: 11
        columns: row.compact && !row.reviewing ? 1 : 2
        columnSpacing: 20
        rowSpacing: 8

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            HText {
                objectName: "name:" + row.key
                Layout.fillWidth: true
                text: row.name
                font.weight: Font.DemiBold
                color: row.pending ? Theme.accent : Theme.ink
            }
            HText {
                Layout.fillWidth: true
                visible: !row.reviewing
                text: Strings.pick(row.entry.help, row.pt)
                font.pixelSize: Theme.help
                color: Theme.secondary
            }
            HText {
                objectName: "state:" + row.key
                Layout.fillWidth: true
                visible: text !== ""
                font.pixelSize: row.reviewing ? Theme.help : Theme.caption
                text: row.pending ? (row.reviewing ? "" : row.studio.t("Rascunho · ", "Draft · ")) + row.shown(row.studio.live[row.key]) + "  →  " + row.shown(row.studio.draft[row.key])
                      : !row.entry.sessionWritable ? ""
                      : !row.hasLive ? row.studio.t("Valor atual ainda não lido", "Current value not read yet")
                      : row.unsaved ? row.studio.t("Aplicado nesta sessão, ainda não salvo", "Applied to this session, not saved yet")
                      : row.stored ? row.studio.t("Salvo pelo Studio", "Saved by Studio") : ""
                color: row.pending ? Theme.accent : row.unsaved ? Theme.warning : row.stored ? Theme.success : Theme.secondary
            }
            HText {
                objectName: "key:" + row.key
                Layout.fillWidth: true
                visible: row.studio.advanced && !row.reviewing
                text: row.key
                font.family: "monospace"
                font.pixelSize: Theme.caption
                color: Theme.secondary
            }
            RowLayout {
                visible: note.text !== ""
                spacing: 6
                Glyph {
                    objectName: "noteIcon:" + row.key
                    visible: note.failed
                    name: "warning"
                    color: Theme.danger
                    implicitWidth: 15; implicitHeight: 15
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 1
                }
                HText {
                    id: note
                    objectName: "note:" + row.key
                    Layout.fillWidth: true
                    readonly property bool failed: row.error !== "" || row.studio.operationErrors[row.key] !== undefined || (!row.hasLive && row.studio.readErrors[row.key] !== undefined)
                    text: row.error !== "" ? row.error
                          : !row.hasLive && row.studio.readErrors[row.key] !== undefined ? Strings.message(row.studio.readErrors[row.key], row.pt)
                          : row.studio.operationErrors[row.key] !== undefined ? Strings.message(row.studio.operationErrors[row.key], row.pt)
                          : Strings.readOnlyReason(row.entry, row.pt)
                    font.pixelSize: Theme.caption
                    color: failed ? Theme.danger : Theme.secondary
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            Layout.fillWidth: row.compact && !row.reviewing
            spacing: 8

            HButton {
                objectName: "drop:" + row.key
                visible: row.reviewing
                quiet: true
                text: row.studio.t("Retirar", "Leave out")
                enabled: !row.studio.busy
                onClicked: row.studio.leaveOut(row.key)
                Accessible.name: text + " " + row.name
            }

            Rectangle {
                visible: !row.reviewing && row.entry.kind === "Color"
                implicitWidth: 26; implicitHeight: 26; radius: 6
                color: visible ? Strings.colorText(row.current) : "transparent"
                border.color: Theme.edge
            }
            HText {
                visible: !row.reviewing && !row.entry.sessionWritable
                text: row.shown(row.current)
                color: Theme.secondary
                font.pixelSize: Theme.help
                font.family: text.charAt(0) === "#" ? "monospace" : Theme.family
            }

            Row {
                visible: !row.reviewing && row.entry.sessionWritable && !!row.entry.options
                spacing: 4
                Repeater {
                    model: row.entry.options || []
                    delegate: HButton {
                        required property var modelData
                        objectName: "option:" + row.key + ":" + modelData.value
                        text: Strings.pick(modelData, row.pt)
                        horizontalPadding: 10
                        marked: Number(row.current) === modelData.value
                        enabled: row.editable
                        Accessible.role: Accessible.RadioButton
                        Accessible.checked: marked
                        Accessible.name: row.name + ": " + text
                        onClicked: row.submit(modelData.value)
                    }
                }
            }

            HButton {
                objectName: "rules:" + row.key
                visible: !row.reviewing && row.entry.format === "appRules" && !row.studio.rulesPage
                text: row.studio.t("Editar regras", "Edit rules")
                onClicked: row.studio.go(8)
            }

            HSwitch {
                objectName: "switch:" + row.key
                visible: !row.reviewing && row.entry.sessionWritable && row.entry.kind === "Bool"
                enabled: row.editable
                checked: Number(row.current) !== 0
                onToggled: row.submit(checked ? 1 : 0)
                Accessible.name: row.name
            }

            HSlider {
                objectName: "slider:" + row.key
                visible: !row.reviewing && row.entry.sessionWritable && row.numeric
                enabled: row.editable
                Layout.preferredWidth: row.studio.rowWidth < 760 ? 120 : 180
                Layout.fillWidth: row.compact
                from: Math.min(row.entry.softMin ?? 0, Number(row.current))
                to: Math.max(row.entry.softMax ?? 1, Number(row.current))
                stepSize: row.entry.step ?? 1
                value: Number(row.current)
                onMoved: row.submit(Number(value.toFixed(row.entry.decimals ?? 0)))
                Accessible.name: row.name
            }

            NumberField {
                objectName: "number:" + row.key
                visible: !row.reviewing && row.entry.sessionWritable && row.numeric
                enabled: row.editable
                readOnly: !row.editable
                Layout.preferredWidth: row.entry.special ? 128 : 84
                value: Number(row.current)
                scale_: row.entry.scale ?? 1
                integral: row.entry.kind !== "Float"
                unit: row.entry.unit ?? ""
                special: row.entry.special ? { value: row.entry.special.value, text: Strings.pick(row.entry.special, row.pt) } : null
                commaDecimal: row.pt
                invalid: row.errorCode !== ""
                onCommitted: number => row.submit(number)
                onRejected: code => row.errorCode = code
                onSearchRequested: row.studio.focusSearch()
                Accessible.name: row.name
            }

            HButton {
                objectName: "default:" + row.key
                visible: !row.reviewing && row.entry.sessionWritable
                enabled: row.editable && !row.studio.controller.same(row.key, row.current, row.entry.default)
                quiet: true
                glyph: "reset"
                horizontalPadding: 9
                tip: row.studio.t("Usar o padrão: ", "Use the default: ") + row.shown(row.entry.default)
                Accessible.name: row.studio.t("Usar o padrão de ", "Use the default for ") + row.name
                onClicked: row.submit(row.entry.default)
            }
        }
    }
}
