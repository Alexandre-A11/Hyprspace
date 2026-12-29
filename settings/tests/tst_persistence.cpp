#include "FakeConfig.hpp"
#include "SessionController.hpp"

#include <QSignalSpy>
#include <QtTest>

using namespace Horizon;

class PersistenceTest : public QObject {
    Q_OBJECT

    const SettingsSchema&              schema = SettingsSchema::builtin();
    FakeHyprctl*                       hyprctl = nullptr;
    std::unique_ptr<FakeConfig>        config;
    std::unique_ptr<SessionController> session;

    void open() {
        session.reset();
        auto owner = std::make_unique<FakeHyprctl>(schema);
        hyprctl    = owner.get();
        config     = std::make_unique<FakeConfig>(schema, *hyprctl);
        session    = std::make_unique<SessionController>(schema, std::move(owner));
        session->enableStorage(config->paths(), 0);
    }
    // Starts an operation and returns its reported result.
    QVariantMap run(const std::function<bool()>& operation) {
        QSignalSpy finished(session.get(), &SessionController::finished);
        if (!operation() || (finished.isEmpty() && !finished.wait(5000)))
            return {{"code", "did not run"}};
        return finished.first().at(1).toMap();
    }
    QString code(const std::function<bool()>& operation) { return run(operation).value("code").toString(); }
    QString refresh() { return code([&] { return session->refresh(); }); }
    QString apply(const QVariantMap& draft) { return code([&] { return session->apply(draft); }); }
    QString save() { return code([&] { return session->save(); }); }
    QVariantMap saved() const { return session->storage().value("values").toMap(); }
    QVariant    live(const QString& key) const { return hyprctl->state.value(key); }

  private slots:
    void init() {
        open();
        config->integrate();
        QCOMPARE(refresh(), "refreshed");
    }
    void cleanup() { session.reset(); }

