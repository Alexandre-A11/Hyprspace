#include "SettingsSchema.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace Horizon {

QString SettingDef::getOptionField() const {
    switch (kind) {
        case Kind::Float: return QStringLiteral("float");
        case Kind::String: return QStringLiteral("str");
        default: return QStringLiteral("int");
    }
}

QString kindName(Kind kind) {
    switch (kind) {
        case Kind::Bool: return QStringLiteral("Bool");
        case Kind::Int: return QStringLiteral("Int");
        case Kind::Float: return QStringLiteral("Float");
        case Kind::Color: return QStringLiteral("Color");
        case Kind::String: return QStringLiteral("String");
    }
    return {};
}

QString effectName(Effect effect) {
    switch (effect) {
        case Effect::Session: return QStringLiteral("session");
        case Effect::Reload: return QStringLiteral("reload");
        case Effect::Layout: return QStringLiteral("layout");
        case Effect::Unsupported: return QStringLiteral("unsupported");
    }
    return {};
}

static bool parseKind(const QString& s, Kind* out) {
    for (Kind k : {Kind::Bool, Kind::Int, Kind::Float, Kind::Color, Kind::String})
        if (kindName(k) == s) {
            *out = k;
            return true;
        }
    return false;
}

static bool parseEffect(const QString& s, Effect* out) {
    for (Effect e : {Effect::Session, Effect::Reload, Effect::Layout, Effect::Unsupported})
        if (effectName(e) == s) {
            *out = e;
            return true;
        }
    return false;
}

SettingsSchema SettingsSchema::fromJson(const QByteArray& json, QString* error) {
    auto fail = [&](const QString& message) {
        if (error)
            *error = message;
        return SettingsSchema{};
    };

    QJsonParseError parseError{};
    const auto      doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("schema is not a JSON object: %1").arg(parseError.errorString()));

    const auto root = doc.object();
    const auto list = root.value(QStringLiteral("entries"));
    if (!list.isArray() || list.toArray().isEmpty())
        return fail(QStringLiteral("schema has no entries"));

    static const QRegularExpression keyPattern(QStringLiteral("^[A-Za-z][A-Za-z0-9]*$"));

    SettingsSchema schema;
    schema.m_version = root.value(QStringLiteral("schemaVersion")).toInt();
    if (schema.m_version != 1)
        return fail(QStringLiteral("unsupported schema version %1").arg(schema.m_version));

    for (const auto& item : list.toArray()) {
        const auto o = item.toObject();
        SettingDef d;
        d.key = o.value(QStringLiteral("key")).toString();
        if (!keyPattern.match(d.key).hasMatch())
            return fail(QStringLiteral("invalid key '%1'").arg(d.key));
        if (schema.m_index.contains(d.key))
            return fail(QStringLiteral("duplicate key '%1'").arg(d.key));
        if (!parseKind(o.value(QStringLiteral("kind")).toString(), &d.kind))
            return fail(QStringLiteral("invalid kind for '%1'").arg(d.key));
        if (!parseEffect(o.value(QStringLiteral("effect")).toString(), &d.effect))
            return fail(QStringLiteral("invalid effect for '%1'").arg(d.key));
        d.defaultValue = o.value(QStringLiteral("default")).toVariant();
        d.category     = o.value(QStringLiteral("category")).toInt();
        d.advanced     = o.value(QStringLiteral("advanced")).toBool();
        for (const char* field : {"name", "help", "group", "unit", "scale", "special", "options", "keywords"})
            if (o.contains(QLatin1String(field)))
                d.text.insert(QLatin1String(field), o.value(QLatin1String(field)).toVariant());
        d.available    = o.value(QStringLiteral("available")).toBool(true);
        d.format       = o.value(QStringLiteral("format")).toString();
        if (!d.format.isEmpty() && !d.isAppRules())
            return fail(QStringLiteral("invalid format for '%1'").arg(d.key));
        if (d.isNumeric()) {
            for (const char* field : {"min", "max", "softMin", "softMax", "step", "decimals"})
                if (!o.value(QLatin1String(field)).isDouble())
                    return fail(QStringLiteral("numeric entry '%1' lacks '%2'").arg(d.key, QLatin1String(field)));
            d.min      = o.value(QStringLiteral("min")).toDouble();
            d.max      = o.value(QStringLiteral("max")).toDouble();
            d.softMin  = o.value(QStringLiteral("softMin")).toDouble();
            d.softMax  = o.value(QStringLiteral("softMax")).toDouble();
            d.step     = o.value(QStringLiteral("step")).toDouble();
            d.decimals = o.value(QStringLiteral("decimals")).toInt();
            if (!(d.min <= d.softMin && d.softMin <= d.softMax && d.softMax <= d.max) || d.step <= 0 || d.decimals < 0 || d.decimals > 6)
                return fail(QStringLiteral("inconsistent limits for '%1'").arg(d.key));
            if (d.kind != Kind::Float && d.decimals != 0)
                return fail(QStringLiteral("integral entry '%1' declares decimals").arg(d.key));
        }
        schema.m_index.insert(d.key, schema.m_entries.size());
        schema.m_entries.append(d);
    }
    return schema;
}

const SettingsSchema& SettingsSchema::builtin() {
    static const SettingsSchema schema = [] {
        QFile file(QStringLiteral(":/horizon/schema/settings.json"));
        if (!file.open(QIODevice::ReadOnly))
            qFatal("Horizon: built-in schema resource is missing");
        QString error;
        auto    parsed = fromJson(file.readAll(), &error);
        if (!parsed.isValid())
            qFatal("Horizon: built-in schema is invalid: %s", qPrintable(error));
        return parsed;
    }();
    return schema;
}

const SettingDef* SettingsSchema::find(const QString& key) const {
    const auto it = m_index.constFind(key);
    return it == m_index.cend() ? nullptr : &m_entries.at(*it);
}

QStringList SettingsSchema::keys() const {
    QStringList out;
    out.reserve(m_entries.size());
    for (const auto& d : m_entries)
        out.append(d.key);
    return out;
}

QVariantList SettingsSchema::toVariantList() const {
    QVariantList out;
    out.reserve(m_entries.size());
    for (const auto& d : m_entries) {
        QVariantMap m{
            {QStringLiteral("key"), d.key},
            {QStringLiteral("kind"), kindName(d.kind)},
            {QStringLiteral("default"), d.defaultValue},
            {QStringLiteral("category"), d.category},
            {QStringLiteral("advanced"), d.advanced},
            {QStringLiteral("available"), d.available},
            {QStringLiteral("effect"), effectName(d.effect)},
            {QStringLiteral("sessionWritable"), d.sessionWritable()},
            {QStringLiteral("format"), d.format},
        };
        if (d.isNumeric()) {
            m.insert(QStringLiteral("min"), d.min);
            m.insert(QStringLiteral("max"), d.max);
            m.insert(QStringLiteral("softMin"), d.softMin);
            m.insert(QStringLiteral("softMax"), d.softMax);
            m.insert(QStringLiteral("step"), d.step);
            m.insert(QStringLiteral("decimals"), d.decimals);
        }
        m.insert(d.text);
        out.append(m);
    }
    return out;
}

} // namespace Horizon
