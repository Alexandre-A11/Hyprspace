#pragma once

#include "SettingsSchema.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QStringList>
#include <QVariantMap>

namespace Horizon {

// A named set of values in one versioned JSON file. Holds only settings Studio can
// edit, all within their limits. Loading one never writes to the compositor.
struct Profile {
    QString     id; // file name without extension, stable across renames
    QString     name;
    // loaded | profile_unrecognized | profile_invalid | newer_format | unreadable
    QString     state;
    QVariantMap values;   // only when loaded
    QVariantMap errors;   // per-setting codes when profile_invalid
    QByteArray  revision; // SHA-256 of the exact bytes
};

struct ProfileCopy {
    QString   ref; // identifies the copy for recover()
    QDateTime time;
    Profile   profile;
};

struct ProfileResult {
    bool        ok = false;
    QString     code;   // stable success or error code
    QString     name;   // profile name after the operation
    QVariantMap errors; // per-setting codes, when settings were the reason
    QString     file;   // exported file
};

// Profiles owned by Studio, one file each. Every replacement or removal first keeps
// the exact previous bytes, which recover() puts back.
class ProfileStore {
  public:
    ProfileStore(const SettingsSchema& schema, QString dir, QString copiesDir);

    QList<Profile>     profiles() const; // by name
    QList<ProfileCopy> copies() const;   // newest first; only contents no profile has now

    // The subset of live values a profile can hold. `leftOut` receives editable settings
    // that are unread or outside their limits.
    QVariantMap capture(const QVariantMap& live, QStringList* leftOut = nullptr) const;

    ProfileResult create(const QString& name, const QVariantMap& values);
    // `revision` comes from the profiles() the user saw.
    ProfileResult update(const QString& id, const QVariantMap& values, const QByteArray& revision);
    ProfileResult rename(const QString& id, const QString& name, const QByteArray& revision);
    ProfileResult remove(const QString& id, const QByteArray& revision);
    ProfileResult recover(const QString& ref);

    // All or nothing: a file with any problem is refused and nothing is stored. Never
    // replaces an existing profile; a taken name gets a number.
    ProfileResult importFile(const QString& path);
    // Writes "<name>.json" into an existing folder, numbered when taken: never replaces a file.
    ProfileResult exportTo(const QString& id, const QString& folder) const;

  private:
    Profile       parse(const QByteArray& bytes) const;
    Profile       read(const QString& path, const QString& id) const;
    Profile       find(const QString& id) const;
    QByteArray    serialize(const QString& name, const QVariantMap& values) const;
    QString       filePath(const QString& id) const;
    bool          nameTaken(const QString& name, const QString& exceptId = {}) const;
    QString       freeName(const QString& name, const QString& exceptId = {}) const;
    ProfileResult write(const QString& id, const QString& name, const QVariantMap& values, const QByteArray& revision,
                        const QString& successCode);

    const SettingsSchema& m_schema;
    QString               m_dir;
    QString               m_copiesDir;
};

} // namespace Horizon
