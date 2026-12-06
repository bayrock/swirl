// Swirl — tracks Entropia Universe hunts from chat.log: loot, cost, return,
// skills and globals, live beside the game.

#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "backend.h"
#include "cli.h"
#include "overlay.h"
#include "theme.h"
#include "translator.h"

static const char *Version = "0.2.0";

int main(int argc, char *argv[]) {
    QStringList arguments;
    for (int i = 0; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);

    // Commands that need no window run without a display, so they work over
    // SSH, in scripts and for agents.
    if (Cli::handles(arguments)) {
        QCoreApplication app(argc, argv);
        app.setApplicationName("swirl");
        app.setApplicationVersion(Version);
        return Cli::run(arguments);
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("swirl");
    app.setOrganizationName("swirl");
    app.setApplicationVersion(Version);

    // Matches the window to swirl.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("swirl");
    app.setWindowIcon(QIcon::fromTheme("swirl"));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;
    Overlay overlay;

    // `swirl open <file>` (or `swirl <file>`) shows a saved log without the game.
    QString file = arguments.value(1) == "open" ? arguments.value(2) : arguments.value(1);
    if (!file.isEmpty() && QFileInfo(file).isFile())
        backend.replayFile(file);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    // Named "hud" because ApplicationWindow already has an "overlay" property.
    engine.rootContext()->setContextProperty("hud", &overlay);
    overlay.attach(&engine);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
