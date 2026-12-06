#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

/// Main application entry point for the RTP Streaming Server.
int main(int argc, char* argv[]) {
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("RTPStreamerServer"));
    app.setOrganizationName(QStringLiteral("AUT"));

    QQmlApplicationEngine engine;

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule("App.Server.Qml", "Main");
    return app.exec();
}
