// Exercise the actual CLI and Lua syntax without access to a compositor.
#include "FakeHyprctl.hpp"
#include "SessionEngine.hpp"
#include "Values.hpp"
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <QtConcurrent/QtConcurrentRun>
#include <QtTest>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

using namespace Horizon;

class TransportTest : public QObject {
    Q_OBJECT
    const SettingsSchema& schema = SettingsSchema::builtin();
    FakeHyprctl server{schema};
    QTemporaryDir runtime;
    QLocalServer listener;
    HyprctlRunner client{TEST_HYPRCTL};
    SessionEngine engine{schema, client, 1000};
    QByteArray delayed;
    bool delayNext = false;
    bool rejectOpacity = false;
    bool rejected = false;
    int writes = 0;
    std::function<void()> beforeEval;

    static TransportTest& self(lua_State* L) {
        return *static_cast<TransportTest*>(lua_touserdata(L, lua_upvalueindex(1)));
    }

    static int getConfig(lua_State* L) {
        auto& test = self(L);
        const QString name = QString::fromUtf8(luaL_checkstring(L, 1));
        const QString prefix = "plugin.overview.";
        const auto key = name.mid(prefix.size());
        const auto* def = test.schema.find(key);
        if (!name.startsWith(prefix) || !def || !def->sessionWritable())
            return 0;
        const auto v = test.server.state.value(key);
        if (def->kind == Kind::Float)
            lua_pushnumber(L, v.toFloat());
        else if (def->kind == Kind::String)
            lua_pushstring(L, v.toString().toUtf8().constData());
        else
            lua_pushinteger(L, v.toLongLong());
        return 1;
    }

