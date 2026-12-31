#pragma once

#include "Persistence.hpp"
#include "ProfileStore.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

#include <memory>

namespace Horizon {

// QML-facing facade. Runs engine operations one at a time on a worker thread so the
// UI never blocks on hyprctl, and owns the last known live values (the baseline).
class SessionController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY stateChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap values READ values NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap readErrors READ readErrors NOTIFY stateChanged)
    Q_PROPERTY(QStringList journalKeys READ journalKeys NOTIFY stateChanged)
    // Saved overrides as of the last operation (Persistence::snapshot); empty without storage.
    Q_PROPERTY(QVariantMap storage READ storage NOTIFY stateChanged)
    // {items: [{id, name, state, values}], copies: [{ref, name, time, count}]}
    Q_PROPERTY(QVariantMap profiles READ profiles NOTIFY stateChanged)
    // Applications with an open window, as of the last readApps(): [{app, title}]
    Q_PROPERTY(QVariantList openApps READ openApps NOTIFY stateChanged)

  public:
    SessionController(const SettingsSchema& schema, std::unique_ptr<ICommandRunner> runner, QObject* parent = nullptr);
    ~SessionController() override;

    // Enables saving and profiles. Call before the first operation.
    void enableStorage(const StoragePaths& paths, int settleMs = 300);

    QVariantList catalog() const { return m_catalog; }
    bool         busy() const { return m_busy; }
    bool         loaded() const { return m_loaded; }
    bool         canUndo() const { return m_canUndo; }
    QVariantMap  values() const { return m_values; }
    QVariantMap  readErrors() const { return m_readErrors; }
    QStringList  journalKeys() const { return m_journalKeys; }
    QVariantMap  storage() const { return m_storage; }
    QVariantMap  profiles() const { return m_profileState; }
    QVariantList openApps() const { return m_openApps; }

    // Each returns false (and emits nothing) when an operation is already running.
    Q_INVOKABLE bool refresh();
    Q_INVOKABLE bool apply(const QVariantMap& draft);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool readApps(); // only lists windows
    // Durable operations; also false when storage is not enabled.
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool removeSaved(const QString& key);
    Q_INVOKABLE bool restoreBackup(const QString& name);
    // Profile files; also false when storage is not enabled. None of these changes a
    // live value: a profile takes effect through a draft and apply(). Creating and
    // updating read the live values again first.
    Q_INVOKABLE bool createProfile(const QString& name);
    Q_INVOKABLE bool updateProfile(const QString& id);
    Q_INVOKABLE bool renameProfile(const QString& id, const QString& name);
    Q_INVOKABLE bool removeProfile(const QString& id);
    Q_INVOKABLE bool recoverProfile(const QString& ref);
    Q_INVOKABLE bool importProfile(const QUrl& file);
    Q_INVOKABLE bool exportProfile(const QString& id, const QUrl& folder);

    // Single validation source for the UI: {ok, code, value}.
    Q_INVOKABLE QVariantMap validate(const QString& key, const QVariant& value) const;
    Q_INVOKABLE bool        same(const QString& key, const QVariant& a, const QVariant& b) const;

    // Per-app rules as [{app, placement: own|here|group, group}], from and to their text.
    // `clean` is false when hand-written text holds something Studio would drop.
    Q_INVOKABLE QVariantMap appRules(const QString& text) const;
    Q_INVOKABLE QString     appRulesText(const QVariantList& rules) const;

    // Blocks until the running operation, if any, has finished (tests and shutdown).
    void waitForIdle();

  signals:
    void busyChanged();
    void stateChanged();
    void finished(const QString& operation, const QVariantMap& result);

  private:
    bool start(const QString& operation, std::function<OpResult()> job);
    void complete();
    bool startProfile(std::function<ProfileResult(ProfileStore&)> job);
    bool captureProfile(std::function<ProfileResult(ProfileStore&, const QVariantMap&)> job);
    QByteArray  profileRevision(const QString& id) const; // as last shown to the user
    QVariantMap profileSnapshot() const;

    const SettingsSchema&           m_schema;
    std::unique_ptr<ICommandRunner> m_runner;
    SessionEngine                   m_engine;
    std::unique_ptr<Persistence>    m_persistence;
    std::unique_ptr<ProfileStore>   m_profiles;
    QVariantList                    m_catalog;
    QFutureWatcher<OpResult>        m_watcher;
    QString                         m_operation;
    bool                            m_busy    = false;
    bool                            m_loaded  = false;
    bool                            m_canUndo = false;
    QVariantMap                     m_values;
    QVariantMap                     m_readErrors;
    QStringList                     m_journalKeys;
    QVariantMap                     m_storage;
    QVariantMap                     m_nextStorage; // written by the worker, read once it finished
    QVariantMap                     m_profileState;
    QVariantMap                     m_nextProfileState; // like m_nextStorage
    QVariantList                    m_openApps;
    QVariantList                    m_nextOpenApps; // like m_nextStorage
};

} // namespace Horizon
