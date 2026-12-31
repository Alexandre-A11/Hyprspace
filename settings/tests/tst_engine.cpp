#include "FakeHyprctl.hpp"
#include "SessionController.hpp"
#include "SessionEngine.hpp"
#include "Values.hpp"

#include <QSignalSpy>
#include <QtTest>

using namespace Horizon;

class EngineTest : public QObject {
    Q_OBJECT

    const SettingsSchema& schema = SettingsSchema::builtin();

    static QVariantMap baselineOf(const FakeHyprctl& fake) {
        QVariantMap m;
        for (auto it = fake.state.cbegin(); it != fake.state.cend(); ++it)
            m.insert(it.key(), it.value());
        return m;
    }

    // Every command must be an argument array of the expected shape.
    static void verifyCommandShapes(const FakeHyprctl& fake) {
        static const QRegularExpression eval(QStringLiteral(R"(^local expected = \{[A-Za-z0-9 =,.\-]+\} .* end end hl\.config\(\{plugin = \{overview = \{[A-Za-z0-9 =,.\-]+\}\}\}\)$)"));
        for (const auto& call : fake.calls) {
            QVERIFY(!call.isEmpty());
            if (call[0] == "eval")
                QVERIFY2(call.size() == 2 && eval.match(call[1]).hasMatch(), qPrintable(call.join(' ')));
            else
                QVERIFY2(call[0] == "--batch" || (call[0] == "-j" && call.value(1) == "getoption"), qPrintable(call.join(' ')));
        }
    }

  private slots:
    // ---- reading -------------------------------------------------------------------

