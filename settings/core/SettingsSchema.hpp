#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QVariant>

namespace Horizon {

enum class Kind { Bool, Int, Float, Color, String };

// When a session write (hl.config through hyprctl eval) becomes visible.
enum class Effect {
    Session,     // read by the plugin while running: immediately or at next overview open
    Reload,      // only applied on config.reloaded, which also discards session values
    Layout,      // drives workspace rules / reserved area applied at open/close; deferred
    Unsupported, // registered but not implemented by the plugin
};

struct SettingDef {
    QString  key;
    Kind     kind = Kind::Int;
    QVariant defaultValue;
    int      category = 0;
    bool     advanced = false;
    // Bilingual name and help, group, unit, display scale, special value, choices and
    // search keywords. Presentation only: passed to the interface unchanged.
    QVariantMap text;
    bool     available = true;
    Effect   effect    = Effect::Session;
    // Edit limits: plugin clamps or semantic bounds. Session restores ignore them.
    double   min = 0, max = 0;
    // Preferred slider range.
    double   softMin = 0, softMax = 0;
    double   step     = 1;
    int      decimals = 0;
    // Structured text Studio can validate and edit: "appRules" or empty.
    QString  format;

    bool isNumeric() const { return kind == Kind::Bool || kind == Kind::Int || kind == Kind::Float; }
    bool isAppRules() const { return kind == Kind::String && format == QLatin1String("appRules"); }
    bool sessionWritable() const { return available && (isNumeric() || isAppRules()) && effect == Effect::Session; }
    // Name of the JSON field hyprctl getoption reports for this kind.
    QString getOptionField() const;
};

QString kindName(Kind kind);
QString effectName(Effect effect);

class SettingsSchema {
  public:
    // Parses the schema JSON. Returns an empty schema and sets error on failure.
    static SettingsSchema fromJson(const QByteArray& json, QString* error = nullptr);
    // Loads the schema compiled into the application resources.
    static const SettingsSchema& builtin();

    bool                     isValid() const { return !m_entries.isEmpty(); }
    int                      version() const { return m_version; }
    const QList<SettingDef>& entries() const { return m_entries; }
    const SettingDef*        find(const QString& key) const;
    QStringList              keys() const;
    QVariantList             toVariantList() const;

  private:
    int                 m_version = 0;
    QList<SettingDef>   m_entries;
    QHash<QString, int> m_index;
};

} // namespace Horizon
