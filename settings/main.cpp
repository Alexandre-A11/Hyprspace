#include "SessionController.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>

Q_IMPORT_QML_PLUGIN(HorizonPlugin)

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("Hyprspace");
    app.setApplicationName("HorizonStudio");
    app.setDesktopFileName("hyprspace-settings"); // window class, menu entry and icon
    QQuickStyle::setStyle("Basic");

    const bool smokeTest = app.arguments().contains("--smoke-test");

    Horizon::SessionController session(Horizon::SettingsSchema::builtin(), std::make_unique<Horizon::HyprctlRunner>());

    session.enableStorage(Horizon::StoragePaths::standard());

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("session", &session);
    engine.loadFromModule("Horizon", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    if (smokeTest)
        return 0;

    // Live values are read asynchronously; the UI shows them as unread until then.
    session.refresh();
    return app.exec();
}