    void refreshReadsEverythingInOneBatch() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QVERIFY(r.ok);
        QCOMPARE(r.code, "refreshed");
        QCOMPARE(r.values.size(), 108);
        QCOMPARE(fake.calls.size(), 1);
        QCOMPARE(fake.calls[0][0], "--batch");
        QCOMPARE(r.values.value("panelHeight"), QVariant(qlonglong(250)));
        QCOMPARE(r.values.value("panelOpacity").toDouble(), 1.0);
    }

    void refreshKeepsZeroAndEmptyValues() {
        FakeHyprctl fake(schema);
        fake.state["panelRounding"]            = qlonglong(0);
        fake.state["panelOpacity"]             = 0.0;
        fake.state["workspaceLabelFontFamily"] = QString();
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QVERIFY(r.ok);
        QCOMPARE(r.values.value("panelRounding"), QVariant(qlonglong(0)));
        QCOMPARE(r.values.value("panelOpacity").toDouble(), 0.0);
        QVERIFY(r.values.contains("workspaceLabelFontFamily"));
        QCOMPARE(r.values.value("workspaceLabelFontFamily").toString(), QString());
    }

    void refreshFallsBackWhenBatchFails() {
        FakeHyprctl fake(schema);
        fake.batchUnsupported = true;
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QVERIFY(r.ok);
        QCOMPARE(r.values.size(), 108);
        QCOMPARE(fake.calls.size(), 109);
    }

    void refreshReportsPerKeyErrors() {
        FakeHyprctl fake(schema);
        fake.malformedKeys   = {"panelHeight"};
        fake.wrongOptionKeys = {"panelOpacity"};
        fake.wrongTypeKeys   = {"workspaceGap"};
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QVERIFY(!r.ok);
        QCOMPARE(r.code, "partial_read");
        QCOMPARE(r.errors.value("panelHeight").toString(), "malformed_response");
        QCOMPARE(r.errors.value("panelOpacity").toString(), "wrong_option");
        QCOMPARE(r.errors.value("workspaceGap").toString(), "wrong_type");
        QCOMPARE(r.values.size(), 105);
        QVERIFY(!r.values.contains("panelHeight"));
    }

    void refreshWithoutPluginReportsMissingOptions() {
        FakeHyprctl fake(schema);
        fake.pluginMissing = true;
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QVERIFY(!r.ok);
        QVERIFY(r.values.isEmpty());
        QCOMPARE(r.errors.size(), 108);
        QCOMPARE(r.errors.value("panelHeight").toString(), "missing_option");
    }

    void refreshTimeoutIsExplicitForEveryKey() {
        FakeHyprctl fake(schema);
        fake.timeoutKeys = {"panelColor"};
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QVERIFY(!r.ok);
        QCOMPARE(r.errors.size(), 108);
        QCOMPARE(r.errors.value("exitKey").toString(), "timeout");
        QCOMPARE(fake.calls.size(), 1); // no per-key retries against a stalled compositor
    }

    void refreshIndividualTimeoutStopsEarly() {
        FakeHyprctl fake(schema);
        fake.batchUnsupported = true;
        fake.timeoutKeys      = {"panelHeight"}; // 7th key in schema order
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QCOMPARE(r.values.size(), 6);
        QCOMPARE(r.errors.size(), 102);
        QCOMPARE(fake.calls.size(), 1 + 7);
    }

    void refreshProcessNotStarted() {
        FakeHyprctl fake(schema);
        fake.notStarted = true;
        SessionEngine engine(schema, fake);
        const auto    r = engine.refresh();
        QCOMPARE(r.errors.size(), 108);
        QCOMPARE(r.errors.value("panelHeight").toString(), "process_failed");
    }

    // ---- apply ---------------------------------------------------------------------

    void applyWritesTypedLiteralsInOneEval() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 320.0}, {"panelOpacity", 0.5}, {"workspaceDragScale", 1.5}, {"disableBlur", 1.0}},
                                       baselineOf(fake));
        QVERIFY2(r.ok, qPrintable(r.code));
        QCOMPARE(r.code, "applied");
        QCOMPARE(fake.evalCount(), 1);
        QVERIFY(fake.evals[0].endsWith("hl.config({plugin = {overview = {disableBlur = 1, panelHeight = 320, panelOpacity = 0.5, workspaceDragScale = 1.5}}})"));
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(320)));
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 0.5);
        QCOMPARE(r.values.value("panelHeight"), QVariant(qlonglong(320)));
        QCOMPARE(r.changed.size(), 4);
        QVERIFY(engine.canUndo());
        verifyCommandShapes(fake);
    }

    void applyIntegralFloatStaysFloat() {
        FakeHyprctl fake(schema);
        fake.state["workspaceDragScale"] = 1.5;
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"workspaceDragScale", 1.0}}, baselineOf(fake));
        QVERIFY(r.ok);
        QVERIFY(fake.evals[0].contains("workspaceDragScale = 1.0"));
    }

    void applyRejectsInvalidInputWithoutWriting_data() {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QVariant>("value");
        QTest::addColumn<QString>("code");
        QTest::newRow("unknown") << "panelWidth" << QVariant(1) << "unknown_key";
        QTest::newRow("injection key") << "panelHeight = 1}}}) os.execute('rm') --" << QVariant(1) << "unknown_key";
        QTest::newRow("color") << "panelColor" << QVariant(1) << "not_writable";
        QTest::newRow("string") << "exitKey" << QVariant(QStringLiteral("Escape")) << "not_writable";
        QTest::newRow("reload-only") << "animationScrollSpeed" << QVariant(2.0) << "not_writable";
        QTest::newRow("layout") << "affectStrut" << QVariant(1) << "not_writable";
        QTest::newRow("unsupported") << "adaptiveHeight" << QVariant(1) << "not_writable";
        QTest::newRow("text value") << "panelOpacity" << QVariant(QStringLiteral("0.5")) << "invalid_type";
        QTest::newRow("range") << "panelOpacity" << QVariant(5.0) << "out_of_range";
        QTest::newRow("integer") << "panelHeight" << QVariant(300.5) << "not_integer";
        QTest::newRow("bool") << "disableBlur" << QVariant(2) << "out_of_range";
    }
    void applyRejectsInvalidInputWithoutWriting() {
        QFETCH(QString, key);
        QFETCH(QVariant, value);
        QFETCH(QString, code);
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{key, value}}, baselineOf(fake));
        QVERIFY(!r.ok);
        QCOMPARE(r.code, code);
        QCOMPARE(r.key, key);
        QVERIFY(fake.calls.isEmpty());
    }

    void applyRequiresBaseline() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 300}}, {});
        QCOMPARE(r.code, "baseline_missing");
        QVERIFY(fake.calls.isEmpty());
    }

    void applyDetectsConflict() {
        FakeHyprctl fake(schema);
        auto        baseline = baselineOf(fake);
        fake.state["panelHeight"] = qlonglong(300); // edited elsewhere after we read
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baseline);
        QVERIFY(!r.ok);
        QCOMPARE(r.code, "conflict");
        QCOMPARE(r.key, "panelHeight");
        QCOMPARE(r.values.value("panelHeight"), QVariant(qlonglong(300))); // fresh value for the UI
        QCOMPARE(fake.evalCount(), 0);
    }

    void retryAfterConflictPreservesExternalBaseline() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}}, baselineOf(fake)).ok);
        const auto baseline = baselineOf(fake);
        fake.state["panelHeight"] = qlonglong(310);
        const auto conflict = engine.apply({{"panelHeight", 320}}, baseline);
        QCOMPARE(conflict.code, "conflict");
        QVERIFY(engine.apply({{"panelHeight", 320}}, conflict.values).ok);
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 310);
    }

    void rollbackSkipsConcurrentEdit() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        fake.ignoreWrites = {"panelHeight"};
        fake.afterEval = [&] { fake.state["panelHeight"] = qlonglong(310); };
        const auto r = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QVERIFY(!r.ok);
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
        QCOMPARE(fake.evalCount(), 2);
        QVERIFY(!fake.evals.last().contains("panelHeight"));
        QCOMPARE(r.code, "external_change");
        QVERIFY(!engine.canUndo());
    }

    void unreadAfterWriteInvalidatesBaseline() {
        auto owner = std::make_unique<FakeHyprctl>(schema);
        auto* fake = owner.get();
        SessionController controller(schema, std::move(owner));
        QSignalSpy finished(&controller, &SessionController::finished);
        QVERIFY(controller.refresh());
        QVERIFY(finished.wait(5000));
        fake->beforeEval = [fake] { fake->malformedKeys.insert("panelHeight"); };
        QVERIFY(controller.apply({{"panelHeight", 320}}));
        QVERIFY(finished.wait(5000));
        QCOMPARE(finished.last().at(1).toMap().value("code").toString(), "rollback_failed");
        QVERIFY(!controller.values().contains("panelHeight"));
        QVERIFY(controller.readErrors().contains("panelHeight"));
        QCOMPARE(fake->evalCount(), 1);
    }

    void applyRaceBeforeEval() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.beforeEval = [&] { fake.state["panelHeight"] = qlonglong(317); };
        const auto result = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 317);
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
        QCOMPARE(result.code, "conflict");
        QCOMPARE(fake.evalCount(), 1);
        QVERIFY(!engine.canUndo());
    }

    void rollbackRaceAfterVerification() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.rejectWrites.insert("panelOpacity");
        fake.beforeEval = [&] {
            if (fake.evalCount() == 2)
                fake.state["panelHeight"] = qlonglong(311);
        };
        const auto result = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 311);
        QCOMPARE(result.code, "external_change");
        QCOMPARE(result.values.value("panelHeight").toLongLong(), 311);
        QVERIFY(!engine.canUndo());
    }

    void rollbackReadFailureRequiresRefresh() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.rejectWrites.insert("panelOpacity");
        fake.beforeEval = [&] {
            if (fake.evalCount() == 2)
                fake.malformedKeys.insert("panelHeight");
        };
        const auto result = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QCOMPARE(result.code, "rollback_failed");
        QVERIFY(!result.values.contains("panelHeight"));
        fake.malformedKeys.clear();
        QCOMPARE(engine.apply({{"panelHeight", 350}}, baselineOf(fake)).code, "refresh_required");
        QCOMPARE(fake.evalCount(), 2);
        QVERIFY(engine.refresh().ok);
        QVERIFY(engine.apply({{"panelHeight", 350}}, baselineOf(fake)).ok);
    }

    void lateWriteAfterTimeout() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.evalTimeout = true;
        const auto result = engine.apply({{"panelHeight", 320}}, baselineOf(fake));
        QVERIFY(!result.ok);
        QCOMPARE(result.code, "write_uncertain");
        QVERIFY(!result.values.contains("panelHeight"));
        fake.evalTimeout = false;
        fake.state["panelHeight"] = qlonglong(320); // server completes after the client exits
        QCOMPARE(engine.apply({{"panelHeight", 340}}, baselineOf(fake)).code, "refresh_required");
        QCOMPARE(engine.refresh().values.value("panelHeight").toLongLong(), 320);
        QVERIFY(!engine.canUndo());
        QCOMPARE(fake.evalCount(), 1);
    }

    void laterTimeoutKeepsConfirmedOriginal_data() {
        QTest::addColumn<QString>("arrival");
        QTest::newRow("never") << "never";
        QTest::newRow("before refresh") << "before";
        QTest::newRow("after refresh") << "after";
    }

    void laterTimeoutKeepsConfirmedOriginal() {
        QFETCH(QString, arrival);
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        const QVariantMap edits{{"panelHeight", 340}, {"panelOpacity", 0.3}};
        const auto        land = [&] {
            fake.state["panelHeight"]  = qlonglong(340);
            fake.state["panelOpacity"] = static_cast<double>(0.3f);
        };
        QVERIFY(engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake)).ok);
        fake.evalTimeout = true;
        QCOMPARE(engine.apply(edits, baselineOf(fake)).code, "write_uncertain");
        fake.evalTimeout = false;
        if (arrival == "before")
            land();

        // Suspended until the user refreshes: no undo is offered or sent.
        QVERIFY(!engine.canUndo());
        QCOMPARE(engine.undo().code, "refresh_required");
        QCOMPARE(fake.evalCount(), 2);

        QVERIFY(engine.refresh().ok);
        if (arrival == "after")
            land();
        QCOMPARE(engine.journalKeys(), QStringList({"panelHeight", "panelOpacity"}));
        const auto result = engine.undo();
        QVERIFY2(result.ok, qPrintable(result.code));
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 250);
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
        QVERIFY(!engine.canUndo());
    }

    void suspendedOriginalNeverOverwritesExternalChange() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}}, baselineOf(fake)).ok);
        fake.evalTimeout = true;
        QCOMPARE(engine.apply({{"panelHeight", 340}}, baselineOf(fake)).code, "write_uncertain");
        fake.evalTimeout          = false;
        fake.state["panelHeight"] = qlonglong(330);
        QCOMPARE(engine.refresh().journalDropped, QStringList{"panelHeight"});
        QVERIFY(!engine.canUndo());
        QCOMPARE(engine.undo().code, "nothing_to_undo");
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 330);
    }

    void undoTimeoutCanBeRetriedAfterRefresh_data() {
        QTest::addColumn<bool>("completed");
        QTest::newRow("lost") << false;
        QTest::newRow("completed late") << true;
    }

    void undoTimeoutCanBeRetriedAfterRefresh() {
        QFETCH(bool, completed);
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}}, baselineOf(fake)).ok);
        fake.evalTimeout = true;
        QCOMPARE(engine.undo().code, "write_uncertain");
        fake.evalTimeout = false;
        if (completed)
            fake.state["panelHeight"] = qlonglong(250);
        QVERIFY(engine.refresh().ok);
        QCOMPARE(engine.canUndo(), !completed);
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 250);
        QCOMPARE(fake.evalCount(), completed ? 2 : 3);
    }

    void unreadLaterWriteKeepsConfirmedOriginal() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}}, baselineOf(fake)).ok);
        fake.beforeEval = [&] { fake.malformedKeys.insert("panelHeight"); };
        QCOMPARE(engine.apply({{"panelHeight", 340}}, baselineOf(fake)).code, "rollback_failed");
        fake.beforeEval = {};
        QCOMPARE(engine.refresh().code, "partial_read");
        QVERIFY(!engine.canUndo()); // still unreadable
        fake.malformedKeys.clear();
        QVERIFY(engine.refresh().ok);
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 250);
    }

    void unreadRejectedValueIsNotClaimed() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}}, baselineOf(fake)).ok);
        fake.rejectWrites.insert("panelHeight");
        fake.beforeEval = [&] { fake.malformedKeys.insert("panelHeight"); };
        QVERIFY(!engine.apply({{"panelHeight", 340}}, baselineOf(fake)).ok);
        fake.beforeEval = {};
        fake.malformedKeys.clear();
        fake.state["panelHeight"] = qlonglong(340); // necessarily another client
        QCOMPARE(engine.refresh().journalDropped, QStringList{"panelHeight"});
        QVERIFY(!engine.canUndo());
    }

    void partialUndoWithUnreadRollback() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake)).ok);
        fake.rejectWrites.insert("panelOpacity");
        fake.beforeEval = [&] {
            if (fake.evalCount() == 3)
                fake.malformedKeys.insert("panelHeight");
        };
        const auto result = engine.undo();
        QCOMPARE(result.code, "rollback_failed");
        QVERIFY(!result.values.contains("panelHeight"));
        QCOMPARE(engine.journalKeys(), QStringList{"panelOpacity"});
        fake.rejectWrites.clear();
        fake.malformedKeys.clear();
        fake.state["panelHeight"] = qlonglong(330);
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 330);
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
    }

    void undoRaceBeforeEval() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}}, baselineOf(fake)).ok);
        fake.beforeEval = [&] { fake.state["panelHeight"] = qlonglong(315); };
        QCOMPARE(engine.undo().code, "external_change");
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 315);
        QVERIFY(!engine.canUndo());
    }

    void rollbackTimeoutCannotClaimSuccess() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.rejectWrites.insert("panelOpacity");
        fake.beforeEval = [&] { fake.evalTimeout = fake.evalCount() == 2; };
        const auto result = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QCOMPARE(result.code, "write_uncertain");
        QVERIFY(!result.values.contains("panelHeight"));
        QVERIFY(!engine.canUndo());
    }

    void smallExternalFloatChangeBlocksUndo() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"autoScrollSpeed", 1500.0}}, baselineOf(fake)).ok);
        fake.state["autoScrollSpeed"] = 1500.000488;
        QCOMPARE(engine.undo().code, "external_change");
        QCOMPARE(fake.evalCount(), 1);
    }

    void rejectedKeyCannotBelongToThisWrite() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.rejectWrites.insert("panelHeight");
        fake.afterEval = [&] {
            if (fake.evalCount() == 1)
                fake.state["panelHeight"] = qlonglong(320);
        };
        const auto result = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QCOMPARE(fake.evalCount(), 2);
        QVERIFY(!fake.evals.last().contains("panelHeight"));
        QCOMPARE(result.code, "external_change");
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 320);
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
        QVERIFY(!engine.canUndo());
    }

    void matchingThirdPartyWriteIsNotOurs() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        fake.beforeEval = [&] { fake.state["panelHeight"] = qlonglong(320); };
        QCOMPARE(engine.apply({{"panelHeight", 320}}, baselineOf(fake)).code, "conflict");
        QCOMPARE(fake.evalCount(), 1);
        QVERIFY(!engine.canUndo());
    }

    void partialUndoOnlyKeepsUnrestoredKeys() {
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake)).ok);
        fake.rejectWrites.insert("panelOpacity");
        fake.failEvalsFrom = 2;
        QCOMPARE(engine.undo().code, "rollback_failed");
        QCOMPARE(engine.journalKeys(), QStringList{"panelOpacity"});
        QCOMPARE(fake.state["panelHeight"].toLongLong(), 250);
        fake.rejectWrites.clear();
        fake.failEvalsFrom = -1;
        QVERIFY(engine.undo().ok);
        QVERIFY(!fake.evals.last().contains("panelHeight"));
        QVERIFY(!engine.canUndo());
    }

    void writableOptionRoundTrip_data() {
        QTest::addColumn<QString>("key");
        int count = 0;
        for (const auto& def : schema.entries()) {
            if (!def.sessionWritable())
                continue;
            QTest::newRow(qPrintable(def.key)) << def.key;
            ++count;
        }
        QCOMPARE(count, 78);
    }

    void writableOptionRoundTrip() {
        QFETCH(QString, key);
        FakeHyprctl fake(schema);
        SessionEngine engine(schema, fake);
        const auto& def = *schema.find(key);
        const auto baseline = engine.refresh().values;
        for (const auto& boundary : {edgeValue(def, false), edgeValue(def, true)}) {
            if (sameValue(def, baseline.value(key), boundary))
                continue;
            const auto result = engine.apply({{key, boundary}}, baseline);
            QVERIFY2(result.ok, qPrintable(result.code));
            QCOMPARE(result.changed, QStringList{key});
            auto expected = baseline;
            expected[key] = result.values.value(key);
            QCOMPARE(engine.refresh().values, expected);
            QVERIFY(engine.undo().ok);
            QCOMPARE(engine.refresh().values, baseline);
            QVERIFY(!engine.canUndo());
        }
        if (!def.isNumeric())
            return;
        const int writes = fake.evalCount();
        for (const double outside : {def.min - 1, def.max + 1})
            QCOMPARE(engine.apply({{key, outside}}, baseline).code, "out_of_range");
        QCOMPARE(fake.evalCount(), writes);
    }

    // Hand-written text comes back exactly as the user had it.
    void rulesUndoKeepsTheOriginalSpelling() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        const QString original = QStringLiteral(" firefox = own ; café \"x\\\" = here");
        fake.state["workspaceAppRules"] = original;
        const auto baseline = engine.refresh().values;
        QVERIFY(engine.apply({{"workspaceAppRules", "mpv = here"}}, baseline).ok);
        QCOMPARE(fake.state["workspaceAppRules"].toString(), "mpv=here");
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["workspaceAppRules"].toString(), original);
        QCOMPARE(engine.apply({{"workspaceAppRules", "mpv=sideways"}}, baseline).code, "invalid_rules");
    }

    void openAppsAreListedOnce() {
        auto  owned = std::make_unique<FakeHyprctl>(schema);
        auto* fake  = owned.get();
        fake->clients = R"([{"class":"x","initialClass":"Firefox","title":"Página"},{"class":"firefox","initialClass":"firefox","title":"b"},
                            {"class":"Spotify","initialClass":"","title":"c"},{"class":"","initialClass":"","title":"d"}])";
        SessionController controller(schema, std::move(owned));
        QVERIFY(controller.readApps());
        QSignalSpy done(&controller, &SessionController::finished);
        QVERIFY(done.wait(5000));
        QCOMPARE(controller.openApps(), (QVariantList{QVariantMap{{"app", "Firefox"}, {"title", "Página"}}, QVariantMap{{"app", "Spotify"}, {"title", "c"}}}));
        QVERIFY(fake->evals.isEmpty());
        QVERIFY(!controller.loaded()); // says nothing about settings
    }

    void ruleTextRoundTrips() {
        SessionController controller(schema, std::make_unique<FakeHyprctl>(schema));
        const QVariantList rules{QVariantMap{{"app", "a;b=c"}, {"placement", "own"}, {"group", ""}}, QVariantMap{{"app", "d"}, {"placement", "group"}, {"group", "Conversa é"}}};
        const auto         back = controller.appRules(controller.appRulesText(rules));
        QCOMPARE(back.value("rules").toList(), rules);
        QVERIFY(back.value("clean").toBool());
        QVERIFY(!controller.appRules("a=own;b=?").value("clean").toBool());
    }

    void applyNoOp() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        auto          r = engine.apply({{"panelHeight", 250}}, baselineOf(fake));
        QVERIFY(r.ok);
        QCOMPARE(r.code, "nothing_to_apply");
        QCOMPARE(fake.evalCount(), 0);
        r = engine.apply({}, baselineOf(fake));
        QCOMPARE(r.code, "nothing_to_apply");
        QVERIFY(!engine.canUndo());
    }

    void applyPartialFailureRollsBackEverything() {
        FakeHyprctl fake(schema);
        fake.rejectWrites = {"panelOpacity"};
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}, {"windowRounding", 10}}, baselineOf(fake));
        QVERIFY(!r.ok);
        QCOMPARE(r.code, "reverted");
        QCOMPARE(r.key, "panelOpacity");
        QVERIFY(r.detail.contains("simulated rejection"));
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(250)));
        QCOMPARE(fake.state["windowRounding"], QVariant(qlonglong(6)));
        QCOMPARE(fake.evalCount(), 2);
        QVERIFY(!engine.canUndo());
        verifyCommandShapes(fake);
    }

    void applySilentlyIgnoredWriteIsCaughtByReadback() {
        FakeHyprctl fake(schema);
        fake.ignoreWrites = {"panelHeight"};
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QCOMPARE(r.code, "reverted");
        QCOMPARE(r.errors.value("panelHeight").toString(), "verify_failed");
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
    }

    void applyEvalTimeoutIsUncertain() {
        FakeHyprctl fake(schema);
        fake.evalTimeout = true;
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 320}}, baselineOf(fake));
        QCOMPARE(r.code, "write_uncertain");
        QCOMPARE(r.errors.value("panelHeight").toString(), "write_uncertain");
        QVERIFY(!engine.canUndo());
    }

    void applyRollbackFailureIsReportedAndUndoable() {
        FakeHyprctl fake(schema);
        fake.rejectWrites  = {"panelOpacity"};
        fake.failEvalsFrom = 1; // the rollback eval fails
        SessionEngine engine(schema, fake);
        const auto    r = engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.5}}, baselineOf(fake));
        QVERIFY(!r.ok);
        QCOMPARE(r.code, "rollback_failed");
        QCOMPARE(r.errors.value("panelHeight").toString(), "rollback_failed");
        QCOMPARE(r.values.value("panelHeight"), QVariant(qlonglong(320)));
        QVERIFY(r.changed.contains("panelHeight"));
        QVERIFY(engine.canUndo()); // the stuck change can still be undone later
        fake.failEvalsFrom = -1;
        fake.rejectWrites.clear();
        const auto u = engine.undo();
        QVERIFY2(u.ok, qPrintable(u.code));
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(250)));
    }

    // ---- undo ----------------------------------------------------------------------

    void undoRestoresOriginalsOutsideEditorRange() {
        FakeHyprctl fake(schema);
        fake.state["workspaceLabelFontSize"] = qlonglong(60); // plugin clamps, engine accepts
        fake.state["panelOpacity"]           = 0.123457;
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"workspaceLabelFontSize", 20}, {"panelOpacity", 0.5}}, baselineOf(fake)).ok);
        const auto r = engine.undo();
        QVERIFY2(r.ok, qPrintable(r.code));
        QCOMPARE(r.code, "undone");
        QCOMPARE(fake.state["workspaceLabelFontSize"], QVariant(qlonglong(60)));
        QCOMPARE(fake.state["panelOpacity"].toDouble(), static_cast<double>(0.123457f));
        QVERIFY(!engine.canUndo());
    }

    void repeatedApplyKeepsFirstOriginal() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}}, baselineOf(fake)).ok);
        QVERIFY(engine.apply({{"panelHeight", 350}, {"panelOpacity", 0.7}}, baselineOf(fake)).ok);
        QVERIFY(engine.apply({{"panelHeight", 400}}, baselineOf(fake)).ok);
        QCOMPARE(engine.journalKeys(), QStringList({"panelHeight", "panelOpacity"}));
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(250)));
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
        QCOMPARE(engine.undo().code, "nothing_to_undo");
        // and again, a second full cycle
        QVERIFY(engine.apply({{"panelHeight", 280}}, baselineOf(fake)).ok);
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(250)));
    }

    void applyingTheOriginalClearsJournalEntry() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}}, baselineOf(fake)).ok);
        QVERIFY(engine.apply({{"panelHeight", 250}}, baselineOf(fake)).ok);
        QVERIFY(!engine.canUndo());
    }

    void undoAfterConfigReloadDoesNothing() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}}, baselineOf(fake)).ok);
        fake.state["panelHeight"] = qlonglong(250); // hyprctl reload restored the config value
        const int  evalsBefore    = fake.evalCount();
        const auto r              = engine.undo();
        QVERIFY(r.ok);
        QCOMPARE(fake.evalCount(), evalsBefore);
        QVERIFY(!engine.canUndo());
    }

    void undoNeverOverwritesExternalChanges() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}, {"panelOpacity", 0.5}}, baselineOf(fake)).ok);
        fake.state["panelHeight"] = qlonglong(410); // someone else changed it
        const int  evalsBefore    = fake.evalCount();
        const auto r              = engine.undo();
        QVERIFY(!r.ok);
        QCOMPARE(r.code, "external_change");
        QCOMPARE(r.errors.value("panelHeight").toString(), "external_change");
        QCOMPARE(fake.evalCount(), evalsBefore);
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(410)));
        // The untouched key is still undoable.
        QCOMPARE(engine.journalKeys(), QStringList({"panelOpacity"}));
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelOpacity"].toDouble(), 1.0);
    }

    void failedUndoKeepsSessionState() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}, {"panelOpacity", 0.5}}, baselineOf(fake)).ok);
        fake.rejectWrites = {"panelOpacity"};
        const auto r      = engine.undo();
        QCOMPARE(r.code, "reverted");
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(300))); // restored to applied state
        QVERIFY(engine.canUndo());
        fake.rejectWrites.clear();
        QVERIFY(engine.undo().ok);
        QCOMPARE(fake.state["panelHeight"], QVariant(qlonglong(250)));
    }

    void refreshDropsStaleJournal() {
        FakeHyprctl   fake(schema);
        SessionEngine engine(schema, fake);
        QVERIFY(engine.apply({{"panelHeight", 300}}, baselineOf(fake)).ok);
        fake.state["panelHeight"] = qlonglong(250);
        const auto r              = engine.refresh();
        QCOMPARE(r.journalDropped, QStringList({"panelHeight"}));
        QVERIFY(!engine.canUndo());
    }

    // ---- controller ----------------------------------------------------------------

    void controllerRunsAsyncAndUpdatesBaseline() {
        auto              fakeOwner = std::make_unique<FakeHyprctl>(schema);
        auto*             fake      = fakeOwner.get();
        SessionController controller(schema, std::move(fakeOwner));
        QSignalSpy        finished(&controller, &SessionController::finished);

        QVERIFY(!controller.loaded());
        QVERIFY(controller.refresh());
        QVERIFY(!controller.refresh()); // busy guard
        QVERIFY(finished.wait(5000));
        QVERIFY(controller.loaded());
        QCOMPARE(controller.values().size(), 108);

        QVERIFY(controller.apply({{"panelHeight", 333}}));
        QVERIFY(controller.busy());
        QVERIFY(finished.wait(5000));
        QCOMPARE(finished.last().at(0).toString(), "apply");
        QCOMPARE(finished.last().at(1).toMap().value("code").toString(), "applied");
        QCOMPARE(controller.values().value("panelHeight"), QVariant(qlonglong(333)));
        QVERIFY(controller.canUndo());
        QCOMPARE(fake->state["panelHeight"], QVariant(qlonglong(333)));

        QVERIFY(controller.undo());
        QVERIFY(finished.wait(5000));
        QVERIFY(!controller.canUndo());
        QCOMPARE(controller.values().value("panelHeight"), QVariant(qlonglong(250)));
    }

    void controllerDropsUnreadKeysFromBaseline() {
        auto  fakeOwner      = std::make_unique<FakeHyprctl>(schema);
        fakeOwner->malformedKeys = {"panelHeight"};
        SessionController controller(schema, std::move(fakeOwner));
        QSignalSpy        finished(&controller, &SessionController::finished);
        controller.refresh();
        QVERIFY(finished.wait(5000));
        QVERIFY(!controller.values().contains("panelHeight"));
        QCOMPARE(controller.readErrors().value("panelHeight").toString(), "malformed_response");
    }

    void controllerValidation() {
        SessionController controller(schema, std::make_unique<FakeHyprctl>(schema));
        QVERIFY(controller.validate("panelOpacity", 0.5).value("ok").toBool());
        QCOMPARE(controller.validate("panelOpacity", 5.0).value("code").toString(), "out_of_range");
        QCOMPARE(controller.validate("panelColor", 1).value("code").toString(), "not_writable");
        QCOMPARE(controller.validate("nope", 1).value("code").toString(), "unknown_key");
        QVERIFY(controller.same("panelOpacity", 0.95, 0.950000));
    }
};

QTEST_GUILESS_MAIN(EngineTest)
#include "tst_engine.moc"
