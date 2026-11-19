#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

/// Main application entry point for the RTP Streaming Server.
int main(int argc, char* argv[]) {
    // Set Windows Fluent WinUI 3 Dark theme for Qt Quick Controls
    qputenv("QT_QUICK_CONTROLS_STYLE", "FluentWinUI3");
    QQuickStyle::setStyle(QStringLiteral("FluentWinUI3"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("RTPStreamerServer"));
    app.setOrganizationName(QStringLiteral("AUT"));

    QQmlApplicationEngine engine;

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection
    );

    engine.loadFromModule("App.Server.Qml", "Main");

    return app.exec();
}
