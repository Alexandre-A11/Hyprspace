#include "OverrideStore.hpp"

#include "SafeFile.hpp"
#include "Values.hpp"

#include <QDir>
#include <QRegularExpression>

namespace Horizon {

static const QByteArray HEADER = "-- Managed by Horizon Studio. Hand edits stop Studio from saving.\n"
                                 "-- Gerenciado pelo Horizon Studio. Edições manuais impedem o salvamento.\n"
                                 "-- horizon-studio-overrides ";
static const QByteArray OPENING = "1\nhl.config({plugin = {overview = {\n";
static const QByteArray CLOSING = "}}})\n";

OverrideStore::OverrideStore(const SettingsSchema& schema, QString filePath, QString backupDir) :
    m_schema(schema), m_path(std::move(filePath)), m_backupDir(std::move(backupDir)) {}

// `values` must be normalized and come from the schema.
QByteArray OverrideStore::serialize(const QVariantMap& values) const {
    QByteArray out = HEADER + OPENING;
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        out += "\t" + it.key().toUtf8() + " = " + luaLiteral(*m_schema.find(it.key()), it.value())->toUtf8() + ",\n";
    return out + CLOSING;
}

StoredOverrides OverrideStore::parse(const QByteArray& bytes) const {
    static const QRegularExpression version(QStringLiteral("^([0-9]+)\n"));
    static const QRegularExpression assignment(QStringLiteral("^\t([A-Za-z][A-Za-z0-9]*) = (?:(-?[0-9]+(?:\\.[0-9]+)?)|\"([A-Za-z0-9._%=:;-]*)\"),$"));

    StoredOverrides out{QStringLiteral("unrecognized"), {}, revisionOf(bytes)};
    if (!bytes.startsWith(HEADER))
        return out;
    const auto format = version.match(QString::fromUtf8(bytes.mid(HEADER.size(), 16)));
    if (format.hasMatch() && format.captured(1).toInt() > 1) {
        out.state = QStringLiteral("newer_format");
        return out;
    }
    if (!bytes.startsWith(HEADER + OPENING) || !bytes.endsWith(CLOSING))
        return out;

    const auto  start = HEADER.size() + OPENING.size();
    const auto  body  = QString::fromUtf8(bytes.mid(start, bytes.size() - start - CLOSING.size()));
    QVariantMap values;
    for (const auto& line : body.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const auto  match = assignment.match(line);
        const auto* def   = match.hasMatch() ? m_schema.find(match.captured(1)) : nullptr;
        const auto  value = match.hasCaptured(3) ? QVariant(match.captured(3)) : QVariant(match.captured(2).toDouble());
        const auto  valid = def && def->sessionWritable() ? validateRestore(*def, value) : Validation{};
        if (!valid.ok)
            return out;
        values.insert(def->key, valid.normalized);
    }
    // Anything the line parser tolerated (order, duplicates, spacing) fails here.
    if (serialize(values) != bytes)
        return out;
    out.state  = QStringLiteral("loaded");
    out.values = values;
    return out;
}

StoredOverrides OverrideStore::load() const {
    const auto file = readFile(m_path);
    if (!file.ok)
        return {QStringLiteral("unreadable"), {}, {}};
    if (!file.exists)
        return {QStringLiteral("missing"), {}, {}};
    return parse(file.bytes);
}

StoreResult OverrideStore::save(const QVariantMap& values, const QByteArray& expectedRevision) {
    QVariantMap normalized;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const auto* def = m_schema.find(it.key());
        if (!def)
            return {false, QStringLiteral("unknown_key"), it.key(), {}, {}};
        if (!def->sessionWritable())
            return {false, QStringLiteral("not_writable"), it.key(), {}, {}};
        const auto valid = validateEdit(*def, it.value());
        if (!valid.ok)
            return {false, valid.code, it.key(), {}, {}};
        normalized.insert(it.key(), valid.normalized);
    }

    const auto current = load();
    if (current.state != QStringLiteral("missing") && current.state != QStringLiteral("loaded"))
        return {false, current.state, {}, {}, {}};
    if (current.revision != expectedRevision)
        return {false, QStringLiteral("conflict"), {}, {}, {}};

    const auto bytes = serialize(normalized);
    if (parse(bytes).values != normalized)
        return {false, QStringLiteral("invalid_payload"), {}, {}, {}};
    if (revisionOf(bytes) == current.revision)
        return {true, QStringLiteral("nothing_to_save"), {}, {}, current.revision};
    return replace(bytes, expectedRevision, QStringLiteral("saved"));
}

QStringList OverrideStore::backups() const {
    return QDir(m_backupDir).entryList({QStringLiteral("*.lua")}, QDir::Files, QDir::Name | QDir::Reversed);
}

StoredOverrides OverrideStore::readBackup(const QString& name) const {
    if (!backups().contains(name))
        return {QStringLiteral("missing"), {}, {}};
    const auto file = readFile(QDir(m_backupDir).filePath(name));
    return file.exists && file.ok ? parse(file.bytes) : StoredOverrides{QStringLiteral("unreadable"), {}, {}};
}

StoreResult OverrideStore::restore(const QString& name, const QByteArray& expectedRevision) {
    if (!backups().contains(name))
        return {false, QStringLiteral("backup_missing"), {}, {}, {}};
    const auto file = readFile(QDir(m_backupDir).filePath(name));
    if (!file.exists || !file.ok || parse(file.bytes).state != QStringLiteral("loaded"))
        return {false, QStringLiteral("backup_invalid"), {}, {}, {}};
    return replace(file.bytes, expectedRevision, QStringLiteral("restored"));
}

StoreResult OverrideStore::replace(const QByteArray& bytes, const QByteArray& expectedRevision, const QString& successCode) {
    const auto change = changeFile(m_path, bytes, expectedRevision, m_backupDir, beforeCommit);
    const bool ok     = change.code.isEmpty();
    return {ok, ok ? successCode : change.code, {}, change.backup, change.revision};
}

} // namespace Horizon
