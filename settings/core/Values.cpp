#include "Values.hpp"

#include "../../src/AppRules.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <cmath>
#include <cstring>

namespace Horizon {

QString optionName(const QString& key) {
    return QStringLiteral("plugin:overview:") + key;
}

static std::optional<double> toNumber(const QVariant& value) {
    switch (value.typeId()) {
        case QMetaType::Bool: return value.toBool() ? 1.0 : 0.0;
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
        case QMetaType::Double:
        case QMetaType::Float: {
            const double n = value.toDouble();
            return std::isfinite(n) ? std::optional<double>(n) : std::nullopt;
        }
        default: return std::nullopt; // strings are never coerced: typed input only
    }
}

// Edits are stored in canonical form. A restored value keeps the user's own spelling.
static Validation checkRules(const QVariant& value, bool enforceLimits) {
    if (value.typeId() != QMetaType::QString)
        return {false, QStringLiteral("invalid_rules"), {}};
    if (!enforceLimits)
        return {true, {}, value};
    const auto parsed = Hyprspace::AppRules::parse(value.toString().toStdString());
    if (!parsed.clean)
        return {false, QStringLiteral("invalid_rules"), {}};
    return {true, {}, QString::fromStdString(Hyprspace::AppRules::format(parsed.rules))};
}

static Validation check(const SettingDef& def, const QVariant& value, bool enforceLimits) {
    if (def.isAppRules())
        return checkRules(value, enforceLimits);
    if (!def.isNumeric())
        return {false, QStringLiteral("not_writable"), {}};
    if (!value.isValid() || value.isNull())
        return {false, QStringLiteral("invalid_type"), {}};

    const auto number = toNumber(value);
    if (!number) {
        const bool numericType = value.typeId() == QMetaType::Double || value.typeId() == QMetaType::Float;
        return {false, numericType ? QStringLiteral("not_finite") : QStringLiteral("invalid_type"), {}};
    }
    double n = *number;

    if (def.kind == Kind::Float) {
        // getoption prints 6 decimals; round so readback can be verified exactly.
        n = std::round(n * 1e6) / 1e6;
        if (n == 0)
            n = 0; // drop negative zero
        if (enforceLimits && (n < def.min || n > def.max))
            return {false, QStringLiteral("out_of_range"), {}};
        return {true, {}, n};
    }

    if (std::floor(n) != n)
        return {false, QStringLiteral("not_integer"), {}};
    if (std::abs(n) > 9007199254740991.0) // beyond exact double integers
        return {false, QStringLiteral("out_of_range"), {}};
    if (def.kind == Kind::Bool && n != 0 && n != 1)
        return {false, QStringLiteral("out_of_range"), {}};
    if (enforceLimits && (n < def.min || n > def.max))
        return {false, QStringLiteral("out_of_range"), {}};
    return {true, {}, static_cast<qlonglong>(n)};
}

Validation validateEdit(const SettingDef& def, const QVariant& value) {
    return check(def, value, true);
}

Validation validateRestore(const SettingDef& def, const QVariant& value) {
    return check(def, value, false);
}

std::optional<QString> luaLiteral(const SettingDef& def, const QVariant& normalized) {
    if (def.kind == Kind::Bool || def.kind == Kind::Int) {
        if (normalized.typeId() != QMetaType::LongLong)
            return std::nullopt;
        return QString::number(normalized.toLongLong());
    }
    if (def.kind == Kind::Float) {
        if (normalized.typeId() != QMetaType::Double || !std::isfinite(normalized.toDouble()))
            return std::nullopt;
        QString s = QString::number(normalized.toDouble(), 'f', 6);
        while (s.endsWith(QLatin1Char('0')))
            s.chop(1);
        if (s.endsWith(QLatin1Char('.')))
            s.append(QLatin1Char('0')); // keep it a Lua float literal
        return s;
    }
    if (def.isAppRules()) {
        if (normalized.typeId() != QMetaType::QString)
            return std::nullopt;
        QString s(QLatin1Char('"'));
        for (const char c : normalized.toString().toUtf8()) {
            const bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c && std::strchr("._%=:;-", c));
            s += plain ? QString(QLatin1Char(c)) : QStringLiteral("\\%1").arg(static_cast<uchar>(c), 3, 10, QLatin1Char('0'));
        }
        return s + QLatin1Char('"');
    }
    return std::nullopt;
}

std::optional<QString> configExpression(const QList<std::pair<const SettingDef*, QVariant>>& values) {
    static const QRegularExpression keyPattern(QStringLiteral("^[A-Za-z][A-Za-z0-9]*$"));
    if (values.isEmpty())
        return std::nullopt;
    QStringList assignments;
    for (const auto& [def, value] : values) {
        if (!def || !keyPattern.match(def->key).hasMatch())
            return std::nullopt;
        const auto literal = luaLiteral(*def, value);
        if (!literal)
            return std::nullopt;
        assignments.append(def->key + QStringLiteral(" = ") + *literal);
    }
    return QStringLiteral("hl.config({plugin = {overview = {") + assignments.join(QStringLiteral(", ")) + QStringLiteral("}}})");
}

ParsedOption parseGetOption(const SettingDef& def, const QByteArray& response) {
    QJsonParseError error{};
    const auto      doc = QJsonDocument::fromJson(response.trimmed(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return {false, QStringLiteral("malformed_response"), {}};
    const auto o = doc.object();
    if (o.value(QStringLiteral("option")).toString() != optionName(def.key))
        return {false, QStringLiteral("wrong_option"), {}};
    const auto field = o.value(def.getOptionField());
    switch (def.kind) {
        case Kind::String:
            if (!field.isString())
                return {false, QStringLiteral("wrong_type"), {}};
            return {true, {}, field.toString()};
        case Kind::Float:
            if (!field.isDouble())
                return {false, QStringLiteral("wrong_type"), {}};
            return {true, {}, field.toDouble()};
        default: {
            if (!field.isDouble())
                return {false, QStringLiteral("wrong_type"), {}};
            const double n = field.toDouble();
            if (std::floor(n) != n)
                return {false, QStringLiteral("wrong_type"), {}};
            return {true, {}, static_cast<qlonglong>(n)};
        }
    }
}

bool sameValue(const SettingDef& def, const QVariant& a, const QVariant& b) {
    if (def.kind == Kind::String)
        return a.typeId() == QMetaType::QString && b.typeId() == QMetaType::QString && a.toString() == b.toString();
    const auto x = toNumber(a), y = toNumber(b);
    if (!x || !y)
        return false;
    if (def.kind == Kind::Float)
        return std::round(*x * 1e6) == std::round(*y * 1e6);
    return *x == *y;
}

} // namespace Horizon
