import QtQuick
import QtQuick.Controls.Basic

// Numeric entry in display units that only commits when editing finishes (Enter or focus
// loss). While the user types, the text is never rewritten, so partial input such as "0."
// or "-" survives. Accepts "," as decimal separator.
TextField {
    id: field

    property real value: 0         // stored units
    property real scale_: 1        // display units per stored unit
    property bool integral: true
    property string unit: ""
    property var special: null     // {value, text}: shown as text, e.g. "Automatic"
    property bool commaDecimal: false
    property bool invalid: false

    signal committed(real number)
    signal rejected(string code)
    signal searchRequested()

    function format(v) {
        const n = Number(v)
        if (!isFinite(n))
            return ""
        if (special && n === special.value)
            return special.text
        const shown = String(integral ? Math.round(n) : Math.round(n * scale_ * 1e4) / 1e4)
        return commaDecimal ? shown.replace(".", ",") : shown
    }

    function commit() {
        const source = text.trim().replace(",", ".")
        const n = special && source.toLowerCase() === special.text.toLowerCase() ? special.value * scale_ : Number(source)
        if (source === "" || !isFinite(n)) {
            invalid = true
            rejected(source === "" ? "invalid_type" : "not_finite")
        } else {
            invalid = false
            committed(n / scale_)
        }
        // Show the authoritative value (draft or live) once the edit is processed.
        settle.restart()
    }

    // Owned by the field, so nothing runs after the row is gone.
    Timer { id: settle; interval: 0; onTriggered: if (!field.activeFocus) field.text = field.format(field.value) }

    selectByMouse: true
    horizontalAlignment: TextInput.AlignRight
    implicitHeight: 34
    leftPadding: 10
    rightPadding: suffix.visible ? suffix.width + 14 : 10
    color: Theme.ink
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentInk
    font.family: Theme.family
    font.pixelSize: Theme.help
    opacity: enabled ? 1 : 0.6
    background: Rectangle {
        radius: Theme.radius
        color: Theme.panel
        border.width: field.activeFocus ? 2 : 1
        border.color: field.invalid ? Theme.danger : field.activeFocus ? Theme.focus : Theme.line
        HText {
            id: suffix
            visible: field.unit !== "" && !(field.special && field.text === field.special.text)
            text: field.unit
            wrapMode: Text.NoWrap
            color: Theme.secondary
            font.pixelSize: Theme.caption
            anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter }
        }
    }

    Component.onCompleted: text = format(value)
    onValueChanged: if (!activeFocus) text = format(value)
    onSpecialChanged: if (!activeFocus) text = format(value)
    onCommaDecimalChanged: if (!activeFocus) text = format(value)
    onActiveFocusChanged: {
        if (activeFocus)
            selectAll()
        else if (!invalid)
            text = format(value)
    }
    onEditingFinished: commit()
    onTextEdited: invalid = false
    Keys.onShortcutOverride: event => { if (event.key === Qt.Key_Escape && (invalid || text !== format(value))) event.accepted = true }
    // Text inputs keep Ctrl+K for themselves (delete to end of line).
    Keys.onPressed: event => {
        if (event.key === Qt.Key_K && event.modifiers === Qt.ControlModifier) {
            event.accepted = true
            field.searchRequested()
        }
    }
    // First Escape restores the value; the next one belongs to the page.
    Keys.onEscapePressed: { text = format(value); invalid = false; selectAll() }
}
