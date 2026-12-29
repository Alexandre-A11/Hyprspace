#pragma once

#include "CommandRunner.hpp"
#include "SettingsSchema.hpp"

#include <QMap>
#include <QSet>
#include <QVariantMap>

namespace Horizon {

// Outcome of one engine operation. `code` is a stable identifier the UI localizes.
// Success codes: applied, nothing_to_apply, undone, nothing_to_undo, refreshed.
struct OpResult {
    bool        ok = false;
    QString     code;
    QString     key;     // first offending key, if any
    QString     detail;  // raw compositor message, or the exported file; not localized
    QVariantMap values;  // freshly read values, keyed by setting key
    QVariantMap errors;  // per-key error codes
    QVariantMap unread;  // unavailable keys to evict from the controller baseline
    QStringList changed; // keys whose live value changed in this operation
    QStringList journalDropped;
    QString     subject; // profile the operation was about, if any
    QStringList leftOut; // settings a new or updated profile does not hold
    bool        complete = false; // values and errors cover the whole catalog

    QVariantMap toVariantMap() const;
};

// Synchronous session-write logic over an injectable hyprctl runner. Not thread-safe:
// callers serialize operations (SessionController runs them one at a time).
class SessionEngine {
  public:
    SessionEngine(const SettingsSchema& schema, ICommandRunner& runner, int timeoutMs = 1500);

    OpResult refresh();
    OpResult apply(const QVariantMap& draft, const QVariantMap& baseline);
    OpResult undo();

    // Entries awaiting a refresh are kept but not offered.
    bool        canUndo() const { return !journalKeys().isEmpty(); }
    QStringList journalKeys() const;
    // Stops offering undo for values that became durable elsewhere.
    void        forget(const QStringList& keys);

  private:
    struct ReadOutcome {
        QVariantMap values;
        QVariantMap errors;
    };
    struct WriteOutcome {
        bool    ok = false;
        QString code;
        QString detail;
    };
    struct JournalEntry {
        QVariant original; // value before the first session write
        QVariant applied;  // value this session last verified
        // Values sent afterwards without confirmation. A late one is still ours.
        QVariantList unconfirmed;
    };

    void         reconcileJournal(OpResult& result);
    ReadOutcome  read(const QStringList& keys);
    ReadOutcome  readIndividually(const QStringList& keys);
    WriteOutcome write(const QVariantMap& values, const QVariantMap& expected);
    // Adopts a late unconfirmed write. False means the live value is not ours.
    bool         claim(const QString& key, JournalEntry& entry, const QVariant& live) const;
    // `sent` is the value the compositor may have stored; invalid when it cannot have.
    void         invalidate(OpResult& result, const QString& key, const QString& code, const QVariant& sent = {});
    // Writes `target`, verifies it, and on failure restores `before`. Fills `result`.
    bool         writeVerified(const QVariantMap& target, const QVariantMap& before, OpResult& result);

    const SettingsSchema&       m_schema;
    ICommandRunner&             m_runner;
    int                         m_timeoutMs;
    QMap<QString, JournalEntry> m_journal;
    QSet<QString>               m_unverified; // cleared only by a successful explicit refresh
};

} // namespace Horizon
