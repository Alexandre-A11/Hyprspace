#pragma once

#include "OverrideStore.hpp"
#include "SessionEngine.hpp"

namespace Horizon {

struct StoragePaths {
    QString configDir; // directory of hyprland.lua; only the managed file is written there
    QString backupDir;
    QString profileDir;
    QString profileCopiesDir;

    // Standard XDG locations of the current user.
    static StoragePaths standard();
};

// Combines the session engine with the override file. Saving makes the verified
// session changes durable; it never edits the user's configuration to load the file.
// Not thread-safe: SessionController serializes it with the other engine operations.
class Persistence {
  public:
    // `settleMs` is the time given to Hyprland to reload after the file changes.
    Persistence(const SettingsSchema& schema, SessionEngine& engine, const StoragePaths& paths, int settleMs = 300);

    // {state, integrated, line, path, values, revision, backups: [{name, time, count, valid}]}
    QVariantMap snapshot() const;

    // Adds the session changes to the saved overrides. `reviewed` holds the live values
    // shown to the user; anything different by now is a conflict, not saved.
    OpResult save(const QVariantMap& reviewed, const QByteArray& revision);
    // Drops one saved override, handing the setting back to the user's configuration.
    OpResult remove(const QString& key, const QByteArray& revision);
    OpResult restore(const QString& backup, const QByteArray& revision);

    // True when hyprland.lua, or a module it requires, requires the managed file.
    bool integrated() const;

  private:
    OpResult settle(const QString& code, const QString& inactiveCode);
    OpResult blocked() const;

    const SettingsSchema& m_schema;
    SessionEngine&        m_engine;
    QString               m_configDir;
    OverrideStore         m_store;
    int                   m_settleMs;
};

} // namespace Horizon
