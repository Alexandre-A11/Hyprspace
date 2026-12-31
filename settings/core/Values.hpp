#pragma once

#include "SettingsSchema.hpp"

#include <QByteArray>
#include <QString>
#include <QVariant>

#include <optional>
#include <utility>

namespace Horizon {

struct Validation {
    bool     ok = false;
    QString  code;       // stable error code when !ok
    QVariant normalized; // qlonglong for Bool/Int, double for Float, QString for rules
};

// Validates a value typed by the user against type and edit limits.
Validation validateEdit(const SettingDef& def, const QVariant& value);
// Validates a value being restored (undo / rollback): type only, no edit limits,
// so originals outside the editor range can always be restored.
Validation validateRestore(const SettingDef& def, const QVariant& value);

// Lua literal for a normalized value; nullopt for unsupported kinds. Text is written in
// plain ASCII with every other byte escaped, so no value can end the literal.
std::optional<QString> luaLiteral(const SettingDef& def, const QVariant& normalized);

// Builds `hl.config({plugin = {overview = {k = v, ...}}})`. Keys must come from the
// schema; values must already be normalized. Returns nullopt on any invalid pair.
std::optional<QString> configExpression(const QList<std::pair<const SettingDef*, QVariant>>& values);

struct ParsedOption {
    bool     ok = false;
    QString  code; // malformed_response | wrong_option | wrong_type
    QVariant value;
};

// Parses one `hyprctl -j getoption plugin:overview:<key>` response.
ParsedOption parseGetOption(const SettingDef& def, const QByteArray& response);

// Equality as observable through getoption (floats are printed with 6 decimals).
bool sameValue(const SettingDef& def, const QVariant& a, const QVariant& b);

QString optionName(const QString& key);

} // namespace Horizon
