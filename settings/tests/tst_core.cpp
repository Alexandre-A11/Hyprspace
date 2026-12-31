#include "SettingsSchema.hpp"
#include "Values.hpp"

#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include <cmath>

using namespace Horizon;

class CoreTest : public QObject {
    Q_OBJECT

    const SettingsSchema& schema = SettingsSchema::builtin();
    const SettingDef&     def(const char* key) {
        const auto* d = schema.find(QLatin1String(key));
        Q_ASSERT(d);
        return *d;
    }

  private slots:
    void builtinSchemaShape() {
        QCOMPARE(schema.entries().size(), 109);
        int writable = 0;
        for (const auto& d : schema.entries())
            writable += d.sessionWritable();
        QCOMPARE(writable, 79);
        for (const char* key : {"animationScrollSpeed", "animationDragSpeed", "animationScrollBezier", "animationDragBezier"})
            QCOMPARE(def(key).effect, Effect::Reload);
        for (const char* key : {"affectStrut", "overrideGaps", "gapsIn", "gapsOut", "reservedArea"})
            QCOMPARE(def(key).effect, Effect::Layout);
        QCOMPARE(def("adaptiveHeight").effect, Effect::Unsupported);
        QVERIFY(!def("adaptiveHeight").sessionWritable());
        QVERIFY(!def("panelColor").sessionWritable());       // colors deferred to B2
        QVERIFY(!def("exitKey").sessionWritable());          // strings deferred to B2
        QVERIFY(def("workspaceAppRules").sessionWritable()); // structured text
        QVERIFY(def("panelHeight").sessionWritable());
        QVERIFY(def("workspaceDragSourceOpacity").sessionWritable());
        QVERIFY(def("disableGestures").sessionWritable());
    }

    void everySettingIsDescribedInBothLanguages() {
        for (const char* language : {"en", "pt"}) {
            QSet<QString> names;
            for (const auto& d : schema.entries()) {
                const auto name = d.text.value("name").toMap().value(language).toString();
                const auto help = d.text.value("help").toMap().value(language).toString();
                QVERIFY2(!name.isEmpty() && name != d.key, qPrintable(d.key));
                QVERIFY2(help.endsWith('.'), qPrintable(d.key));
                QVERIFY2(!names.contains(name), qPrintable("repeated name: " + name));
                names.insert(name);
            }
        }
        for (const auto& d : schema.entries()) {
            QVERIFY2(!d.text.value("group").toString().isEmpty(), qPrintable(d.key));
            const auto options = d.text.value("options").toList();
            if (!options.isEmpty()) { // choices cover the whole range, in order
                QCOMPARE(options.size(), int(d.max - d.min) + 1);
                for (int i = 0; i < options.size(); ++i)
                    QCOMPARE(options[i].toMap().value("value").toDouble(), d.min + i);
            }
            if (d.isNumeric() && d.min == -1)
                QCOMPARE(d.text.value("special").toMap().value("value").toInt(), -1);
        }
    }

