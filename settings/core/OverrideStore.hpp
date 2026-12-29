#pragma once

#include "SettingsSchema.hpp"

#include <QByteArray>
#include <QStringList>
#include <QVariantMap>

#include <functional>

namespace Horizon {

// Contents of the managed override file at one point in time.
struct StoredOverrides {
    // missing | loaded | unrecognized | newer_format | unreadable
    QString     state;
    QVariantMap values;   // only when loaded
    QByteArray  revision; // SHA-256 of the exact bytes; empty when missing or unreadable
};

struct StoreResult {
    bool ok = false;
    // Success: saved, nothing_to_save, restored. Otherwise a stable error code.
    QString    code;
    QString    key;      // offending setting, if any
    QString    backup;   // name of the backup made by this operation, if any
    QByteArray revision; // revision on disk after success
};

// Durable overrides in one Lua file owned by Studio, meant to be loaded after the
// user's configuration. It holds explicit overrides only and never touches other
// files. A file that differs from what Studio would write by even one byte is
// treated as hand-edited and is not overwritten by save().
class OverrideStore {
  public:
    OverrideStore(const SettingsSchema& schema, QString filePath, QString backupDir);

    StoredOverrides load() const;
    // Replaces all overrides. `expectedRevision` comes from the load() the user reviewed.
    StoreResult save(const QVariantMap& values, const QByteArray& expectedRevision);

    QStringList     backups() const; // newest first
    StoredOverrides readBackup(const QString& name) const;
    // Puts back the exact bytes of a backup, including over an unrecognized file.
    StoreResult restore(const QString& name, const QByteArray& expectedRevision);

    std::function<void()> beforeCommit; // test seam: runs after staging, before the swap

  private:
    StoredOverrides parse(const QByteArray& bytes) const;
    QByteArray      serialize(const QVariantMap& values) const;
    StoreResult     replace(const QByteArray& bytes, const QByteArray& expectedRevision, const QString& successCode);

    const SettingsSchema& m_schema;
    QString               m_path;
    QString               m_backupDir;
};

} // namespace Horizon
