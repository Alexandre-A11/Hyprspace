// QML behavior tests: real Horizon QML module + real SessionController over a fake
// hyprctl. No live IPC.

#include "FakeConfig.hpp"
#include "SessionController.hpp"

#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QtQuickTest>
#include <QSettings>
#include <QTemporaryDir>

Q_IMPORT_QML_PLUGIN(HorizonPlugin)

class Setup : public QObject {
    Q_OBJECT

    QTemporaryDir preferences;
    std::unique_ptr<Horizon::SessionController> controller;
    // Previous controllers stay alive: earlier test objects may still reference them.
    std::vector<std::unique_ptr<Horizon::SessionController>> retired;
    FakeHyprctl*                                fake = nullptr;
    std::unique_ptr<FakeConfig>                 config;

  public:
    // Exposed to tests to inspect and perturb the simulated compositor.
    Q_INVOKABLE QVariant fakeValue(const QString& key) const { return fake->state.value(key); }
    Q_INVOKABLE void     setFakeValue(const QString& key, const QVariant& value) { fake->state.insert(key, value); }
    Q_INVOKABLE void     rejectWrites(const QString& key) { fake->rejectWrites.insert(key); }
    Q_INVOKABLE void     breakReads(const QString& key) { fake->malformedKeys.insert(key); }
    Q_INVOKABLE void     openWindows(const QString& json) { fake->clients = json.toUtf8(); }
    Q_INVOKABLE void     timeoutWrites() { fake->evalTimeout = true; }
    Q_INVOKABLE int      evalCount() const { return fake->evalCount(); }
    // Simulated configuration files, always in a temporary directory.
    Q_INVOKABLE void     integrate() { config->integrate(); }
    Q_INVOKABLE void     reloadConfig() { config->reload(); }
    Q_INVOKABLE void     editManagedFile(const QString& text) { config->write("horizon-studio.lua", text.toUtf8()); }
    Q_INVOKABLE QUrl     writeFile(const QString& name, const QString& text) {
        config->write(name, text.toUtf8());
        return fileUrl(name);
    }
    Q_INVOKABLE QUrl     fileUrl(const QString& name) const { return QUrl::fromLocalFile(config->file(name)); }
    Q_INVOKABLE QString  readFile(const QString& name) const { return QString::fromUtf8(config->read(name)); }
    // Optional visual capture for manual review: HORIZON_SCREENSHOT_DIR=<dir>.
    Q_INVOKABLE QString  screenshotDir() const { return qEnvironmentVariable("HORIZON_SCREENSHOT_DIR"); }
    Q_INVOKABLE void     reset() {
        if (controller) {
            controller->waitForIdle();
            retired.push_back(std::move(controller));
        }
        auto owner = std::make_unique<FakeHyprctl>(Horizon::SettingsSchema::builtin());
        fake       = owner.get();
        controller = std::make_unique<Horizon::SessionController>(Horizon::SettingsSchema::builtin(), std::move(owner));
        config     = std::make_unique<FakeConfig>(Horizon::SettingsSchema::builtin(), *fake);
        controller->enableStorage(config->paths(), 0);
        emit controllerChanged();
    }
    Q_PROPERTY(QObject* controller READ controllerObject NOTIFY controllerChanged)
    QObject* controllerObject() const { return controller.get(); }

  signals:
    void controllerChanged();

  public slots:
    void applicationAvailable() {
        if (!preferences.isValid())
            qFatal("Cannot isolate test preferences");
        QCoreApplication::setOrganizationName("HorizonTests");
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, preferences.path());
        QQuickStyle::setStyle("Basic");
    }
    void qmlEngineAvailable(QQmlEngine* engine) {
        connect(this, &Setup::controllerChanged, engine, [this, engine] {
            engine->rootContext()->setContextProperty("session", controller.get());
        });
        reset();
        engine->rootContext()->setContextProperty("fakeSetup", this);
    }
};

QUICK_TEST_MAIN_WITH_SETUP(horizon_qml, Setup)
#include "tst_qml.moc"