    // The catalog must match exactly what the plugin registers.
    void schemaMatchesPluginSource() {
        QFile file(QStringLiteral(HYPRSPACE_SOURCE_DIR "/Globals.hpp"));
        if (!file.open(QIODevice::ReadOnly))
            QSKIP("plugin source not available; settings app built standalone");
        const auto source = QString::fromUtf8(file.readAll());
        static const QRegularExpression entry(QStringLiteral(
            "makeShared<Config::Values::C(Int|Float|Color|String)Value>\\(\"plugin:overview:(\\w+)\",\\s*\"(?:[^\"\\\\]|\\\\.)*\",\\s*(.+?)\\),?\\s*(?://.*)?$"),
            QRegularExpression::MultilineOption);
        static const QRegularExpression color(QStringLiteral("CHyprColor\\(([\\d.]+),\\s*([\\d.]+),\\s*([\\d.]+),\\s*([\\d.]+)\\)\\.getAsHex\\(\\)"));

        QSet<QString> seen;
        auto          it = entry.globalMatch(source);
        while (it.hasNext()) {
            const auto m    = it.next();
            const auto type = m.captured(1);
            const auto key  = m.captured(2);
            const auto raw  = m.captured(3).trimmed();
            seen.insert(key);
            const auto* d = schema.find(key);
            QVERIFY2(d, qPrintable("plugin key missing from schema: " + key));
            if (type == "Int") {
                QVERIFY2(d->kind == Kind::Int || d->kind == Kind::Bool, qPrintable(key));
                // CIntValue can take refresh options after the numeric default.
                const auto literal = raw.section(',', 0, 0).trimmed();
                bool       parsed = false;
                const auto value = literal.toLongLong(&parsed);
                QVERIFY2(parsed, qPrintable("invalid integer default: " + key));
                QCOMPARE(d->defaultValue.toLongLong(), value);
                if (d->kind == Kind::Bool)
                    QVERIFY2(literal == "0" || literal == "1", qPrintable(key));
            } else if (type == "Float") {
                QCOMPARE(d->kind, Kind::Float);
                QCOMPARE(d->defaultValue.toDouble(), raw.toDouble());
            } else if (type == "String") {
                QCOMPARE(d->kind, Kind::String);
                QVERIFY2(raw.startsWith('"') && raw.endsWith('"'), qPrintable(key));
                QCOMPARE(d->defaultValue.toString(), raw.mid(1, raw.size() - 2));
            } else {
                QCOMPARE(d->kind, Kind::Color);
                const auto c = color.match(raw);
                QVERIFY2(c.hasMatch(), qPrintable(key + ": " + raw));
                // Same arithmetic as CHyprColor::getAsHex (float, truncating).
                auto channel = [&](int i) { return static_cast<quint32>(c.captured(i).toFloat() * 255.f); };
                const quint32 argb = channel(4) * 0x1000000u + channel(1) * 0x10000u + channel(2) * 0x100u + channel(3);
                QCOMPARE(d->defaultValue.toString().toLower(), QStringLiteral("#%1").arg(argb, 8, 16, QLatin1Char('0')));
            }
        }
        QCOMPARE(seen.size(), schema.entries().size());
    }

    void rejectsInvalidSchemas_data() {
        QTest::addColumn<QByteArray>("json");
        const QByteArray ok = "{\"key\":\"a\",\"kind\":\"Int\",\"default\":1,\"category\":1,\"advanced\":false,\"description\":\"\",\"available\":true,\"effect\":\"session\",\"min\":0,\"max\":5,\"softMin\":0,\"softMax\":5,\"step\":1,\"decimals\":0}";
        QTest::newRow("not json") << QByteArray("{");
        QTest::newRow("no entries") << QByteArray("{\"schemaVersion\":1,\"entries\":[]}");
        QTest::newRow("version") << QByteArray("{\"schemaVersion\":2,\"entries\":[" + ok + "]}");
        QTest::newRow("duplicate") << QByteArray("{\"schemaVersion\":1,\"entries\":[" + ok + "," + ok + "]}");
        QByteArray badKey = ok;
        badKey.replace("\"key\":\"a\"", "\"key\":\"a}) os.exit(\"");
        QTest::newRow("bad key") << QByteArray("{\"schemaVersion\":1,\"entries\":[" + badKey + "]}");
        QByteArray limits = ok;
        limits.replace("\"softMax\":5", "\"softMax\":9");
        QTest::newRow("limits") << QByteArray("{\"schemaVersion\":1,\"entries\":[" + limits + "]}");
        QByteArray kind = ok;
        kind.replace("\"kind\":\"Int\"", "\"kind\":\"Number\"");
        QByteArray format = ok;
        format.replace("\"min\":0", "\"format\":\"appRules\",\"min\":0");
        QTest::newRow("format") << QByteArray("{\"schemaVersion\":1,\"entries\":[" + format + "]}");
        QTest::newRow("kind") << QByteArray("{\"schemaVersion\":1,\"entries\":[" + kind + "]}");
    }
    void rejectsInvalidSchemas() {
        QFETCH(QByteArray, json);
        QString error;
        QVERIFY(!SettingsSchema::fromJson(json, &error).isValid());
        QVERIFY(!error.isEmpty());
    }

