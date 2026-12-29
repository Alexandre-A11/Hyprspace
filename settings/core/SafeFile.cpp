#include "SafeFile.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QSaveFile>
#include <QTimeZone>

namespace Horizon {

static constexpr qint64 MAX_SIZE = 1 << 20;

QByteArray revisionOf(const QByteArray& bytes) {
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}

QByteArray FileContents::revision() const {
    return exists && ok ? revisionOf(bytes) : QByteArray();
}

FileContents readFile(const QString& path) {
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
        return {false, true, {}};
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly) || file.size() > MAX_SIZE)
        return {true, false, {}};
    auto bytes = file.readAll();
    return {true, file.error() == QFileDevice::NoError, std::move(bytes)};
}

static const QString STAMP = QStringLiteral("yyyyMMdd'T'HHmmsszzz");

QDateTime backupTime(const QString& name) {
    auto time = QDateTime::fromString(name.left(18), STAMP);
    time.setTimeZone(QTimeZone::UTC);
    return time;
}

// Keeps the exact previous bytes; nullopt when they could not be stored and verified.
static std::optional<QString> writeBackup(const QString& dirPath, const QString& extension, const FileContents& previous) {
    const QDir dir(dirPath);
    const auto suffix = QLatin1Char('-') + QString::fromLatin1(previous.revision().left(8)) + QLatin1Char('.') + extension;
    // Always later than the newest one, so names keep the order of the changes.
    const auto existing = dir.entryList({QStringLiteral("*.") + extension}, QDir::Files, QDir::Name);
    const auto newest   = existing.isEmpty() ? QDateTime() : backupTime(existing.last());
    auto       when     = QDateTime::currentDateTimeUtc();
    if (newest.isValid() && when <= newest)
        when = newest.addMSecs(1);
    const auto name = when.toString(STAMP) + QLatin1Char('Z') + suffix;

    QSaveFile file(dir.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) ||
        file.write(previous.bytes) != previous.bytes.size() || !file.commit())
        return std::nullopt;
    const auto written = readFile(dir.filePath(name));
    return written.ok && written.bytes == previous.bytes ? std::optional<QString>(name) : std::nullopt;
}

FileChange changeFile(const QString& path, const std::optional<QByteArray>& bytes, const QByteArray& expectedRevision,
                      const QString& backupDir, const std::function<void()>& beforeCommit) {
    FileChange result;
    const auto fail = [&result](const char* code) {
        result.code = QString::fromLatin1(code);
        return result;
    };

    const auto owner = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;
    if (!QDir().mkpath(backupDir) || !QFile::setPermissions(backupDir, owner))
        return fail("backup_failed");
    // Serializes Studio instances. Other programs are caught by the revision checks.
    QLockFile lock(QDir(backupDir).filePath(QStringLiteral("store.lock")));
    if (!lock.tryLock(0))
        return fail("busy");

    const auto current = readFile(path);
    if (!current.ok)
        return fail("unreadable");
    if (current.revision() != expectedRevision)
        return fail("conflict");
    if (current.exists) {
        const auto name = writeBackup(backupDir, QFileInfo(path).suffix(), current);
        if (!name)
            return fail("backup_failed");
        result.backup = *name;
    }

    // Staged in the same directory, flushed to disk and renamed over the target.
    // An uncommitted copy is discarded by the destructor.
    QSaveFile file(path);
    if (bytes && (!file.open(QIODevice::WriteOnly) || file.write(*bytes) != bytes->size() || !file.flush()))
        return fail("write_failed");
    if (beforeCommit)
        beforeCommit();
    // Narrows the window for external edits; a rename cannot be made conditional.
    const auto latest = readFile(path);
    if (!latest.ok || latest.revision() != expectedRevision) {
        if (bytes)
            file.cancelWriting();
        return fail("conflict");
    }
    if (bytes ? !file.commit() : latest.exists && !QFile::remove(path))
        return fail("write_failed");
    const auto written = readFile(path);
    if (!written.ok || written.exists != bytes.has_value() || written.bytes != bytes.value_or(QByteArray()))
        return fail("verify_failed");
    result.revision = written.revision();
    return result;
}

} // namespace Horizon
