#include <fstream>
#include <iostream>

#include "sensors/sensortypes.hpp"
#include "sensors/homeassistant.hpp"
#include "sensors/sensors.hpp"
#include "platform/platform.hpp"
#include "platform/reterminal.hpp"
#include "streaming/renderstream.hpp"
#include "streaming/youtube_manager.hpp"
#include "streaming/go2rtc_client.hpp"
#include "streaming/maskmanager.hpp"
#include "camera/cameraitem.hpp"
#include "camera/gstcameraitem.hpp"
#include "camera/cameramanager.hpp"
#include "util.hpp"
#include "uiwatchdog.h"
#include "web/overlay_layout.hpp"
#include "web/web.hpp"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QQmlContext>
#include <QSettings>
#include <QSurfaceFormat>
#include <QThread>
#include <QQuickWindow>

#include <gst/gst.h>

int main(int argc, char *argv[]) {
    installDiagnosticLogHandler();
    bool headless = qEnvironmentVariableIntValue("TERRAPIN_HEADLESS") != 0 ||
                    !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
    for (int i = 1; i < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--headless")) {
            headless = true;
        }
    }
    setHeadlessMode(headless);

    if (headless) {
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
            if (!qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
                qputenv("QT_QPA_PLATFORM", "wayland");
            } else if (!qEnvironmentVariableIsEmpty("DISPLAY")) {
                qputenv("QT_QPA_PLATFORM", "xcb");
            } else {
                qputenv("QT_QPA_PLATFORM", "eglfs");
            }
        }
    } else {
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
            qputenv("QT_QPA_PLATFORM", "eglfs");
        }
        qputenv("QT_QPA_EGLFS_HIDECURSOR", "1");
        qputenv("QT_QPA_EGLFS_KMS_ATOMIC", "1");
        qputenv("QT_QPA_EGLFS_ALWAYS_SET_MODE", "1");
    }
    //qputenv("QSG_FIXED_ANIMATION_STEP", "1");

    if (qEnvironmentVariableIsEmpty("XDG_RUNTIME_DIR")) {
        qputenv("XDG_RUNTIME_DIR", getRuntimeDir().absolutePath().toUtf8());
    }

    /*
     * Workaround for an apparent OpenGL driver bug on the VC4/V3D used in
     * Raspberry Pi. Without this it is apparently impossible for Qt to read
     * font glyphs back from an OpenGL FBO. Main symptom is text disappearing
     * from the screen. Only set on Raspberry Pi.
     */
    if (isRaspberryPi()) {
        qputenv("QML_USE_GLYPHCACHE_WORKAROUND", "1");
    }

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
#if defined(_TERRAPIN_GL_DEBUG)
    fmt.setOption(QSurfaceFormat::DebugContext);
#endif
    if (headless) {
        fmt.setSwapInterval(0);
    }
    QSurfaceFormat::setDefaultFormat(fmt);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    gst_init(&argc, &argv);
    GstElement *sink = gst_element_factory_make ("qml6glsink", NULL);
    g_assert(sink);
    gst_object_ref_sink(sink);
    gst_object_unref(sink);

    QGuiApplication app(argc, argv);

    UiWatchdog dog;
    dog.start();
    
    app.setOrganizationName("terrapin");
    app.setApplicationName("terrapin");

    QString settingsPath = qEnvironmentVariable("TERRAPIN_CONFIG_DIR", QStringLiteral("/var/lib"));
    QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settingsPath);
    QSettings::setPath(QSettings::defaultFormat(), QSettings::SystemScope, settingsPath);

    Platform::declareQML();
    ReTerminal::declareQML();
    CameraManager::declareQML();
    CameraItem::declareQML();
    GSTCameraItem::declareQML();

    RenderStream::declareQML();
    Go2RtcClient::declareQML();
    MaskManager::declareQML();
    SensorTypes::declareQML();
    Sensors::declareQML();

    QQmlApplicationEngine engine;
    OverlayLayout overlayLayout;

    int headlessW = qEnvironmentVariableIntValue("TERRAPIN_WIDTH");
    int headlessH = qEnvironmentVariableIntValue("TERRAPIN_HEIGHT");
    engine.rootContext()->setContextProperty(QStringLiteral("headlessMode"), headless);
    engine.rootContext()->setContextProperty(QStringLiteral("headlessStreamWidth"), headlessW);
    engine.rootContext()->setContextProperty(QStringLiteral("headlessStreamHeight"), headlessH);
    engine.rootContext()->setContextProperty(QStringLiteral("overlayLayout"), &overlayLayout);

    engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    QThread* mainThread = QThread::currentThread();
    mainThread->setObjectName("main_thread");
    
    QQuickWindow *rootWindow = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (rootWindow) {
        QObject::connect(rootWindow, &QQuickWindow::afterFrameEnd, rootWindow, []() {
            qInfo() << "First QQuickWindow frame ended (swapBuffers returned)";
        }, static_cast<Qt::ConnectionType>(Qt::DirectConnection | Qt::SingleShotConnection));
    }
    QQuickItem *rootItem = rootWindow ? rootWindow->findChild<QQuickItem*>("rootObject") : nullptr;
    RenderStream *renderStream = rootWindow ? rootWindow->findChild<RenderStream*>("renderStream") : nullptr;

    YouTubeManager youtubeManager(renderStream);
    engine.rootContext()->setContextProperty(QStringLiteral("youtubeManager"), &youtubeManager);
    youtubeManager.start();

    QThread m_web_thread;
    Web *m_web = new Web(rootWindow, rootItem, renderStream, &youtubeManager);
    m_web_thread.setObjectName(m_web->metaObject()->className());
    m_web->moveToThread(&m_web_thread);
    QObject::connect(&m_web_thread, &QThread::started, m_web, &Web::serve);
    m_web_thread.start();

    int ret = app.exec();

    youtubeManager.stop();
    m_web->stop();
    m_web_thread.quit();
    m_web_thread.wait();
    delete m_web;

    return ret;
}