    void validateEdit_data() {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QVariant>("input");
        QTest::addColumn<QString>("code");
        QTest::addColumn<QVariant>("normalized");
        QTest::newRow("int ok") << "panelHeight" << QVariant(320.0) << "" << QVariant(qlonglong(320));
        QTest::newRow("int sentinel") << "workspaceGap" << QVariant(-1) << "" << QVariant(qlonglong(-1));
        QTest::newRow("int fraction") << "panelHeight" << QVariant(320.5) << "not_integer" << QVariant();
        QTest::newRow("int below") << "panelHeight" << QVariant(0) << "out_of_range" << QVariant();
        QTest::newRow("label mode clamp") << "workspaceLabelMode" << QVariant(4) << "out_of_range" << QVariant();
        QTest::newRow("bool true") << "disableBlur" << QVariant(true) << "" << QVariant(qlonglong(1));
        QTest::newRow("bool 1.0") << "disableBlur" << QVariant(1.0) << "" << QVariant(qlonglong(1));
        QTest::newRow("bool 2") << "disableBlur" << QVariant(2) << "out_of_range" << QVariant();
        QTest::newRow("float ok") << "panelOpacity" << QVariant(0.5) << "" << QVariant(0.5);
        QTest::newRow("float zero") << "panelOpacity" << QVariant(0.0) << "" << QVariant(0.0);
        QTest::newRow("float rounds to 6") << "panelOpacity" << QVariant(0.1234567) << "" << QVariant(0.123457);
        QTest::newRow("float above") << "panelOpacity" << QVariant(5.0) << "out_of_range" << QVariant();
        QTest::newRow("float nan") << "panelOpacity" << QVariant(std::nan("")) << "not_finite" << QVariant();
        QTest::newRow("float inf") << "panelOpacity" << QVariant(INFINITY) << "not_finite" << QVariant();
        QTest::newRow("string rejected") << "panelOpacity" << QVariant(QStringLiteral("0.5")) << "invalid_type" << QVariant();
        QTest::newRow("null rejected") << "panelOpacity" << QVariant() << "invalid_type" << QVariant();
        const auto rules = [](const char* name, const QString& input, const char* code, const QString& normalized) {
            QTest::newRow(name) << "workspaceAppRules" << QVariant(input) << code << (*code ? QVariant() : QVariant(normalized));
        };
        rules("no rules", "", "", "");
        rules("rules", "firefox=own;mpv=here;discord=group:Chat", "", "firefox=own;mpv=here;discord=group:Chat");
        rules("rules by hand", " Minecraft 1.21 = group: Diversão ;", "", "Minecraft%201.21=group:Divers%C3%A3o");
        rules("rules injection", "x\"}}}) os.exit() --=own", "", "x%22%7D%7D%7D%29%20os.exit%28%29%20--=own");
        rules("rules broken", "firefox=own;mpv=sideways", "invalid_rules", "");
        rules("rules repeated", "firefox=own;Firefox=here", "invalid_rules", "");
        QTest::newRow("rules number") << "workspaceAppRules" << QVariant(1) << "invalid_rules" << QVariant();
        QTest::newRow("color not writable") << "panelColor" << QVariant(1) << "not_writable" << QVariant();
    }
    void validateEdit() {
        QFETCH(QString, key);
        QFETCH(QVariant, input);
        QFETCH(QString, code);
        QFETCH(QVariant, normalized);
        const auto v = Horizon::validateEdit(*schema.find(key), input);
        QCOMPARE(v.ok, code.isEmpty());
        QCOMPARE(v.code, code);
        if (v.ok) {
            QCOMPARE(v.normalized.typeId(), normalized.typeId());
            QCOMPARE(v.normalized, normalized);
        }
    }

    void pluginInteractionLimits() {
        const auto check = [&](const QString& key, double minimum, double maximum) {
            const auto& setting = *schema.find(key);
            QVERIFY(Horizon::validateEdit(setting, minimum).ok);
            QVERIFY(Horizon::validateEdit(setting, maximum).ok);
            QCOMPARE(Horizon::validateEdit(setting, minimum - 1).code, "out_of_range");
            QCOMPARE(Horizon::validateEdit(setting, maximum + 1).code, "out_of_range");
            QVERIFY(validateRestore(setting, maximum + 1).ok);
        };
        check("workspaceDragThreshold", 1, 64);
        check("workspaceDragIndicatorWidth", 1, 32);
        check("scrollSensitivity", 0, 20);
        check("swipeSensitivity", 0, 20);
        for (const auto* key : {"workspaceExitDuration", "workspaceEnterDuration", "workspaceLayoutDuration", "workspaceHoverDuration"})
            check(key, 0, 2000);
    }

    void restoreIgnoresEditLimits() {
        QVERIFY(!Horizon::validateEdit(def("workspaceLabelFontSize"), 60).ok);
        QVERIFY(validateRestore(def("workspaceLabelFontSize"), 60).ok);
        QVERIFY(validateRestore(def("panelHeight"), 0).ok);
        QVERIFY(!validateRestore(def("panelHeight"), 1.5).ok);
        QVERIFY(!validateRestore(def("disableBlur"), 3).ok);
    }

