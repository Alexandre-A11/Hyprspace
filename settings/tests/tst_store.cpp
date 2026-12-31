#include "OverrideStore.hpp"
#include "Values.hpp"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>
#include <unistd.h>

#ifdef HORIZON_HAVE_LUA
extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}
#endif

using namespace Horizon;

class StoreTest : public QObject {
    Q_OBJECT

    const SettingsSchema&          schema = SettingsSchema::builtin();
    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<OverrideStore> store;

    QString path(const QString& name = "horizon-studio.lua") const { return dir->filePath("config/" + name); }
    QString backupDir() const { return dir->filePath("state/backups"); }

    static QByteArray bytes(const QString& file) {
        QFile f(file);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<unreadable>");
    }
    static void put(const QString& file, const QByteArray& data) {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(data), data.size());
    }
    StoreResult save(const QVariantMap& values) { return store->save(values, store->load().revision); }
    QStringList configFiles() const { return QDir(dir->filePath("config")).entryList(QDir::Files | QDir::Hidden, QDir::Name); }

  private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        QVERIFY(QDir(dir->path()).mkpath("config"));
        store = std::make_unique<OverrideStore>(schema, path(), backupDir());
    }

    void missingFileIsNotAnError() {
        const auto s = store->load();
        QCOMPARE(s.state, "missing");
        QVERIFY(s.values.isEmpty() && s.revision.isEmpty());
        QVERIFY(store->backups().isEmpty());
        QVERIFY(configFiles().isEmpty());
    }

    void savesOnlyExplicitOverrides() {
        const auto r = save({{"panelHeight", 310}, {"workspaceWindowOpacity", 1}, {"onBottom", true}});
        QVERIFY2(r.ok, qPrintable(r.code));
        QCOMPARE(r.code, "saved");
        QVERIFY(r.backup.isEmpty()); // nothing existed before
        const auto text = bytes(path());
        QVERIFY(text.contains("\tonBottom = 1,\n\tpanelHeight = 310,\n\tworkspaceWindowOpacity = 1.0,\n"));
        QCOMPARE(text.count(" = "), 5); // three overrides plus the plugin and overview tables
        const auto s = store->load();
        QCOMPARE(s.state, "loaded");
        QCOMPARE(s.revision, r.revision);
        QCOMPARE(s.values, (QVariantMap{{"onBottom", qlonglong(1)}, {"panelHeight", qlonglong(310)}, {"workspaceWindowOpacity", 1.0}}));
        QCOMPARE(configFiles(), QStringList{"horizon-studio.lua"});
    }

    void everyWritableLimitRoundTrips() {
        for (const bool upper : {false, true}) {
            QVariantMap values;
            for (const auto& d : schema.entries())
                if (d.sessionWritable())
                    values[d.key] = d.isAppRules() ? QVariant(upper ? "firefox=own;Minecraft%201.21=group:Chat" : "") : QVariant(upper ? d.max : d.min);
            QCOMPARE(values.size(), 79);
            QVERIFY(save(values).ok);
            const auto loaded = store->load();
            QCOMPARE(loaded.state, "loaded");
            QCOMPARE(loaded.values.size(), 79);
            for (const auto& [key, value] : values.asKeyValueRange())
                QVERIFY2(sameValue(*schema.find(key), loaded.values[key], value), qPrintable(key));
        }
    }

    void rejectsInvalidValuesWithoutTouchingDisk_data() {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QVariant>("value");
        QTest::addColumn<QString>("code");
        QTest::newRow("unknown") << "nope" << QVariant(1) << "unknown_key";
        QTest::newRow("injection") << "a = 1}}}) os.exit() --" << QVariant(1) << "unknown_key";
        QTest::newRow("theme color") << "panelColor" << QVariant(1) << "not_writable";
        QTest::newRow("string") << "exitKey" << QVariant("x") << "not_writable";
        QTest::newRow("rules") << "workspaceAppRules" << QVariant("x=nowhere") << "invalid_rules";
        QTest::newRow("range") << "panelOpacity" << QVariant(5.0) << "out_of_range";
        QTest::newRow("text") << "panelHeight" << QVariant("310") << "invalid_type";
    }
    void rejectsInvalidValuesWithoutTouchingDisk() {
        QFETCH(QString, key);
        QFETCH(QVariant, value);
        QFETCH(QString, code);
        const auto r = save({{"workspaceGap", 20}, {key, value}});
        QVERIFY(!r.ok);
        QCOMPARE(r.code, code);
        QCOMPARE(r.key, key);
        QVERIFY(configFiles().isEmpty());
        QVERIFY(!QDir(backupDir()).exists());
    }

    void unchangedSaveWritesNothing() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto r = save({{"panelHeight", 310}});
        QVERIFY(r.ok);
        QCOMPARE(r.code, "nothing_to_save");
        QVERIFY(store->backups().isEmpty());
    }

    void everyReplacementKeepsAnExactPrivateBackup() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto first = bytes(path());
        const auto r     = save({{"panelHeight", 320}});
        QVERIFY(r.ok);
        QCOMPARE(store->backups(), QStringList{r.backup});
        const auto file = backupDir() + "/" + r.backup;
        QCOMPARE(bytes(file), first);
        const auto others = QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther;
        QVERIFY(!(QFile::permissions(file) & others));
        QVERIFY(!(QFile::permissions(backupDir()) & (others | QFile::ExeGroup | QFile::ExeOther)));
        QVERIFY(save({{"panelHeight", 330}}).ok);
        QCOMPARE(store->backups().size(), 2);
        QCOMPARE(store->backups().last(), r.backup); // newest first
    }

    void clearingOverridesLeavesAValidEmptyFile() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        QVERIFY(save({}).ok);
        const auto s = store->load();
        QCOMPARE(s.state, "loaded");
        QVERIFY(s.values.isEmpty());
    }

    void externalChangeIsAConflict() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto reviewed = store->load().revision;
        OverrideStore other(schema, path(), backupDir());
        QVERIFY(other.save({{"workspaceGap", 9}}, reviewed).ok);
        const auto r = store->save({{"panelHeight", 320}}, reviewed);
        QCOMPARE(r.code, "conflict");
        QCOMPARE(store->load().values, (QVariantMap{{"workspaceGap", qlonglong(9)}}));
    }

    void fileCreatedOrRemovedMeanwhileIsAConflict() {
        const auto none = store->load().revision;
        QVERIFY(save({{"panelHeight", 310}}).ok);
        QCOMPARE(store->save({{"panelHeight", 320}}, none).code, "conflict");
        const auto reviewed = store->load().revision;
        QVERIFY(QFile::remove(path()));
        QCOMPARE(store->save({{"panelHeight", 320}}, reviewed).code, "conflict");
        QVERIFY(!QFile::exists(path()));
    }

    void changeDuringTheWriteIsAConflict() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const QByteArray edit = "-- edited while Studio was saving\n";
        store->beforeCommit   = [&] { put(path(), edit); };
        QCOMPARE(save({{"panelHeight", 320}}).code, "conflict");
        QCOMPARE(bytes(path()), edit);
        QCOMPARE(configFiles(), QStringList{"horizon-studio.lua"}); // staged copy removed
    }

    void handEditedFilesAreNeverOverwritten_data() {
        QTest::addColumn<QByteArray>("from");
        QTest::addColumn<QByteArray>("to");
        QTest::addColumn<QString>("state");
        QTest::newRow("comment") << QByteArray("\tpanelHeight") << QByteArray("\t-- mine\n\tpanelHeight") << "unrecognized";
        QTest::newRow("expression") << QByteArray("310") << QByteArray("300 + 10") << "unrecognized";
        QTest::newRow("theme") << QByteArray("panelHeight = 310") << QByteArray("panelColor = noctalia.colors.surface") << "unrecognized";
        QTest::newRow("unknown key") << QByteArray("panelHeight") << QByteArray("panelWidth") << "unrecognized";
        QTest::newRow("duplicate") << QByteArray("\tpanelHeight = 310,\n") << QByteArray("\tpanelHeight = 310,\n\tpanelHeight = 311,\n") << "unrecognized";
        QTest::newRow("trailing code") << QByteArray("}}})\n") << QByteArray("}}})\nhl.exec('x')\n") << "unrecognized";
        QTest::newRow("line endings") << QByteArray("310,\n") << QByteArray("310,\r\n") << "unrecognized";
        QTest::newRow("newer format") << QByteArray("overrides 1\n") << QByteArray("overrides 2\n") << "newer_format";
    }
    void handEditedFilesAreNeverOverwritten() {
        QFETCH(QByteArray, from);
        QFETCH(QByteArray, to);
        QFETCH(QString, state);
        QVERIFY(save({{"panelHeight", 310}}).ok);
        auto edited = bytes(path());
        QCOMPARE(edited.count(from), 1);
        edited.replace(from, to);
        put(path(), edited);
        const auto s = store->load();
        QCOMPARE(s.state, state);
        QVERIFY(s.values.isEmpty());
        QCOMPARE(store->save({{"panelHeight", 320}}, s.revision).code, state);
        QCOMPARE(bytes(path()), edited);
        QVERIFY(store->backups().isEmpty());
    }

    void truncatedAndEmptyFilesAreUnrecognized() {
        QVERIFY(save({{"panelHeight", 310}, {"workspaceGap", 20}}).ok);
        const auto full = bytes(path());
        for (qsizetype n = 0; n < full.size(); ++n) {
            put(path(), full.left(n));
            QCOMPARE(store->load().state, "unrecognized");
        }
    }

    void restoreReturnsExactBytesAndIsItselfReversible() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto original = bytes(path());
        const auto backup   = save({{"panelHeight", 320}}).backup;
        const auto newer    = bytes(path());
        QCOMPARE(store->readBackup(backup).values, (QVariantMap{{"panelHeight", qlonglong(310)}}));
        const auto r = store->restore(backup, store->load().revision);
        QVERIFY2(r.ok, qPrintable(r.code));
        QCOMPARE(r.code, "restored");
        QCOMPARE(bytes(path()), original);
        QVERIFY(store->restore(r.backup, r.revision).ok);
        QCOMPARE(bytes(path()), newer);
    }

    void restoreRecoversADamagedFileAndKeepsItsBytes() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto backup = save({{"panelHeight", 320}}).backup;
        put(path(), "hl.config({plugin = ");
        const auto r = store->restore(backup, store->load().revision);
        QVERIFY(r.ok);
        QCOMPARE(store->load().values, (QVariantMap{{"panelHeight", qlonglong(310)}}));
        QCOMPARE(bytes(backupDir() + "/" + r.backup), QByteArray("hl.config({plugin = "));
        // Damaged content is preserved but cannot be put back as a managed file.
        QCOMPARE(store->restore(r.backup, r.revision).code, "backup_invalid");
    }

    void restoreRejectsForeignNamesAndStaleRevisions() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto backup = save({{"panelHeight", 320}}).backup;
        const auto now    = bytes(path());
        for (const auto& name : {"../../config/horizon-studio.lua", "/etc/passwd", "", "nope.lua"})
            QCOMPARE(store->restore(name, store->load().revision).code, "backup_missing");
        QCOMPARE(store->restore(backup, "stale").code, "conflict");
        QCOMPARE(bytes(path()), now);
    }

    void failedBackupPreventsTheWrite() {
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto before = bytes(path());
        QVERIFY(QDir(dir->filePath("state")).removeRecursively());
        put(dir->filePath("state"), "a file where the directory should be");
        QCOMPARE(save({{"panelHeight", 320}}).code, "backup_failed");
        QCOMPARE(bytes(path()), before);
    }

    void failedWriteKeepsTheOriginal() {
        if (geteuid() == 0)
            QSKIP("permissions do not restrict root");
        QVERIFY(save({{"panelHeight", 310}}).ok);
        const auto before = bytes(path());
        const auto config = dir->filePath("config");
        QVERIFY(QFile::setPermissions(config, QFile::ReadOwner | QFile::ExeOwner));
        const auto r = save({{"panelHeight", 320}});
        QVERIFY(QFile::setPermissions(config, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QCOMPARE(r.code, "write_failed");
        QCOMPARE(bytes(path()), before);
        QCOMPARE(configFiles(), QStringList{"horizon-studio.lua"});
    }

    void unreadableFileBlocksSaving() {
        if (geteuid() == 0)
            QSKIP("permissions do not restrict root");
        QVERIFY(save({{"panelHeight", 310}}).ok);
        QVERIFY(QFile::setPermissions(path(), QFile::WriteOwner));
        QCOMPARE(store->load().state, "unreadable");
        QCOMPARE(store->save({{"panelHeight", 320}}, {}).code, "unreadable");
        QVERIFY(QFile::setPermissions(path(), QFile::ReadOwner | QFile::WriteOwner));
        QCOMPARE(store->load().values, (QVariantMap{{"panelHeight", qlonglong(310)}}));
    }

    void symlinkedConfigKeepsItsLink() {
        const auto real = dir->filePath("dotfiles.lua");
        QVERIFY(save({{"panelHeight", 310}}).ok);
        QVERIFY(QFile::rename(path(), real));
        QVERIFY(QFile::link(real, path()));
        QVERIFY(save({{"panelHeight", 320}}).ok);
        QVERIFY(QFileInfo(path()).isSymLink());
        QVERIFY(bytes(real).contains("panelHeight = 320"));
    }

    void neverCreatesTheConfigDirectory() {
        OverrideStore absent(schema, dir->filePath("nowhere/horizon-studio.lua"), backupDir());
        QCOMPARE(absent.save({{"panelHeight", 310}}, {}).code, "write_failed");
        QVERIFY(!QDir(dir->filePath("nowhere")).exists());
    }

#ifdef HORIZON_HAVE_LUA
    // Real Lua loads a base configuration with arbitrary expressions, then the overrides.
    void overridesPreserveBaseLuaAndDynamicTheme() {
        const QByteArray base = R"(local overview = { panelHeight = 200 + 80, workspaceGap = -1, exitKey = "Escape" }
local ok, theme = pcall(require, "noctalia")
if ok and theme.colors then overview.panelColor = theme.colors.surface end
hl.config({ plugin = { overview = overview } })
)";
        put(path("hyprspace.lua"), base);
        put(path("noctalia.lua"), "return { colors = { surface = SURFACE } }");
        QVERIFY(save({{"panelHeight", 310}, {"panelOpacity", 0.5}, {"onBottom", true}}).ok);
        for (const char* theme : {"rgb(111111)", "rgb(eeeeee)"}) { // a theme change stays visible
            lua_State* L = luaL_newstate();
            luaL_openlibs(L);
            lua_pushstring(L, theme);
            lua_setglobal(L, "SURFACE");
            const auto script = QStringLiteral(R"(package.path = "%1/?.lua"
live = {}
hl = { config = function(t) for k, v in pairs(t.plugin.overview) do live[k] = v end end }
require("hyprspace") require("horizon-studio")
assert(live.panelHeight == 310 and math.type(live.panelHeight) == "integer")
assert(live.panelOpacity == 0.5 and live.onBottom == 1)
assert(live.workspaceGap == -1 and live.exitKey == "Escape" and live.panelColor == SURFACE))").arg(dir->filePath("config"));
            const bool failed = luaL_dostring(L, script.toUtf8().constData()) != LUA_OK;
            const QByteArray error = failed ? lua_tostring(L, -1) : "";
            lua_close(L);
            QVERIFY2(!failed, error.constData());
        }
        QCOMPARE(bytes(path("hyprspace.lua")), base);
    }
#endif
};

QTEST_GUILESS_MAIN(StoreTest)
#include "tst_store.moc"