    void savesSessionChangesAndSurvivesRestart() {
        QCOMPARE(apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}), "applied");
        QCOMPARE(save(), "saved");
        QCOMPARE(saved(), (QVariantMap{{"panelHeight", qlonglong(320)}, {"panelOpacity", 0.5}}));
        QVERIFY(!session->canUndo()); // durable now
        config->reload();             // a restart
        QCOMPARE(live("panelHeight").toInt(), 320);
        QCOMPARE(live("panelOpacity").toDouble(), 0.5);
    }

    void laterSavesKeepEarlierOnesAndReload() {
        apply({{"panelHeight", 320}});
        save();
        config->reload();
        const int before = config->reloads;
        refresh();
        apply({{"workspaceGap", 20}});
        QCOMPARE(save(), "saved");
        QCOMPARE(config->reloads, before + 1);
        QCOMPARE(live("panelHeight").toInt(), 320);
        QCOMPARE(live("workspaceGap").toInt(), 20);
        QCOMPARE(session->values().value("workspaceGap").toInt(), 20);
        QCOMPARE(session->storage().value("backups").toList().size(), 1);
    }

    void refusesUntilTheConfigurationLoadsTheFile() {
        open(); // not integrated
        refresh();
        QCOMPARE(session->storage().value("integrated").toBool(), false);
        apply({{"panelHeight", 320}});
        QCOMPARE(save(), "not_integrated");
        QVERIFY(!QFile::exists(config->file()));
        QVERIFY(session->canUndo());
        QCOMPARE(session->values().value("panelHeight").toInt(), 320); // baseline kept
    }

    void detectsIntegration_data() {
        QTest::addColumn<QByteArray>("main");
        QTest::addColumn<QByteArray>("module");
        QTest::addColumn<bool>("expected");
        QTest::newRow("plain") << QByteArray("require(\"horizon-studio\")") << QByteArray() << true;
        QTest::newRow("protected") << QByteArray("local ok = pcall(require, 'horizon-studio')") << QByteArray() << true;
        QTest::newRow("no parentheses") << QByteArray("require \"horizon-studio\"") << QByteArray() << true;
        QTest::newRow("from a module") << QByteArray("require(\"config.hyprspace\")") << QByteArray("pcall(require, \"horizon-studio\")") << true;
        QTest::newRow("module not required") << QByteArray("-- nothing") << QByteArray("pcall(require, \"horizon-studio\")") << false;
        QTest::newRow("commented") << QByteArray("  -- require(\"horizon-studio\")") << QByteArray() << false;
        QTest::newRow("similar name") << QByteArray("require(\"horizon-studio-old\")") << QByteArray() << false;
        QTest::newRow("cycle") << QByteArray("require(\"config.hyprspace\")") << QByteArray("require(\"hyprland\")") << false;
    }
    void detectsIntegration() {
        QFETCH(QByteArray, main);
        QFETCH(QByteArray, module);
        QFETCH(bool, expected);
        config->write("hyprland.lua", main);
        config->write("config/hyprspace.lua", module);
        refresh();
        QCOMPARE(session->storage().value("integrated").toBool(), expected);
    }

    void neverChangesTheUsersFiles() {
        const auto main = config->read("hyprland.lua"), module = config->read("config/hyprspace.lua");
        apply({{"panelHeight", 320}});
        save();
        const auto key = QStringLiteral("panelHeight");
        code([&] { return session->removeSaved(key); });
        QCOMPARE(config->read("hyprland.lua"), main);
        QCOMPARE(config->read("config/hyprspace.lua"), module);
    }

    void externalLiveChangeIsNotSaved() {
        apply({{"panelHeight", 320}});
        hyprctl->state["panelHeight"] = qlonglong(400);
        const auto result = run([&] { return session->save(); });
        QCOMPARE(result.value("code").toString(), "conflict");
        QCOMPARE(result.value("key").toString(), "panelHeight");
        QVERIFY(!QFile::exists(config->file()));
        QCOMPARE(session->values().value("panelHeight").toInt(), 400);
    }

    void unreadableValueIsNotSaved() {
        apply({{"panelHeight", 320}});
        hyprctl->malformedKeys.insert("panelHeight");
        QCOMPARE(save(), "read_failed");
        QVERIFY(!QFile::exists(config->file()));
    }

    void fileChangedSinceReviewIsAConflict() {
        apply({{"panelHeight", 320}});
        save();
        apply({{"panelHeight", 330}});
        OverrideStore other(schema, config->file(), config->paths().backupDir);
        QVERIFY(other.save({{"workspaceGap", 9}}, other.load().revision).ok);
        QCOMPARE(save(), "file_conflict");
        QCOMPARE(saved(), (QVariantMap{{"workspaceGap", qlonglong(9)}})); // now visible for review
        QVERIFY(session->canUndo());
        // The first save created the file, so Hyprland does not watch it yet and the
        // other program's value only becomes active on the next reload.
        QCOMPARE(save(), "saved_not_active");
        config->reload();
        QCOMPARE(refresh(), "refreshed");
        QCOMPARE(live("workspaceGap").toInt(), 9);
        QCOMPARE(live("panelHeight").toInt(), 330);
        QCOMPARE(saved(), (QVariantMap{{"panelHeight", qlonglong(330)}, {"workspaceGap", qlonglong(9)}}));
    }

    void handEditedFileBlocksSavingButKeepsTheSession() {
        config->write("horizon-studio.lua", "-- mine\n");
        config->reload();
        refresh();
        QCOMPARE(session->storage().value("state").toString(), "unrecognized");
        apply({{"panelHeight", 320}});
        QCOMPARE(save(), "unrecognized");
        QCOMPARE(config->read("horizon-studio.lua"), QByteArray("-- mine\n"));
        QVERIFY(session->canUndo());
    }

    void reportsWhenAnotherFileWins() {
        apply({{"panelHeight", 320}});
        save();
        config->loadedLater["panelHeight"] = qlonglong(280);
        config->reload();
        refresh();
        apply({{"panelHeight", 330}});
        const auto result = run([&] { return session->save(); });
        QCOMPARE(result.value("code").toString(), "saved_not_active");
        QCOMPARE(result.value("ok").toBool(), false);
        QCOMPARE(session->values().value("panelHeight").toInt(), 280);
    }

    void removingHandsTheSettingBack() {
        apply({{"panelHeight", 320}, {"workspaceGap", 20}});
        save();
        config->reload();
        refresh();
        QCOMPARE(code([&] { return session->removeSaved("panelHeight"); }), "removed");
        QCOMPARE(live("panelHeight"), config->base["panelHeight"]);
        QCOMPARE(session->values().value("panelHeight"), config->base["panelHeight"]);
        QCOMPARE(saved(), (QVariantMap{{"workspaceGap", qlonglong(20)}}));
        QCOMPARE(code([&] { return session->removeSaved("panelHeight"); }), "file_conflict"); // already gone
    }

    void restoresABackup() {
        apply({{"panelHeight", 320}});
        save();
        config->reload();
        refresh();
        apply({{"panelHeight", 330}, {"workspaceGap", 20}});
        save();
        const auto backup = session->storage().value("backups").toList().first().toMap();
        QCOMPARE(backup.value("count").toInt(), 1);
        QVERIFY(backup.value("valid").toBool());
        QVERIFY(qAbs(backup.value("time").toDateTime().secsTo(QDateTime::currentDateTimeUtc())) < 60);
        QCOMPARE(code([&] { return session->restoreBackup(backup.value("name").toString()); }), "restored");
        QCOMPARE(live("panelHeight").toInt(), 320);
        QCOMPARE(live("workspaceGap"), config->base["workspaceGap"]);
        QCOMPARE(session->storage().value("backups").toList().size(), 2);
    }

    void fileChangesWaitForPendingSessionValues() {
        apply({{"panelHeight", 320}});
        save();
        apply({{"workspaceGap", 20}});
        const auto before = config->read("horizon-studio.lua");
        QCOMPARE(code([&] { return session->removeSaved("panelHeight"); }), "session_pending");
        QCOMPARE(code([&] { return session->restoreBackup("any"); }), "session_pending");
        QCOMPARE(config->read("horizon-studio.lua"), before);
        QCOMPARE(live("workspaceGap").toInt(), 20);
    }

    void nothingToSaveWithoutSessionChanges() {
        const auto result = run([&] { return session->save(); });
        QCOMPARE(result.value("code").toString(), "nothing_to_save");
        QVERIFY(result.value("ok").toBool());
        QVERIFY(!QFile::exists(config->file()));
    }

    void withoutStorageNothingIsOffered() {
        SessionController plain(schema, std::make_unique<FakeHyprctl>(schema));
        QVERIFY(plain.storage().isEmpty());
        QVERIFY(!plain.save() && !plain.removeSaved("panelHeight") && !plain.restoreBackup("x"));
        QVERIFY(!plain.busy());
    }
};

QTEST_GUILESS_MAIN(PersistenceTest)
#include "tst_persistence.moc"
