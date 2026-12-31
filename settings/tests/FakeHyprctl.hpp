#pragma once

// Simulated hyprctl for automated tests: no process is ever started and the live
// compositor is never contacted. It mimics the Hyprland 0.57.2 behaviors the engine
// relies on: getoption JSON, --batch separators, and hl.config typing rules.

#include "CommandRunner.hpp"
#include "SettingsSchema.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <functional>

// A value at either edge of a writable setting.
inline QVariant edgeValue(const Horizon::SettingDef& def, bool upper) {
    if (def.isAppRules())
        return upper ? QStringLiteral("firefox=own;Minecraft%201.21=group:Divers%C3%A3o") : QString();
    return upper ? def.max : def.min;
}

class FakeHyprctl final : public Horizon::ICommandRunner {
  public:
    explicit FakeHyprctl(const Horizon::SettingsSchema& schema) : m_schema(schema) {
        for (const auto& d : schema.entries()) {
            if (d.kind == Horizon::Kind::Float)
                state.insert(d.key, d.defaultValue.toDouble());
            else if (d.kind == Horizon::Kind::String)
                state.insert(d.key, d.defaultValue.toString());
            else if (d.kind == Horizon::Kind::Color)
                state.insert(d.key, static_cast<qlonglong>(d.defaultValue.toString().mid(1).toUInt(nullptr, 16)));
            else
                state.insert(d.key, static_cast<qlonglong>(d.defaultValue.toLongLong()));
        }
    }

    // Simulated live state.
    QMap<QString, QVariant> state;
    QList<QStringList>      calls;
    QStringList             evals;
    QByteArray              clients = "[]"; // hyprctl -j clients

    // Fault injection.
    bool                  notStarted       = false;
    bool                  batchUnsupported = false;
    bool                  pluginMissing    = false;
    bool                  evalTimeout      = false;
    int                   failEvalsFrom    = -1; // eval index (0-based) from which evals fail
    QSet<QString>         timeoutKeys, malformedKeys, wrongOptionKeys, wrongTypeKeys;
    QSet<QString>         ignoreWrites; // eval reports ok but value is not stored
    QSet<QString>         rejectWrites; // eval reports an error for this key
    std::function<void()> beforeRun; // before every call, e.g. a configuration reload
    std::function<void()> afterEval;
    std::function<void()> beforeEval;   // e.g. simulate an external change

    int evalCount() const { return evals.size(); }

    Horizon::CommandResult run(const QStringList& args, int) override {
        calls.append(args);
        if (beforeRun)
            beforeRun();
        Horizon::CommandResult r;
        if (notStarted)
            return r;
        r.started = true;
        if (args.size() == 3 && args[0] == "-j" && args[1] == "getoption") {
            const auto key = args[2].mid(QStringLiteral("plugin:overview:").size());
            if (timeoutKeys.contains(key)) {
                r.timedOut = true;
                return r;
            }
            r.exitCode = 0;
            r.stdOut   = option(key) + "\n";
            return r;
        }
        if (args.size() == 2 && args[0] == "--batch") {
            if (batchUnsupported) {
                r.exitCode = 1;
                return r;
            }
            QList<QByteArray> parts;
            for (const auto& request : args[1].split("; ")) {
                if (!request.startsWith("j/getoption plugin:overview:")) {
                    r.exitCode = 1;
                    return r;
                }
                const auto key = request.mid(QStringLiteral("j/getoption plugin:overview:").size());
                if (timeoutKeys.contains(key)) {
                    r.timedOut = true;
                    return r;
                }
                parts.append(option(key));
            }
            r.exitCode = 0;
            r.stdOut   = parts.join("\n\n\n") + "\n";
            return r;
        }
        if (args == QStringList{"-j", "clients"}) {
            r.exitCode = 0;
            r.stdOut   = clients;
            return r;
        }
        if (args.size() == 2 && args[0] == "eval") {
            const int index = evals.size();
            evals.append(args[1]);
            if (beforeEval)
                beforeEval();
            if (evalTimeout) {
                r.timedOut = true;
                return r;
            }
            r.exitCode = 0;
            if (failEvalsFrom >= 0 && index >= failEvalsFrom) {
                r.exitCode = 7;
                r.stdOut = "error: error setting 'plugin.overview.simulated': failure";
                return r;
            }
            r.stdOut = evaluate(args[1]).toUtf8();
            if (r.stdOut.startsWith("error:"))
                r.exitCode = 7;
            if (afterEval)
                afterEval();
            return r;
        }
        r.exitCode = 1;
        r.stdOut   = "unknown request";
        return r;
    }