    static int configure(lua_State* L) {
        auto& test = self(L);
        ++test.writes;
        lua_getfield(L, 1, "plugin");
        lua_getfield(L, -1, "overview");
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            const auto key = QString::fromUtf8(lua_tostring(L, -2));
            if (test.rejectOpacity && key == "panelOpacity")
                test.rejected = true;
            else if (lua_type(L, -1) == LUA_TSTRING)
                test.server.state[key] = QString::fromUtf8(lua_tostring(L, -1));
            else if (lua_isinteger(L, -1))
                test.server.state[key] = qlonglong(lua_tointeger(L, -1));
            else
                test.server.state[key] = double(float(lua_tonumber(L, -1)));
            lua_pop(L, 1);
        }
        return 0;
    }

    QByteArray evaluate(const QByteArray& code) {
        lua_State* L = luaL_newstate();
        luaL_openlibs(L);
        lua_newtable(L);
        lua_pushlightuserdata(L, this);
        lua_pushcclosure(L, getConfig, 1);
        lua_setfield(L, -2, "get_config");
        lua_pushlightuserdata(L, this);
        lua_pushcclosure(L, configure, 1);
        lua_setfield(L, -2, "config");
        lua_setglobal(L, "hl");
        rejected = false;
        QByteArray reply = "ok";
        if (luaL_dostring(L, code.constData()) != LUA_OK)
            reply = QByteArray("error: ") + lua_tostring(L, -1);
        else if (rejected)
            reply = "error: test: error setting 'plugin.overview.panelOpacity': rejected";
        lua_close(L);
        return reply;
    }

    void respond(QLocalSocket* peer) {
        const auto input = peer->readAll();
        QByteArray out;
        if (input.startsWith("[[BATCH]]")) {
            out = server.run({"--batch", QString::fromUtf8(input.mid(9))}, 0).stdOut;
        } else if (input.startsWith("/eval ")) {
            if (delayNext) {
                delayed = input.mid(6);
                delayNext = false;
                return; // let QProcess time out before running this request
            }
            if (beforeEval)
                beforeEval();
            out = evaluate(input.mid(6));
        } else {
            QFAIL("Unexpected command on isolated socket");
        }
        peer->write(out);
        peer->disconnectFromServer();
    }

    OpResult run(std::function<OpResult()> job) {
        QFutureWatcher<OpResult> watcher;
        QEventLoop loop;
        connect(&watcher, &QFutureWatcherBase::finished, &loop, &QEventLoop::quit);
        watcher.setFuture(QtConcurrent::run(std::move(job)));
        loop.exec();
        return watcher.result();
    }

  private slots:
    void initTestCase() {
        QVERIFY(runtime.isValid());
        const QString socketDir = runtime.path() + "/hypr/studio_test";
        QVERIFY(QDir().mkpath(socketDir));
        QVERIFY(qputenv("XDG_RUNTIME_DIR", runtime.path().toUtf8()));
        QVERIFY(qputenv("HYPRLAND_INSTANCE_SIGNATURE", "studio_test"));
        QVERIFY2(listener.listen(socketDir + "/.socket.sock"), qPrintable(listener.errorString()));
        connect(&listener, &QLocalServer::newConnection, this, [this] {
            auto* peer = listener.nextPendingConnection();
            connect(peer, &QLocalSocket::disconnected, peer, &QObject::deleteLater);
            connect(peer, &QLocalSocket::readyRead, this, [this, peer] { respond(peer); });
        });
    }

    void init() {
        server.state = FakeHyprctl(schema).state;
        writes = 0;
        beforeEval = {};
        rejectOpacity = false;
    }

    void roundTripAndConflict() {
        auto baseline = run([&] { return engine.refresh(); });
        QCOMPARE(baseline.values.size(), 108);
        auto applied = run([&] { return engine.apply({{"panelHeight", 311}, {"panelOpacity", 0.91}}, baseline.values); });
        QVERIFY2(applied.ok, qPrintable(applied.detail + applied.code));
        QCOMPARE(server.state["panelHeight"].toInt(), 311);
        QVERIFY(run([&] { return engine.undo(); }).ok);
        QCOMPARE(server.state["panelHeight"].toInt(), 250);
        beforeEval = [&] { server.state["panelHeight"] = qlonglong(315); };
        const auto conflict = run([&] { return engine.apply({{"panelHeight", 330}, {"panelOpacity", 0.4}}, baseline.values); });
        beforeEval = {};
        QCOMPARE(conflict.code, "conflict");
        QCOMPARE(writes, 2);
        QCOMPARE(server.state["panelOpacity"].toDouble(), 1.0);
        QCOMPARE(server.state["panelHeight"].toInt(), 315);
    }

    void rollbackConflict() {
        const auto baseline = run([&] { return engine.refresh(); });
        rejectOpacity = true;
        beforeEval = [&] {
            if (writes == 1)
                server.state["panelHeight"] = qlonglong(312);
        };
        const auto result = run([&] { return engine.apply({{"panelHeight", 311}, {"panelOpacity", 0.6}}, baseline.values); });
        QCOMPARE(result.code, "external_change");
        QCOMPARE(server.state["panelHeight"].toInt(), 312);
        QCOMPARE(writes, 1);
        QVERIFY(!engine.canUndo());
    }

    void allWritableOptionsInOneBatch() {
        const auto baseline = run([&] { return engine.refresh(); });
        QVariantMap edits;
        for (const auto& def : schema.entries()) {
            if (!def.sessionWritable())
                continue;
            edits.insert(def.key, edgeValue(def, sameValue(def, baseline.values.value(def.key), edgeValue(def, false))));
        }
        QCOMPARE(edits.size(), 78);
        const auto result = run([&] { return engine.apply(edits, baseline.values); });
        QVERIFY2(result.ok, qPrintable(result.code + result.key + result.detail));
        QCOMPARE(result.changed.size(), 78);
        QVERIFY(run([&] { return engine.undo(); }).ok);
        QCOMPARE(run([&] { return engine.refresh(); }).values, baseline.values);
        QCOMPARE(writes, 2);
    }

    void lateCompletion() {
        const auto baseline = run([&] { return engine.refresh(); });
        delayNext = true;
        const auto result = run([&] { return engine.apply({{"panelHeight", 345}}, baseline.values); });
        QCOMPARE(result.code, "write_uncertain");
        QVERIFY(!delayed.isEmpty());
        QCOMPARE(evaluate(delayed), QByteArray("ok"));
        QCOMPARE(run([&] { return engine.refresh(); }).values.value("panelHeight").toInt(), 345);
        QVERIFY(!engine.canUndo());
    }

    void lateCompletionKeepsConfirmedOriginal() {
        const auto original = run([&] { return engine.refresh(); });
        const auto first = run([&] { return engine.apply({{"panelHeight", 320}, {"panelOpacity", 0.7}}, original.values); });
        QVERIFY2(first.ok, qPrintable(first.code));
        delayNext = true;
        const auto second = run([&] { return engine.apply({{"panelHeight", 345}, {"panelOpacity", 0.3}}, first.values); });
        QCOMPARE(second.code, "write_uncertain");
        QVERIFY(!delayed.isEmpty());
        QCOMPARE(evaluate(delayed), QByteArray("ok"));
        QCOMPARE(run([&] { return engine.refresh(); }).values.value("panelHeight").toInt(), 345);
        const auto undone = run([&] { return engine.undo(); });
        QVERIFY2(undone.ok, qPrintable(undone.code));
        QCOMPARE(run([&] { return engine.refresh(); }).values, original.values);
    }
};

QTEST_GUILESS_MAIN(TransportTest)
#include "tst_transport.moc"
