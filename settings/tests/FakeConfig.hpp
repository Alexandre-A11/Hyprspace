#pragma once

// A temporary Hyprland configuration directory whose changes reach a FakeHyprctl the
// way Hyprland 0.57.2 does it: a loaded file is watched and reloads everything, which
// discards session values; a file that did not exist at the last reload is not watched.

#include "FakeHyprctl.hpp"
#include "Persistence.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

class FakeConfig {
  public:
    FakeConfig(const Horizon::SettingsSchema& schema, FakeHyprctl& hyprctl) : m_schema(schema), m_hyprctl(hyprctl), base(hyprctl.state) {
        QDir(m_dir.path()).mkpath("hypr/config");
        write("hyprland.lua", "require(\"config.hyprspace\")\n");
        write("config/hyprspace.lua", "-- user configuration\n");
        m_hyprctl.beforeRun = [this] {
            if (m_watched && managed() != m_loaded)
                reload();
        };
    }

    Horizon::StoragePaths paths() const {
        return {m_dir.filePath("hypr"), m_dir.filePath("state/backups"), m_dir.filePath("data/profiles"), m_dir.filePath("state/profile-copies")};
    }
    QString               file(const QString& name = "horizon-studio.lua") const { return m_dir.filePath("hypr/" + name); }
    QByteArray            read(const QString& name) const {
        QFile f(file(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    void write(const QString& name, const QByteArray& bytes) {
        QFile f(file(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size())
            qFatal("cannot write fixture");
    }
    void integrate() {
        write("hyprland.lua", "require(\"config.hyprspace\")\npcall(require, \"horizon-studio\")\n");
        reload();
    }
    void reload() {
        ++reloads;
        m_loaded        = managed();
        m_watched       = QFile::exists(file());
        m_hyprctl.state = base;
        const auto values = Horizon::OverrideStore(m_schema, file(), paths().backupDir).load().values;
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            m_hyprctl.state.insert(it.key(), it.value());
        for (auto it = loadedLater.cbegin(); it != loadedLater.cend(); ++it)
            m_hyprctl.state.insert(it.key(), it.value());
    }

  private:
    QByteArray managed() const { return read("horizon-studio.lua"); }

    const Horizon::SettingsSchema& m_schema;
    FakeHyprctl&                   m_hyprctl;
    QTemporaryDir                  m_dir;
    QByteArray                     m_loaded;
    bool                           m_watched = false;

  public:
    QMap<QString, QVariant> base;        // what the user's own configuration sets
    QMap<QString, QVariant> loadedLater; // set by a file loaded after the managed one
    int                     reloads = 0;
};