  private:
    QByteArray option(const QString& key) {
        const auto* def = m_schema.find(key);
        if (!def || pluginMissing)
            return "no such option";
        if (malformedKeys.contains(key))
            return "{\"option\": \"plugin:overview:" + key.toUtf8() + "\", \"int\": ";
        QJsonObject o;
        o.insert("option", wrongOptionKeys.contains(key) ? "plugin:overview:other" : "plugin:overview:" + key);
        const auto v = state.value(key);
        if (wrongTypeKeys.contains(key))
            o.insert("str", "unexpected");
        else if (def->kind == Horizon::Kind::Float)
            o.insert("float", QString::number(v.toDouble(), 'f', 6).toDouble()); // %f precision
        else if (def->kind == Horizon::Kind::String)
            o.insert("str", v.toString());
        else
            o.insert("int", static_cast<double>(v.toLongLong()));
        o.insert("set", true);
        return QJsonDocument(o).toJson(QJsonDocument::Compact);
    }

    // Lua decimal escapes, the only ones Studio writes.
    static QVariant unescaped(const QString& literal) {
        QByteArray out;
        const auto in = literal.toUtf8();
        for (qsizetype i = 1; i < in.size() - 1; ++i) {
            if (in[i] == '\\') {
                out += static_cast<char>(in.mid(i + 1, 3).toInt());
                i += 3;
            } else
                out += in[i];
        }
        return QString::fromUtf8(out);
    }

    QString evaluate(const QString& code) {
        static const QRegularExpression wrapper(QStringLiteral("^hl\\.config\\(\\{plugin = \\{overview = \\{(.*)\\}\\}\\}\\)$"));
        static const QRegularExpression assignment(QStringLiteral("^([A-Za-z][A-Za-z0-9]*) = (-?[0-9]+(\\.[0-9]+)?|\"[^\"]*\")$"));
        static const QRegularExpression guard(QStringLiteral(
            R"(^local expected = \{([^}]+)\} for k,v in pairs\(expected\) do .* end end (hl\.config.*)$)"));
        const auto gated = guard.match(code);
        if (!gated.hasMatch())
            return QStringLiteral("error: missing guard");
        for (const auto& item : gated.captured(1).split(", ")) {
            const auto field = assignment.match(item);
            const auto key = field.captured(1);
            const bool text = field.captured(2).startsWith('"');
            if (!field.hasMatch() || !state.contains(key) || pluginMissing || (text && state.value(key) != unescaped(field.captured(2))) || (!text &&
                QString::number(state.value(key).toDouble(), 'f', 6) != QString::number(field.captured(2).toDouble(), 'f', 6)))
                return "error: horizon_conflict:" + key;
        }
        const auto m = wrapper.match(gated.captured(2));
        if (!m.hasMatch())
            return QStringLiteral("error: unexpected expression");
        QStringList errors;
        for (const auto& item : m.captured(1).split(", ")) {
            const auto a = assignment.match(item);
            if (!a.hasMatch())
                return QStringLiteral("error: syntax");
            const auto  key       = a.captured(1);
            const auto* def       = m_schema.find(key);
            const bool  isInteger = a.captured(3).isEmpty();
            if (!def) {
                errors.append("unknown config key 'plugin.overview." + key + "'");
                continue;
            }
            if (rejectWrites.contains(key)) {
                errors.append("error: error setting 'plugin.overview." + key + "': simulated rejection");
                continue;
            }
            if (def->kind == Horizon::Kind::Float) {
                if (!ignoreWrites.contains(key))
                    state.insert(key, static_cast<double>(a.captured(2).toFloat()));
            } else if (def->kind == Horizon::Kind::Int || def->kind == Horizon::Kind::Bool || def->kind == Horizon::Kind::Color) {
                if (!isInteger) {
                    errors.append("error: error setting 'plugin.overview." + key + "': integer type requires a bool or an integer");
                    continue;
                }
                if (!ignoreWrites.contains(key))
                    state.insert(key, a.captured(2).toLongLong());
            } else if (a.captured(2).startsWith('"')) {
                if (!ignoreWrites.contains(key))
                    state.insert(key, unescaped(a.captured(2)));
            } else {
                errors.append("error: error setting 'plugin.overview." + key + "': bad type");
            }
        }
        return errors.isEmpty() ? QStringLiteral("ok") : errors.join('\n');
    }

    const Horizon::SettingsSchema& m_schema;
};
