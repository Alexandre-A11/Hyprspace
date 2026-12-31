#include "ProfileStore.hpp"

#include "SafeFile.hpp"
#include "Values.hpp"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QSet>
#include <QUuid>

#include <algorithm>

namespace Horizon {

static const QString  FORMAT    = QStringLiteral("horizon-studio-profile");
static const QString  LOADED    = QStringLiteral("loaded");
static const QString  EXTENSION = QStringLiteral(".json");
static constexpr int  VERSION   = 1;
static constexpr int  MAX_NAME  = 60;

static ProfileResult failure(const QString& code, const QString& name = {}, const QVariantMap& errors = {}) {
    return {false, code, name, errors, {}};
}

// File codes shared with other operations get the messages written for files.
static ProfileResult failure(const FileChange& change, const QString& name) {
    static const QStringList shared{QStringLiteral("conflict"), QStringLiteral("busy"), QStringLiteral("verify_failed")};
    return failure(shared.contains(change.code) ? QStringLiteral("profile_") + change.code : change.code, name);
}

// Names are shown to people, so they must be visible, short and unable to reorder text.
static bool validName(const QString& name) {
    return !name.isEmpty() && name.size() <= MAX_NAME && name == name.simplified() && name.isValidUtf16() &&
        std::none_of(name.cbegin(), name.cend(), [](QChar c) {
            const auto u = c.unicode();
            return c.category() == QChar::Other_Control || (u >= 0x202a && u <= 0x202e) || (u >= 0x2066 && u <= 0x2069);
        });
}

ProfileStore::ProfileStore(const SettingsSchema& schema, QString dir, QString copiesDir) :
    m_schema(schema), m_dir(std::move(dir)), m_copiesDir(std::move(copiesDir)) {}

QString ProfileStore::filePath(const QString& id) const {
    return QDir(m_dir).filePath(id + EXTENSION);
}

QByteArray ProfileStore::serialize(const QString& name, const QVariantMap& values) const {
    return QJsonDocument(QJsonObject{{QStringLiteral("format"), FORMAT},
                                     {QStringLiteral("version"), VERSION},
                                     {QStringLiteral("name"), name},
                                     {QStringLiteral("values"), QJsonObject::fromVariantMap(values)}})
        .toJson();
}

// Members written in a JSON document. QJsonDocument silently keeps the last of repeated
// ones, so a file is only trusted when both counts agree.
static qsizetype memberCount(const QByteArray& json) {
    qsizetype count    = 0;
    bool      inString = false;
    for (qsizetype i = 0; i < json.size(); ++i) {
        if (inString && json[i] == '\\')
            ++i;
        else if (json[i] == '"')
            inString = !inString;
        else if (!inString && json[i] == ':')
            ++count;
    }
    return count;
}

// The single validation used for stored, imported and recovered profiles.
Profile ProfileStore::parse(const QByteArray& bytes) const {
    Profile out;
    out.state      = QStringLiteral("profile_unrecognized");
    out.revision   = revisionOf(bytes);
    const auto doc = QJsonDocument::fromJson(bytes).object();
    if (doc.value(QStringLiteral("format")) != QJsonValue(FORMAT))
        return out;
    const auto version = doc.value(QStringLiteral("version"));
    if (version.toDouble() > VERSION) {
        out.state = QStringLiteral("newer_format");
        return out;
    }

    out.state         = QStringLiteral("profile_invalid");
    const auto name   = doc.value(QStringLiteral("name")).toString();
    const auto values = doc.value(QStringLiteral("values"));
    if (version != QJsonValue(VERSION) || doc.size() != 4 || !validName(name) || !values.isObject() || values.toObject().isEmpty())
        return out;
    const auto entries = values.toObject();
    if (memberCount(bytes) != doc.size() + entries.size())
        return out;
    out.name = name;

    QVariantMap accepted;
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it) {
        const auto* def = m_schema.find(it.key());
        QString     code;
        if (!def)
            code = QStringLiteral("unknown_key");
        else if (!def->sessionWritable() || !def->isNumeric())
            code = QStringLiteral("not_writable");
        else if (!it.value().isDouble())
            code = QStringLiteral("invalid_type");
        else {
            const auto valid = validateEdit(*def, it.value().toVariant());
            code             = valid.code;
            accepted.insert(it.key(), valid.normalized);
        }
        if (!code.isEmpty())
            out.errors.insert(it.key().left(MAX_NAME), code);
    }
    if (out.errors.isEmpty()) {
        out.state  = LOADED;
        out.values = accepted;
    }
    return out;
}

