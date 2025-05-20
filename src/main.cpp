#include <fstream>
#include <iostream>

#include "sensors/sensortypes.hpp"
#include "sensors/homeassistant.hpp"
#include "sensors/sensors.hpp"
#include "platform/platform.hpp"
#include "platform/reterminal.hpp"
#include "notify.hpp"
#include "streaming/renderstream.hpp"
#include "camera/cameraitem.hpp"
#include "camera/cameramanager.hpp"
#include "util.hpp"
#include "uiwatchdog.h"
#include "web/web.hpp"
#include "openweather.hpp"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QQmlContext>
#include <QSettings>
#include <QSurfaceFormat>
#include <QThread>
#include <QQuickWindow>

int main(int argc, char *argv[]) {
    qputenv("QT_QPA_PLATFORM", "eglfs");
    qputenv("QT_QPA_EGLFS_HIDECURSOR", "1");
    qputenv("QT_QPA_EGLFS_KMS_ATOMIC", "1");
    qputenv("QT_QPA_EGLFS_ALWAYS_SET_MODE", "1");
    //qputenv("QSG_FIXED_ANIMATION_STEP", "1");

    qputenv("XDG_RUNTIME_DIR", getRuntimeDir().absolutePath().toUtf8());

    /* 
     * Workaround for an apparent OpenGL driver bug on the VC4/V3D used in
     * Raspberry Pi. Without this it is apparently impossible for Qt to read
     * font glyphs back from an OpenGL FBO. Main symptom is text disappearing
     * from the screen
     */
    qputenv("QML_USE_GLYPHCACHE_WORKAROUND", "1");

    /* 
     * Use eglfs config file if one is found, otherwise ignore to
     * suppress warning message from Qt
     */
    if (getRuntimeDir().exists("eglfs.json")) {
        qputenv("QT_QPA_EGLFS_KMS_CONFIG", getRuntimeDir().absoluteFilePath("eglfs.json").toUtf8());
    }

    QSurfaceFormat fmt;
    fmt.setRenderableType(QSurfaceFormat::RenderableType::OpenGLES);
    fmt.setVersion(3, 0);
    fmt.setOption(QSurfaceFormat::DebugContext);
    QSurfaceFormat::setDefaultFormat(fmt);
    
    QGuiApplication app(argc, argv);

    UiWatchdog dog;
    dog.start();
    
    app.setOrganizationName("terrapin");
    app.setApplicationName("terrapin");

    QString settingsPath = "/var/lib";
    QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settingsPath);
    QSettings::setPath(QSettings::defaultFormat(), QSettings::SystemScope, settingsPath);

    Platform::declareQML();
    ReTerminal::declareQML();
    CameraManager::declareQML();
    CameraItem::declareQML();
    RenderStream::declareQML();
    SensorTypes::declareQML();
    Sensors::declareQML();
    Notify::declareQML();
    OpenWeather::declareQML();

    QQmlApplicationEngine engine;

    engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));

    QThread* mainThread = QThread::currentThread();
    mainThread->setObjectName("main_thread");

    
    QThread m_web_thread;
    Web *m_web = new Web();
    m_web_thread.setObjectName(m_web->metaObject()->className());
    m_web->moveToThread(&m_web_thread);
    QObject::connect(&m_web_thread, &QThread::started, m_web, &Web::serve);    
    m_web_thread.start();
    

    return app.exec();
}