    void luaLiterals() {
        QCOMPARE(*luaLiteral(def("panelHeight"), qlonglong(320)), "320");
        QCOMPARE(*luaLiteral(def("workspaceGap"), qlonglong(-1)), "-1");
        QCOMPARE(*luaLiteral(def("disableBlur"), qlonglong(1)), "1");
        QCOMPARE(*luaLiteral(def("panelOpacity"), 0.5), "0.5");
        QCOMPARE(*luaLiteral(def("workspaceDragScale"), 1.0), "1.0"); // stays a float literal
        QCOMPARE(*luaLiteral(def("autoScrollSpeed"), 600.0), "600.0");
        QCOMPARE(*luaLiteral(def("panelOpacity"), 0.123457), "0.123457");
        QVERIFY(!luaLiteral(def("panelHeight"), 320.0));        // must be normalized first
        QVERIFY(!luaLiteral(def("panelColor"), qlonglong(1))); // unsupported kind
        QVERIFY(!luaLiteral(def("exitKey"), QStringLiteral("x")));
        QVERIFY(!luaLiteral(def("workspaceAppRules"), qlonglong(1)));
        QCOMPARE(*luaLiteral(def("workspaceAppRules"), QStringLiteral("a.b=own;c=group:D%20E")), "\"a.b=own;c=group:D%20E\"");
        // Hand-written text being restored may hold anything; nothing can end the literal.
        QCOMPARE(*luaLiteral(def("workspaceAppRules"), QStringLiteral("a\"\\\n1é")), "\"a\\034\\092\\0101\\195\\169\"");
        QCOMPARE(validateRestore(def("workspaceAppRules"), QStringLiteral(" x = own")).normalized.toString(), " x = own");
    }

    void configExpressionIsStrict() {
        const auto expr = configExpression({{&def("panelHeight"), qlonglong(320)}, {&def("panelOpacity"), 0.5}});
        QCOMPARE(*expr, "hl.config({plugin = {overview = {panelHeight = 320, panelOpacity = 0.5}}})");
        QVERIFY(!configExpression({}));
        QVERIFY(!configExpression({{nullptr, qlonglong(1)}}));
        SettingDef evil = def("panelHeight");
        evil.key        = "panelHeight=1}}}) os.execute('x') --";
        QVERIFY(!configExpression({{&evil, qlonglong(1)}}));
    }

    void parseGetOptionResponses() {
        auto p = parseGetOption(def("panelHeight"), "{\"option\":\"plugin:overview:panelHeight\",\"int\":280,\"set\":true}");
        QVERIFY(p.ok);
        QCOMPARE(p.value, QVariant(qlonglong(280)));
        p = parseGetOption(def("panelOpacity"), "{\"option\":\"plugin:overview:panelOpacity\",\"float\":1.000000,\"set\":true}");
        QVERIFY(p.ok);
        QCOMPARE(p.value.toDouble(), 1.0);
        p = parseGetOption(def("panelColor"), "{\"option\":\"plugin:overview:panelColor\",\"int\":4279900966,\"set\":true}");
        QVERIFY(p.ok);
        QCOMPARE(p.value, QVariant(qlonglong(4279900966LL)));
        p = parseGetOption(def("workspaceLabelFontFamily"), "{\"option\":\"plugin:overview:workspaceLabelFontFamily\",\"str\":\"\",\"set\":true}");
        QVERIFY(p.ok);
        QCOMPARE(p.value.toString(), QString());
        QCOMPARE(parseGetOption(def("panelHeight"), "no such option").code, "malformed_response");
        QCOMPARE(parseGetOption(def("panelHeight"), "{\"option\":\"plugin:overview:panelWidth\",\"int\":1}").code, "wrong_option");
        QCOMPARE(parseGetOption(def("panelHeight"), "{\"option\":\"plugin:overview:panelHeight\",\"float\":1.5}").code, "wrong_type");
        QCOMPARE(parseGetOption(def("panelOpacity"), "{\"option\":\"plugin:overview:panelOpacity\",\"int\":1}").code, "wrong_type");
    }

    void sameValueSemantics() {
        QVERIFY(sameValue(def("panelOpacity"), 0.95, 0.950000));
        QVERIFY(sameValue(def("panelOpacity"), 0.1234567, 0.123457));
        QVERIFY(!sameValue(def("panelOpacity"), 0.95, 0.951));
        QVERIFY(sameValue(def("panelHeight"), qlonglong(280), 280.0));
        QVERIFY(!sameValue(def("panelHeight"), qlonglong(280), QStringLiteral("280")));
        QVERIFY(!sameValue(def("panelHeight"), QVariant(), qlonglong(0)));
    }
};

QTEST_GUILESS_MAIN(CoreTest)
#include "tst_core.moc"