Profile ProfileStore::read(const QString& path, const QString& id) const {
    const auto file = readFile(path);
    auto       out  = file.exists && file.ok ? parse(file.bytes) : Profile{{}, {}, QStringLiteral("unreadable"), {}, {}, {}};
    out.id          = id;
    return out;
}

QList<Profile> ProfileStore::profiles() const {
    QList<Profile> out;
    for (const auto& file : QDir(m_dir).entryList({QLatin1Char('*') + EXTENSION}, QDir::Files, QDir::Name))
        out.append(read(QDir(m_dir).filePath(file), file.chopped(EXTENSION.size())));
    QCollator order;
    order.setCaseSensitivity(Qt::CaseInsensitive);
    order.setNumericMode(true);
    std::stable_sort(out.begin(), out.end(), [&order](const Profile& a, const Profile& b) { return order.compare(a.name, b.name) < 0; });
    return out;
}

Profile ProfileStore::find(const QString& id) const {
    for (const auto& profile : profiles())
        if (profile.id == id)
            return profile;
    return {};
}

QList<ProfileCopy> ProfileStore::copies() const {
    QSet<QByteArray> seen;
    for (const auto& profile : profiles())
        seen.insert(profile.revision);
    QList<ProfileCopy> all;
    const QDir         root(m_copiesDir);
    for (const auto& id : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        for (const auto& file : QDir(root.filePath(id)).entryList({QLatin1Char('*') + EXTENSION}, QDir::Files)) {
            const auto ref = id + QLatin1Char('/') + file;
            all.append({ref, backupTime(file), read(root.filePath(ref), id)});
        }
    std::sort(all.begin(), all.end(), [](const ProfileCopy& a, const ProfileCopy& b) { return a.time > b.time; });
    QList<ProfileCopy> out;
    for (const auto& copy : std::as_const(all))
        if (copy.profile.state == LOADED && !seen.contains(copy.profile.revision)) {
            seen.insert(copy.profile.revision);
            out.append(copy);
        }
    return out;
}

QVariantMap ProfileStore::capture(const QVariantMap& live, QStringList* leftOut) const {
    QVariantMap out;
    for (const auto& def : m_schema.entries()) {
        if (!def.sessionWritable() || !def.isNumeric()) // text never enters a profile
            continue;
        const auto valid = validateEdit(def, live.value(def.key));
        if (valid.ok)
            out.insert(def.key, valid.normalized);
        else if (leftOut)
            leftOut->append(def.key);
    }
    return out;
}

bool ProfileStore::nameTaken(const QString& name, const QString& exceptId) const {
    const auto all = profiles();
    return std::any_of(all.cbegin(), all.cend(), [&](const Profile& p) {
        return p.id != exceptId && p.name.compare(name, Qt::CaseInsensitive) == 0;
    });
}

QString ProfileStore::freeName(const QString& name, const QString& exceptId) const {
    auto candidate = name;
    for (int n = 2; nameTaken(candidate, exceptId); ++n) {
        const auto suffix = QStringLiteral(" (%1)").arg(n);
        candidate         = name.left(MAX_NAME - suffix.size()).trimmed() + suffix;
    }
    return candidate;
}

ProfileResult ProfileStore::write(const QString& id, const QString& name, const QVariantMap& values, const QByteArray& revision,
                                  const QString& successCode) {
    if (!validName(name))
        return failure(QStringLiteral("profile_name_invalid"));
    const auto bytes  = serialize(name, values);
    const auto parsed = parse(bytes);
    if (parsed.state != LOADED)
        return failure(values.isEmpty() ? QStringLiteral("profile_empty") : parsed.state, name, parsed.errors);
    if (!QDir().mkpath(m_dir) || !QDir().mkpath(m_copiesDir))
        return failure(QStringLiteral("write_failed"), name);
    // Keeps names unique across Studio windows.
    QLockFile lock(QDir(m_copiesDir).filePath(QStringLiteral("profiles.lock")));
    if (!lock.tryLock(0))
        return failure(QStringLiteral("profile_busy"), name);
    if (nameTaken(name, id))
        return failure(QStringLiteral("profile_name_taken"), name);
    const auto change = changeFile(filePath(id), bytes, revision, QDir(m_copiesDir).filePath(id));
    return change.code.isEmpty() ? ProfileResult{true, successCode, name, {}, {}} : failure(change, name);
}

ProfileResult ProfileStore::create(const QString& name, const QVariantMap& values) {
    return write(QUuid::createUuid().toString(QUuid::WithoutBraces), name.simplified(), values, {}, QStringLiteral("profile_created"));
}

ProfileResult ProfileStore::update(const QString& id, const QVariantMap& values, const QByteArray& revision) {
    const auto profile = find(id);
    if (profile.state != LOADED || profile.revision != revision)
        return failure(QStringLiteral("profile_conflict"), profile.name);
    return write(id, profile.name, values, revision, QStringLiteral("profile_updated"));
}

ProfileResult ProfileStore::rename(const QString& id, const QString& name, const QByteArray& revision) {
    const auto profile = find(id);
    if (profile.state != LOADED || profile.revision != revision)
        return failure(QStringLiteral("profile_conflict"), profile.name);
    return write(id, name.simplified(), profile.values, revision, QStringLiteral("profile_renamed"));
}

ProfileResult ProfileStore::remove(const QString& id, const QByteArray& revision) {
    const auto profile = find(id);
    if (profile.id.isEmpty())
        return failure(QStringLiteral("profile_conflict"));
    const auto change = changeFile(filePath(id), std::nullopt, revision, QDir(m_copiesDir).filePath(id));
    return change.code.isEmpty() ? ProfileResult{true, QStringLiteral("profile_removed"), profile.name, {}, {}} : failure(change, profile.name);
}

ProfileResult ProfileStore::recover(const QString& ref) {
    for (const auto& copy : copies())
        if (copy.ref == ref) {
            const auto& p = copy.profile;
            return write(p.id, freeName(p.name, p.id), p.values, readFile(filePath(p.id)).revision(), QStringLiteral("profile_recovered"));
        }
    return failure(QStringLiteral("backup_missing"));
}

ProfileResult ProfileStore::importFile(const QString& path) {
    const auto file = readFile(path);
    if (!file.exists || !file.ok)
        return failure(QStringLiteral("profile_unreadable"));
    const auto profile = parse(file.bytes);
    if (profile.state != LOADED)
        return failure(profile.state, {}, profile.errors);
    return write(QUuid::createUuid().toString(QUuid::WithoutBraces), freeName(profile.name), profile.values, {},
                 QStringLiteral("profile_imported"));
}

ProfileResult ProfileStore::exportTo(const QString& id, const QString& folder) const {
    static const QRegularExpression unsafe(QStringLiteral(R"(^\.|[/\\:*?"<>|])"));

    const auto profile = find(id);
    if (profile.state != LOADED)
        return failure(QStringLiteral("profile_conflict"), profile.name);
    const auto failed = failure(QStringLiteral("profile_export_failed"), profile.name);
    const QDir dir(folder);
    if (folder.isEmpty() || !dir.exists())
        return failed;
    const auto base = QString(profile.name).replace(unsafe, QStringLiteral("-"));
    auto       path = dir.filePath(base + EXTENSION);
    for (int n = 2; QFileInfo::exists(path) || QFileInfo(path).isSymLink(); ++n)
        path = dir.filePath(QStringLiteral("%1 (%2)%3").arg(base).arg(n).arg(EXTENSION));

    const auto bytes = serialize(profile.name, profile.values);
    QFile      file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return failed;
    const bool complete = file.write(bytes) == bytes.size() && file.flush();
    file.close();
    const auto written = readFile(path);
    if (!complete || !written.ok || written.bytes != bytes) {
        QFile::remove(path); // created above
        return failed;
    }
    return {true, QStringLiteral("profile_exported"), profile.name, {}, path};
}

} // namespace Horizon
