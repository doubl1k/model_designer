#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <QtQuickControls2/QQuickStyle>

#include "ConfigManager.h"
#include "LanguageManager.h"

int main(int argc, char* argv[]) {
    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(format);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("3D Constructor"));
    app.setOrganizationName(QStringLiteral("VE"));
    app.setApplicationVersion(QStringLiteral(VE_VERSION));

    ConfigManager* config = ConfigManager::instance();
    if (!config->initialize(app.arguments())) return config->exitCode();

    LanguageManager::instance()->loadInitialLanguage();
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("VE", "Main");

    return app.exec();
}
