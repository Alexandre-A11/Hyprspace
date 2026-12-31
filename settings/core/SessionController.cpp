#include "SessionController.hpp"

#include "../../src/AppRules.hpp"
#include "Values.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <QtConcurrent/QtConcurrentRun>

namespace Horizon {

SessionController::SessionController(const SettingsSchema& schema, std::unique_ptr<ICommandRunner> runner, QObject* parent) :
    QObject(parent), m_schema(schema), m_runner(std::move(runner)), m_engine(schema, *m_runner), m_catalog(schema.toVariantList()) {
    connect(&m_watcher, &QFutureWatcher<OpResult>::finished, this, &SessionController::complete);
}

SessionController::~SessionController() {
    waitForIdle();
}

void SessionController::waitForIdle() {
    if (m_busy)
        m_watcher.waitForFinished();
}

void SessionController::enableStorage(const StoragePaths& paths, int settleMs) {
    m_persistence = std::make_unique<Persistence>(m_schema, m_engine, paths, settleMs);
    m_profiles    = std::make_unique<ProfileStore>(m_schema, paths.profileDir, paths.profileCopiesDir);
}

bool SessionController::start(const QString& operation, std::function<OpResult()> job) {
    if (m_busy)
        return false;
    m_busy      = true;
    m_operation = operation;
    emit busyChanged();
    m_watcher.setFuture(QtConcurrent::run([this, job = std::move(job)] {
        auto result = job();
        if (m_persistence)
            m_nextStorage = m_persistence->snapshot();
        if (m_profiles)
            m_nextProfileState = profileSnapshot();
        return result;
    }));
    return true;
}

bool SessionController::refresh() {
    return start(QStringLiteral("refresh"), [this] { return m_engine.refresh(); });
}

bool SessionController::apply(const QVariantMap& draft) {
    const auto baseline = m_values;
    return start(QStringLiteral("apply"), [this, draft, baseline] { return m_engine.apply(draft, baseline); });
}

bool SessionController::undo() {
    return start(QStringLiteral("undo"), [this] { return m_engine.undo(); });
}

// One entry per application, in the order Hyprland lists the windows.
static QVariantList openApplications(const QByteArray& clients) {
    QVariantList out;
    QSet<QString> seen;
    for (const auto& item : QJsonDocument::fromJson(clients).array()) {
        const auto window = item.toObject();
        // The class the plugin sees when the window opens.
        auto app = window.value(QStringLiteral("initialClass")).toString();
        if (app.isEmpty())
            app = window.value(QStringLiteral("class")).toString();
        if (app.isEmpty() || seen.contains(app.toLower()))
            continue;
        seen.insert(app.toLower());
        out.append(QVariantMap{{QStringLiteral("app"), app}, {QStringLiteral("title"), window.value(QStringLiteral("title")).toString()}});
    }
    return out;
}

bool SessionController::readApps() {
    return start(QStringLiteral("apps"), [this] {
        const auto listed = m_runner->run({QStringLiteral("-j"), QStringLiteral("clients")}, 1500);
        m_nextOpenApps    = listed.succeeded() ? openApplications(listed.stdOut) : QVariantList{};
        OpResult result;
        result.ok   = listed.succeeded();
        result.code = result.ok ? QStringLiteral("apps_read") : QStringLiteral("apps_unread");
        return result;
    });
}

bool SessionController::save() {
    const auto reviewed = m_values;
    const auto revision = m_storage.value(QStringLiteral("revision")).toByteArray();
    return m_persistence && start(QStringLiteral("save"), [this, reviewed, revision] { return m_persistence->save(reviewed, revision); });
}

bool SessionController::removeSaved(const QString& key) {
    const auto revision = m_storage.value(QStringLiteral("revision")).toByteArray();
    return m_persistence && start(QStringLiteral("remove"), [this, key, revision] { return m_persistence->remove(key, revision); });
}

bool SessionController::restoreBackup(const QString& name) {
    const auto revision = m_storage.value(QStringLiteral("revision")).toByteArray();
    return m_persistence && start(QStringLiteral("restore"), [this, name, revision] { return m_persistence->restore(name, revision); });
}

QVariantMap SessionController::profileSnapshot() const {
    QVariantList items, copies;
    for (const auto& p : m_profiles->profiles())
        items.append(QVariantMap{{QStringLiteral("id"), p.id},
                                 {QStringLiteral("name"), p.name},
                                 {QStringLiteral("state"), p.state},
                                 {QStringLiteral("values"), p.values},
                                 {QStringLiteral("revision"), p.revision}});
    for (const auto& c : m_profiles->copies().mid(0, 50))
        copies.append(QVariantMap{{QStringLiteral("ref"), c.ref},
                                  {QStringLiteral("name"), c.profile.name},
                                  {QStringLiteral("time"), c.time},
                                  {QStringLiteral("count"), c.profile.values.size()}});
    return {{QStringLiteral("items"), items}, {QStringLiteral("copies"), copies}};
}

QByteArray SessionController::profileRevision(const QString& id) const {
    const auto items = m_profileState.value(QStringLiteral("items")).toList();
    for (const auto& item : items)
        if (item.toMap().value(QStringLiteral("id")) == id)
            return item.toMap().value(QStringLiteral("revision")).toByteArray();
    return {};
}

static void report(OpResult& result, const ProfileResult& stored) {
    result.ok      = stored.ok;
    result.code    = stored.code;
    result.subject = stored.name;
    result.detail  = stored.file;
    result.key     = stored.errors.isEmpty() ? QString() : stored.errors.firstKey();
}

bool SessionController::startProfile(std::function<ProfileResult(ProfileStore&)> job) {
    return m_profiles && start(QStringLiteral("profile"), [this, job = std::move(job)] {
        OpResult   result;
        const auto stored = job(*m_profiles);
        report(result, stored);
        result.errors = stored.errors;
        return result;
    });
}

bool SessionController::captureProfile(std::function<ProfileResult(ProfileStore&, const QVariantMap&)> job) {
    return m_profiles && start(QStringLiteral("profile"), [this, job = std::move(job)] {
        auto       result = m_engine.refresh();
        const auto values = m_profiles->capture(result.values, &result.leftOut);
        if (values.isEmpty())
            return result; // already a read failure
        report(result, job(*m_profiles, values));
        if (result.ok && !result.leftOut.isEmpty())
            result.code += QStringLiteral("_partial");
        return result;
    });
}

bool SessionController::createProfile(const QString& name) {
    return captureProfile([name](ProfileStore& store, const QVariantMap& values) { return store.create(name, values); });
}

bool SessionController::updateProfile(const QString& id) {
    return captureProfile([id, revision = profileRevision(id)](ProfileStore& store, const QVariantMap& values) { return store.update(id, values, revision); });
}

bool SessionController::renameProfile(const QString& id, const QString& name) {
    return startProfile([id, name, revision = profileRevision(id)](ProfileStore& store) { return store.rename(id, name, revision); });
}

bool SessionController::removeProfile(const QString& id) {
    return startProfile([id, revision = profileRevision(id)](ProfileStore& store) { return store.remove(id, revision); });
}

bool SessionController::recoverProfile(const QString& ref) {
    return startProfile([ref](ProfileStore& store) { return store.recover(ref); });
}

bool SessionController::importProfile(const QUrl& file) {
    return startProfile([path = file.toLocalFile()](ProfileStore& store) { return store.importFile(path); });
}

bool SessionController::exportProfile(const QString& id, const QUrl& folder) {
    return startProfile([id, path = folder.toLocalFile()](ProfileStore& store) { return store.exportTo(id, path); });
}

void SessionController::complete() {
    const OpResult result = m_watcher.result();

    if (result.complete) {
        // Unread keys are dropped from the baseline: never treat stale values as live.
        m_values     = result.values;
        m_readErrors = result.errors;
        m_loaded     = true;
    } else {
        for (auto it = result.unread.cbegin(); it != result.unread.cend(); ++it) {
            m_values.remove(it.key());
            m_readErrors.insert(it.key(), it.value());
        }
        for (auto it = result.values.cbegin(); it != result.values.cend(); ++it) {
            m_values.insert(it.key(), it.value());
            m_readErrors.remove(it.key());
        }
    }
    m_storage     = m_nextStorage;
    m_profileState = m_nextProfileState;
    m_openApps    = m_nextOpenApps;
    m_canUndo     = m_engine.canUndo();
    m_journalKeys = m_engine.journalKeys();
    m_busy        = false;

    emit stateChanged();
    emit busyChanged();
    emit finished(m_operation, result.toVariantMap());
}

QVariantMap SessionController::validate(const QString& key, const QVariant& value) const {
    const auto* def = m_schema.find(key);
    if (!def)
        return {{QStringLiteral("ok"), false}, {QStringLiteral("code"), QStringLiteral("unknown_key")}};
    if (!def->sessionWritable())
        return {{QStringLiteral("ok"), false}, {QStringLiteral("code"), QStringLiteral("not_writable")}};
    const auto v = validateEdit(*def, value);
    return {{QStringLiteral("ok"), v.ok}, {QStringLiteral("code"), v.code}, {QStringLiteral("value"), v.normalized}};
}

using Hyprspace::AppRules::Placement;

QVariantMap SessionController::appRules(const QString& text) const {
    const auto   parsed = Hyprspace::AppRules::parse(text.toStdString());
    QVariantList rules;
    for (const auto& r : parsed.rules)
        rules.append(QVariantMap{{QStringLiteral("app"), QString::fromStdString(r.app)},
                                 {QStringLiteral("placement"), r.placement == Placement::Own    ? QStringLiteral("own")
                                                               : r.placement == Placement::Here ? QStringLiteral("here")
                                                                                                : QStringLiteral("group")},
                                 {QStringLiteral("group"), QString::fromStdString(r.group)}});
    return {{QStringLiteral("rules"), rules}, {QStringLiteral("clean"), parsed.clean}};
}

QString SessionController::appRulesText(const QVariantList& rules) const {
    std::vector<Hyprspace::AppRules::Rule> out;
    for (const auto& item : rules) {
        const auto rule      = item.toMap();
        const auto placement = rule.value(QStringLiteral("placement")).toString();
        out.push_back({rule.value(QStringLiteral("app")).toString().trimmed().toStdString(),
                       placement == QLatin1String("own")    ? Placement::Own
                       : placement == QLatin1String("here") ? Placement::Here
                                                            : Placement::Group,
                       rule.value(QStringLiteral("group")).toString().trimmed().toStdString()});
    }
    return QString::fromStdString(Hyprspace::AppRules::format(out));
}

bool SessionController::same(const QString& key, const QVariant& a, const QVariant& b) const {
    const auto* def = m_schema.find(key);
    return def && sameValue(*def, a, b);
}

} // namespace Horizon
