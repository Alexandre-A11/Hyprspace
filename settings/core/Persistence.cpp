#include "Persistence.hpp"

#include "SafeFile.hpp"
#include "Values.hpp"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QThread>

namespace Horizon {

static const QString MODULE = QStringLiteral("horizon-studio");

StoragePaths StoragePaths::standard() {
    auto state = qEnvironmentVariable("XDG_STATE_HOME");
    if (!QDir::isAbsolutePath(state))
        state = QDir::homePath() + QStringLiteral("/.local/state");
    return {QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/hypr"),
            state + QStringLiteral("/hyprspace/horizon-studio/backups"),
            QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/hyprspace/horizon-studio/profiles"),
            state + QStringLiteral("/hyprspace/horizon-studio/profile-copies")};
}

Persistence::Persistence(const SettingsSchema& schema, SessionEngine& engine, const StoragePaths& paths, int settleMs) :
    m_schema(schema), m_engine(engine), m_configDir(paths.configDir),
    m_store(schema, QDir(paths.configDir).filePath(MODULE + QStringLiteral(".lua")), paths.backupDir), m_settleMs(settleMs) {}

bool Persistence::integrated() const {
    static const QRegularExpression required(QStringLiteral(R"(\brequire\s*[(,]?\s*["']([\w./-]+)["'])"));
    QStringList   pending{QStringLiteral("hyprland")};
    QSet<QString> seen;
    while (!pending.isEmpty() && seen.size() < 200) {
        const auto module = pending.takeFirst();
        if (seen.contains(module) || module.contains(QStringLiteral("..")))
            continue;
        seen.insert(module);
        QFile file(QDir(m_configDir).filePath(QString(module).replace(QLatin1Char('.'), QLatin1Char('/')) + QStringLiteral(".lua")));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const auto lines = QString::fromUtf8(file.read(1 << 20)).split(QLatin1Char('\n'));
        for (const auto& line : lines) {
            if (line.trimmed().startsWith(QStringLiteral("--")))
                continue;
            for (const auto& match : required.globalMatch(line)) {
                if (match.captured(1) == MODULE)
                    return true;
                pending.append(match.captured(1));
            }
        }
    }
    return false;
}

QVariantMap Persistence::snapshot() const {
    const auto   stored = m_store.load();
    QVariantList backups;
    for (const auto& name : m_store.backups().mid(0, 50)) {
        const auto content = m_store.readBackup(name);
        backups.append(QVariantMap{{QStringLiteral("name"), name},
                                   {QStringLiteral("time"), backupTime(name)},
                                   {QStringLiteral("count"), content.values.size()},
                                   {QStringLiteral("valid"), content.state == QStringLiteral("loaded")}});
    }
    return {{QStringLiteral("state"), stored.state},
            {QStringLiteral("integrated"), integrated()},
            {QStringLiteral("line"), QStringLiteral("pcall(require, \"%1\")").arg(MODULE)},
            {QStringLiteral("path"), QDir(m_configDir).filePath(MODULE + QStringLiteral(".lua"))},
            {QStringLiteral("values"), stored.values},
            {QStringLiteral("revision"), stored.revision},
            {QStringLiteral("backups"), backups}};
}

static OpResult failure(const QString& code, const QString& key = {}) {
    OpResult result;
    result.code = code;
    result.key  = key;
    return result;
}

// Store codes shared with session operations get their own messages.
static OpResult failure(const StoreResult& stored) {
    static const QStringList shared{QStringLiteral("conflict"), QStringLiteral("busy"), QStringLiteral("verify_failed")};
    auto result = failure(shared.contains(stored.code) ? QStringLiteral("file_") + stored.code : stored.code, stored.key);
    if (!stored.key.isEmpty())
        result.errors.insert(stored.key, stored.code);
    return result;
}

// Replacing the file makes Hyprland reload, which discards session-only values.
OpResult Persistence::blocked() const {
    if (!integrated())
        return failure(QStringLiteral("not_integrated"));
    return m_engine.canUndo() ? failure(QStringLiteral("session_pending")) : OpResult{};
}

// Re-reads everything once Hyprland had time to reload and checks what was stored.
OpResult Persistence::settle(const QString& code, const QString& inactiveCode) {
    const auto expected = m_store.load().values;
    OpResult   result;
    QString    differs;
    for (int attempt = 0; attempt < 4; ++attempt) {
        QThread::msleep(m_settleMs);
        result = m_engine.refresh();
        differs.clear();
        for (auto it = expected.cbegin(); it != expected.cend() && differs.isEmpty(); ++it)
            if (!sameValue(*m_schema.find(it.key()), it.value(), result.values.value(it.key())))
                differs = it.key();
        if (differs.isEmpty())
            break;
    }
    result.ok   = differs.isEmpty();
    result.code = result.ok ? code : inactiveCode;
    result.key  = differs;
    return result;
}

OpResult Persistence::save(const QVariantMap& reviewed, const QByteArray& revision) {
    if (!integrated())
        return failure(QStringLiteral("not_integrated"));
    const auto keys = m_engine.journalKeys();
    if (keys.isEmpty()) {
        auto result = failure(QStringLiteral("nothing_to_save"));
        result.ok   = true;
        return result;
    }

    auto       fresh = m_engine.refresh();
    const auto live  = m_engine.journalKeys();
    auto       next  = m_store.load().values; // guarded by `revision` below
    for (const auto& key : keys) {
        const auto value = fresh.values.value(key);
        if (!live.contains(key) || !value.isValid() || !sameValue(*m_schema.find(key), value, reviewed.value(key))) {
            fresh.ok   = false;
            fresh.code = value.isValid() ? QStringLiteral("conflict") : QStringLiteral("read_failed");
            fresh.key  = key;
            return fresh;
        }
        next.insert(key, value);
    }

    const auto stored = m_store.save(next, revision);
    if (!stored.ok)
        return failure(stored);
    m_engine.forget(keys); // now durable: reverted through the file, not session undo
    return settle(stored.code, QStringLiteral("saved_not_active"));
}

OpResult Persistence::remove(const QString& key, const QByteArray& revision) {
    auto stop = blocked();
    if (!stop.code.isEmpty())
        return stop;
    auto next = m_store.load().values;
    if (!next.remove(key))
        return failure(QStringLiteral("file_conflict"));
    const auto stored = m_store.save(next, revision);
    return stored.ok ? settle(QStringLiteral("removed"), QStringLiteral("saved_not_active")) : failure(stored);
}

OpResult Persistence::restore(const QString& backup, const QByteArray& revision) {
    auto stop = blocked();
    if (!stop.code.isEmpty())
        return stop;
    const auto stored = m_store.restore(backup, revision);
    return stored.ok ? settle(QStringLiteral("restored"), QStringLiteral("restored_not_active")) : failure(stored);
}

} // namespace Horizon
