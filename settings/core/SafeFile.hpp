#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include <functional>
#include <optional>

namespace Horizon {

struct FileContents {
    bool       exists = false;
    bool       ok     = false; // read completely, or missing
    QByteArray bytes;
    // SHA-256 of the exact bytes; empty when missing or unreadable.
    QByteArray revision() const;
};

QByteArray   revisionOf(const QByteArray& bytes);
// Regular files up to 1 MiB, far above anything Studio writes.
FileContents readFile(const QString& path);

// Time encoded in the name of a backup made by changeFile().
QDateTime backupTime(const QString& name);

struct FileChange {
    QString    code;     // empty on success, otherwise a stable error code
    QString    backup;   // name of the backup made by this operation, if any
    QByteArray revision; // revision on disk after success
};

// Atomically replaces a file, or removes it when `bytes` is empty. The exact previous
// contents are first copied to the private `backupDir`. Refused with "conflict" when
// the file is no longer at `expectedRevision` (empty: it must not exist).
FileChange changeFile(const QString& path, const std::optional<QByteArray>& bytes, const QByteArray& expectedRevision,
                      const QString& backupDir, const std::function<void()>& beforeCommit = {});

} // namespace Horizon
