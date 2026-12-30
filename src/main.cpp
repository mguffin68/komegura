#include "api.h"
#include "hdr.h"
#include "mpris.h"
#include "mpvitem.h"
#include "playback.h"
#include "theme.h"
#include <QDBusConnection>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <clocale>

int main(int argc, char *argv[])
{
    // mpv draws through OpenGL.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    // Set before the app exists: Qt introduces itself to the desktop portal while
    // starting up, and the portal refuses a name that arrives later.
    QGuiApplication::setDesktopFileName(QStringLiteral("komegura"));
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("komegura"));
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Komegura"));
    if (app.arguments().contains(QStringLiteral("--version"))) {
        printf("komegura %s\n", APP_VERSION);
        return 0;
    }
    // mpv refuses to run when numbers use a decimal comma, and Qt sets the
    // user's locale.
    std::setlocale(LC_NUMERIC, "C");

    // HDR video shows through the window from below.
    if (HdrSurface::available())
        QQuickWindow::setDefaultAlphaBuffer(true);

    Theme theme;
    Api api;
    Playback playback(&api);
    IdleInhibitor inhibitor(&playback);

    QObject mpris;
    new MprisRoot(&mpris);
    new MprisPlayer(&playback, &mpris);
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), &mpris);
    bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.komegura"));

    qmlRegisterType<MpvItem>("Komegura", 1, 0, "MpvItem");
    ImageNetworkFactory network;
    QQmlApplicationEngine engine;
    Api::setEngine(&engine);
    engine.setNetworkAccessManagerFactory(&network);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("api"), &api);
    engine.rootContext()->setContextProperty(QStringLiteral("playback"), &playback);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &playback, &Playback::shutdown);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &api, &Api::shutdown);
    return app.exec();
}
