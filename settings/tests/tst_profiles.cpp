#include "ProfileStore.hpp"

#include "FakeConfig.hpp"
#include "SessionController.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <unistd.h>

using namespace Horizon;

class ProfilesTest : public QObject {
    Q_OBJECT

    const SettingsSchema&          schema = SettingsSchema::builtin();
    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<ProfileStore>  store;

    QString path(const QString& name) const { return dir->filePath(name); }
    static QByteArray bytes(const QString& file) {
        QFile f(file);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<unreadable>");
    }
    static void put(const QString& file, const QByteArray& data) {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(data), data.size());
    }
    // Every file under the test directory with its contents.
    QMap<QString, QByteArray> everything() const {
        QMap<QString, QByteArray> out;
        QDirIterator              it(dir->path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const auto file = it.next();
            out.insert(file, bytes(file));
        }
        return out;
    }
    Profile only() const {
        const auto all = store->profiles();
        return all.size() == 1 ? all.first() : Profile{};
    }
    static QByteArray profile(const QByteArray& values, const QByteArray& name = "\"Work\"", const QByteArray& version = "1") {
        return "{\"format\":\"horizon-studio-profile\",\"version\":" + version + ",\"name\":" + name + ",\"values\":" + values + "}";
    }

  private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        store = std::make_unique<ProfileStore>(schema, path("data/profiles"), path("state/copies"));
    }

    void readingCreatesNothing() {
        QVERIFY(store->profiles().isEmpty() && store->copies().isEmpty());
        QVERIFY(QDir(dir->path()).isEmpty());
    }

    void createsAVersionedFile() {
        const auto r = store->create("  Trabalho   diário ", {{"panelHeight", 320}, {"panelOpacity", 0.8}});
        QVERIFY2(r.ok, qPrintable(r.code));
        QCOMPARE(r.code, "profile_created");
        QCOMPARE(r.name, "Trabalho diário");
        const auto p = only();
        QCOMPARE(p.state, "loaded");
        QCOMPARE(p.name, "Trabalho diário");
        QCOMPARE(p.values, (QVariantMap{{"panelHeight", qlonglong(320)}, {"panelOpacity", 0.8}}));
        const auto json = QJsonDocument::fromJson(bytes(path("data/profiles/" + p.id + ".json"))).object();
        QCOMPARE(json.value("version").toInt(), 1);
        QVERIFY(store->copies().isEmpty());
    }

    void everyLimitRoundTrips() {
        for (const bool upper : {false, true}) {
            QVariantMap live;
            for (const auto& d : schema.entries())
                if (d.sessionWritable() && d.isNumeric())
                    live[d.key] = upper ? d.max : d.min;
            QStringList left;
            const auto  values = store->capture(live, &left);
            QVERIFY(left.isEmpty());
            QCOMPARE(values.size(), live.size());
            const auto name = upper ? "max" : "min";
            QVERIFY(store->create(name, values).ok);
            for (const auto& p : store->profiles())
                if (p.name == name)
                    QCOMPARE(p.values, values);
        }
    }

    void captureLeavesOutWhatCannotBeUsed() {
        QVariantMap live;
        for (const auto& d : schema.entries())
            live[d.key] = d.defaultValue;
        live.remove("panelHeight");
        live["panelOpacity"] = 7.5;
        QStringList left;
        const auto  values = store->capture(live, &left);
        left.sort();
        QCOMPARE(left, (QStringList{"panelHeight", "panelOpacity"}));
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            QVERIFY(schema.find(it.key())->sessionWritable() && schema.find(it.key())->isNumeric()); // no colors or text
    }

    void refusesBadNames_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("empty") << "";
        QTest::newRow("blank") << "   ";
        QTest::newRow("long") << QString(61, 'x');
        QTest::newRow("control") << QString("a%1b").arg(QChar(0x07));
        QTest::newRow("reordering") << QString("a%1b").arg(QChar(0x202e));
        QTest::newRow("broken surrogate") << QString(QChar(0xd800));
    }
    void refusesBadNames() {
        QFETCH(QString, name);
        QCOMPARE(store->create(name, {{"panelHeight", 320}}).code, "profile_name_invalid");
        QVERIFY(store->profiles().isEmpty());
    }

    void namesNeverBecomePaths() {
        for (const auto* name : {"../../escape", "/etc/passwd", "a/b", ".hidden"})
            QVERIFY(store->create(name, {{"panelHeight", 320}}).ok);
        QCOMPARE(store->profiles().size(), 4);
        for (const auto& file : everything().keys())
            QVERIFY(file.startsWith(path("data/profiles/")));
    }

    void namesAreUnique() {
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        const auto before = everything();
        QCOMPARE(store->create("work", {{"panelHeight", 330}}).code, "profile_name_taken");
        QCOMPARE(everything(), before);
        QVERIFY(store->create("Play", {{"panelHeight", 330}}).ok);
        const auto play = store->profiles().first();
        QCOMPARE(play.name, "Play"); // sorted
        QCOMPARE(store->rename(play.id, "WORK", play.revision).code, "profile_name_taken");
        QVERIFY(store->rename(play.id, "PLAY", play.revision).ok); // its own name, other case
    }

    void updateRenameAndRemoveKeepCopies() {
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        const auto first = only();
        QCOMPARE(store->update(first.id, {{"panelHeight", 330}}, first.revision).code, "profile_updated");
        const auto second = only();
        QCOMPARE(second.id, first.id);
        QCOMPARE(second.values.value("panelHeight").toInt(), 330);
        QCOMPARE(store->copies().size(), 1);
        QCOMPARE(store->rename(second.id, "Office", second.revision).code, "profile_renamed");
        QCOMPARE(only().values, second.values);
        QCOMPARE(store->remove(first.id, only().revision).code, "profile_removed");
        QVERIFY(store->profiles().isEmpty());

        const auto copies = store->copies();
        QCOMPARE(copies.size(), 3);
        QCOMPARE(copies[0].profile.name, "Office"); // newest first
        QCOMPARE(copies[2].profile.revision, first.revision);
        QVERIFY(qAbs(copies[0].time.secsTo(QDateTime::currentDateTimeUtc())) < 60);

        // The exact earlier contents come back under the same identity.
        QCOMPARE(store->recover(copies[2].ref).code, "profile_recovered");
        QCOMPARE(only().id, first.id);
        QCOMPARE(only().revision, first.revision);
        // Recovering over an existing profile keeps that one too.
        QCOMPARE(store->recover(copies[0].ref).code, "profile_recovered");
        QCOMPARE(only().name, "Office");
        QCOMPARE(store->copies().size(), 2);
        QCOMPARE(store->recover("../" + first.id).code, "backup_missing");
    }

    void recoverAvoidsATakenName() {
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        QVERIFY(store->remove(only().id, only().revision).ok);
        QVERIFY(store->create("Work", {{"panelHeight", 400}}).ok);
        const auto r = store->recover(store->copies().first().ref);
        QVERIFY2(r.ok, qPrintable(r.code));
        QCOMPARE(r.name, "Work (2)");
        QCOMPARE(store->profiles().size(), 2);
    }

    void changesSinceTheUserLookedAreConflicts() {
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        const auto seen = only();
        ProfileStore other(schema, path("data/profiles"), path("state/copies"));
        QVERIFY(other.update(seen.id, {{"panelHeight", 400}}, seen.revision).ok);
        const auto before = everything();
        QCOMPARE(store->update(seen.id, {{"panelHeight", 330}}, seen.revision).code, "profile_conflict");
        QCOMPARE(store->rename(seen.id, "Other", seen.revision).code, "profile_conflict");
        QCOMPARE(store->remove(seen.id, seen.revision).code, "profile_conflict");
        QCOMPARE(store->remove("absent", {}).code, "profile_conflict");
        QCOMPARE(everything(), before);
    }

    void anotherWindowWritingIsBusy() {
        QVERIFY(QDir().mkpath(path("state/copies")));
        QLockFile lock(path("state/copies/profiles.lock"));
        QVERIFY(lock.tryLock(0));
        QCOMPARE(store->create("Work", {{"panelHeight", 320}}).code, "profile_busy");
        QVERIFY(store->profiles().isEmpty());
    }

    void exportThenImportGivesTheSameProfile() {
        QVERIFY(store->create("Work ação", {{"panelHeight", 320}, {"panelOpacity", 0.123456}}).ok);
        const auto source = only();
        QCOMPARE(store->exportTo(source.id, dir->path()).file, path("Work ação.json"));
        QVERIFY(!bytes(path("Work ação.json")).contains(QDir::homePath().toUtf8()));

        ProfileStore elsewhere(schema, path("other/profiles"), path("other/copies"));
        QCOMPARE(elsewhere.importFile(path("Work ação.json")).code, "profile_imported");
        const auto copy = elsewhere.profiles().first();
        QCOMPARE(copy.name, source.name);
        QCOMPARE(copy.values, source.values);
        // Importing where the name exists adds, never replaces.
        QCOMPARE(store->importFile(path("Work ação.json")).name, "Work ação (2)");
        QCOMPARE(store->profiles().first().revision, source.revision);
    }

    void exportNeverReplacesAFile() {
        QVERIFY(QDir(dir->path()).mkpath("out"));
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        put(path("out/Work.json"), "mine");
        QVERIFY(QFile::link(path("nowhere"), path("out/Work (2).json"))); // dangling
        QCOMPARE(store->exportTo(only().id, path("out")).file, path("out/Work (3).json"));
        QCOMPARE(bytes(path("out/Work.json")), QByteArray("mine"));
        QVERIFY(!QFile::exists(path("nowhere")));
    }

    void exportFailuresLeaveNothing() {
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        const auto before = everything();
        QCOMPARE(store->exportTo(only().id, path("missing")).code, "profile_export_failed");
        QCOMPARE(store->exportTo(only().id, "").code, "profile_export_failed");
        QCOMPARE(store->exportTo("absent", dir->path()).code, "profile_conflict");
        if (geteuid() != 0) {
            QVERIFY(QDir(dir->path()).mkpath("locked"));
            QVERIFY(QFile::setPermissions(path("locked"), QFile::ReadOwner | QFile::ExeOwner));
            QCOMPARE(store->exportTo(only().id, path("locked")).code, "profile_export_failed");
        }
        QCOMPARE(everything(), before);
    }

    void exportedNamesStayInTheFolder() {
        QVERIFY(QDir(dir->path()).mkpath("a/out"));
        for (const auto* name : {"../up", "/etc/x", ".hidden", "a\\b:c", ".."})
            QVERIFY(store->create(name, {{"panelHeight", 320}}).ok);
        for (const auto& p : store->profiles()) {
            const auto r = store->exportTo(p.id, path("a/out"));
            QVERIFY2(r.ok, qPrintable(r.code));
            QCOMPARE(QFileInfo(r.file).absolutePath(), path("a/out"));
        }
        QCOMPARE(QDir(path("a/out")).entryList({"*.json"}, QDir::Files).size(), 5);
    }

    void invalidImportChangesNothing_data() {
        QTest::addColumn<QByteArray>("contents");
        QTest::addColumn<QString>("code");
        QTest::addColumn<QString>("key");
        const QString bad = "profile_invalid", other = "profile_unrecognized";
        QTest::newRow("empty") << QByteArray() << other << "";
        QTest::newRow("not json") << QByteArray("hl.config({})") << other << "";
        QTest::newRow("truncated") << profile("{\"panelHeight\":320}").chopped(1) << other << "";
        QTest::newRow("array") << QByteArray("[]") << other << "";
        QTest::newRow("other format") << QByteArray("{\"format\":\"x\",\"version\":1}") << other << "";
        QTest::newRow("newer") << profile("{\"panelHeight\":320}", "\"Work\"", "2") << "newer_format" << "";
        QTest::newRow("version text") << profile("{\"panelHeight\":320}", "\"Work\"", "\"1\"") << bad << "";
        QTest::newRow("version zero") << profile("{\"panelHeight\":320}", "\"Work\"", "0") << bad << "";
        QTest::newRow("no name") << profile("{\"panelHeight\":320}", "null") << bad << "";
        QTest::newRow("padded name") << profile("{\"panelHeight\":320}", "\" Work\"") << bad << "";
        QTest::newRow("no values") << profile("{}") << bad << "";
        QTest::newRow("values list") << profile("[1]") << bad << "";
        QTest::newRow("extra field") << profile("{\"panelHeight\":320},\"lua\":\"os.exit()\"") << bad << "";
        QTest::newRow("unknown setting") << profile("{\"panelHeight\":320,\"nope\":1}") << bad << "nope";
        QTest::newRow("code as key") << profile("{\"x=1}}}) os.exit() --\":1}") << bad << "x=1}}}) os.exit() --";
        QTest::newRow("color") << profile("{\"panelColor\":1}") << bad << "panelColor";
        QTest::newRow("text value") << profile("{\"panelHeight\":\"320\"}") << bad << "panelHeight";
        QTest::newRow("boolean value") << profile("{\"panelHeight\":true}") << bad << "panelHeight";
        QTest::newRow("null value") << profile("{\"panelHeight\":null}") << bad << "panelHeight";
        QTest::newRow("fraction") << profile("{\"panelHeight\":320.5}") << bad << "panelHeight";
        QTest::newRow("too large") << profile("{\"panelOpacity\":2}") << bad << "panelOpacity";
        QTest::newRow("overflow") << profile("{\"panelHeight\":1e300}") << bad << "panelHeight";
        QTest::newRow("repeated setting") << profile("{\"panelOpacity\":9,\"panelOpacity\":1}") << bad << "";
        QTest::newRow("one bad among good") << profile("{\"panelHeight\":320,\"panelOpacity\":-1}") << bad << "panelOpacity";
    }
    void invalidImportChangesNothing() {
        QFETCH(QByteArray, contents);
        QFETCH(QString, code);
        QFETCH(QString, key);
        QVERIFY(store->create("Mine", {{"panelHeight", 300}}).ok);
        put(path("in.json"), contents);
        const auto before = everything();
        const auto r      = store->importFile(path("in.json"));
        QVERIFY(!r.ok);
        QCOMPARE(r.code, code);
        QCOMPARE(r.errors.keys(), key.isEmpty() ? QStringList() : QStringList{key});
        QCOMPARE(everything(), before);
    }

    void punctuationInNamesIsNotStructure() {
        for (const auto* name : {"a:b", "quote \" : \\", "\\", "Escritório: manhã"})
            QVERIFY2(store->create(name, {{"panelHeight", 320}}).ok, name);
        for (const auto& p : store->profiles())
            QCOMPARE(p.state, "loaded");
    }

    void unreadableImports() {
        QCOMPARE(store->importFile(path("missing.json")).code, "profile_unreadable");
        QCOMPARE(store->importFile(dir->path()).code, "profile_unreadable");
        put(path("big.json"), QByteArray((1 << 20) + 1, ' '));
        QCOMPARE(store->importFile(path("big.json")).code, "profile_unreadable");
        QVERIFY(store->profiles().isEmpty());
    }

    void damagedProfilesAreShownAndNeverUsed() {
        QVERIFY(store->create("Work", {{"panelHeight", 320}}).ok);
        put(path("data/profiles/broken.json"), "{oops");
        const auto broken = store->profiles().first();
        QCOMPARE(broken.id, "broken");
        QCOMPARE(broken.state, "profile_unrecognized");
        QVERIFY(broken.values.isEmpty());
        QCOMPARE(store->update("broken", {{"panelHeight", 320}}, broken.revision).code, "profile_conflict");
        QCOMPARE(store->exportTo("broken", dir->path()).code, "profile_conflict");
        QCOMPARE(store->remove("broken", broken.revision).code, "profile_removed");
        QCOMPARE(only().name, "Work");
        // Kept on disk, but not offered, since it could not be used.
        QCOMPARE(QDir(path("state/copies/broken")).entryList({"*.json"}).size(), 1);
        QVERIFY(store->copies().isEmpty());
    }

    void controllerNeverWritesToTheCompositor() {
        auto              owner = std::make_unique<FakeHyprctl>(schema);
        auto&             hyprctl = *owner;
        FakeConfig        config(schema, hyprctl);
        SessionController session(schema, std::move(owner));
        session.enableStorage(config.paths(), 0);
        const auto run = [&](const std::function<bool()>& operation) {
            QSignalSpy finished(&session, &SessionController::finished);
            if (!operation() || (finished.isEmpty() && !finished.wait(5000)))
                return QVariantMap{{"code", "did not run"}};
            return finished.first().at(1).toMap();
        };
        const auto items = [&] { return session.profiles().value("items").toList(); };
        run([&] { return session.refresh(); });

        // A value changed since the last read must not be captured stale.
        hyprctl.state["panelHeight"]  = qlonglong(333);
        hyprctl.state["panelOpacity"] = 7.5;
        auto r = run([&] { return session.createProfile("Work"); });
        QCOMPARE(r.value("code").toString(), "profile_created_partial");
        QCOMPARE(r.value("subject").toString(), "Work");
        QCOMPARE(r.value("leftOut").toStringList(), QStringList{"panelOpacity"});
        QCOMPARE(items().size(), 1);
        const auto item = items().first().toMap();
        const auto id   = item.value("id").toString();
        QCOMPARE(item.value("values").toMap().value("panelHeight").toInt(), 333);
        QCOMPARE(session.values().value("panelHeight").toInt(), 333);

        hyprctl.state["panelOpacity"] = 0.5;
        QCOMPARE(run([&] { return session.updateProfile(id); }).value("code").toString(), "profile_updated");
        QCOMPARE(items().first().toMap().value("values").toMap().value("panelOpacity").toDouble(), 0.5);
        QCOMPARE(run([&] { return session.renameProfile(id, "Office"); }).value("code").toString(), "profile_renamed");
        r = run([&] { return session.exportProfile(id, QUrl::fromLocalFile(config.file(".."))); });
        QCOMPARE(r.value("code").toString(), "profile_exported");
        const auto file = QUrl::fromLocalFile(r.value("detail").toString());
        QCOMPARE(run([&] { return session.removeProfile(id); }).value("code").toString(), "profile_removed");
        QCOMPARE(run([&] { return session.importProfile(file); }).value("code").toString(), "profile_imported");
        QCOMPARE(run([&] { return session.importProfile(QUrl("https://example.org/a.json")); }).value("code").toString(), "profile_unreadable");
        const auto copies = session.profiles().value("copies").toList();
        QCOMPARE(copies.size(), 2);
        r = run([&] { return session.recoverProfile(copies.last().toMap().value("ref").toString()); });
        QCOMPARE(r.value("code").toString(), "profile_recovered");
        QCOMPARE(hyprctl.evalCount(), 0);
        QVERIFY(!QFile::exists(config.file()));
        QCOMPARE(session.values().size(), hyprctl.state.size()); // baseline untouched by file work
    }

    void nothingReadMeansNothingStored() {
        auto  owner   = std::make_unique<FakeHyprctl>(schema);
        auto& hyprctl = *owner;
        FakeConfig config(schema, hyprctl);
        for (const auto& key : schema.keys())
            hyprctl.malformedKeys.insert(key);
        SessionController session(schema, std::move(owner));
        session.enableStorage(config.paths(), 0);
        QSignalSpy finished(&session, &SessionController::finished);
        QVERIFY(session.createProfile("Work"));
        QVERIFY(!finished.isEmpty() || finished.wait(5000));
        QCOMPARE(finished.first().at(1).toMap().value("ok").toBool(), false);
        QVERIFY(session.profiles().value("items").toList().isEmpty());
    }
};

QTEST_GUILESS_MAIN(ProfilesTest)
#include "tst_profiles.moc"
