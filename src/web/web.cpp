#include "web.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <future>

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItemGrabResult>
#include <QSettings>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "../httplib.h"
#include "../sensors/sensors.hpp"
#include "../sensors/sensortypes.hpp"
#include "../streaming/go2rtc_client.hpp"
#include "../streaming/maskmanager.hpp"
#include "../streaming/renderstream.hpp"
#include "../streaming/youtube_manager.hpp"

Q_DECLARE_LOGGING_CATEGORY(web)
Q_LOGGING_CATEGORY(web, "web")

namespace {

constexpr const char *kHaMappingKeys[] = {
    "houseTempEntity", "houseHumidityEntity", "thermostatEntity", "uvSwitchEntity",
    "fanEntity", "floorTempEntity", "shellTempEntity", "shellValidEntity",
    "houseBoxEntity", "yardBoxEntity", "thermalPositionEntity", "thermalCameraInUseEntity",
    "yardTempEntity", "yardHumidityEntity",
    "weatherEntity",
    "heaterPowerEntity", "heaterSwitchEntity", "lightPowerEntity", "lightSwitchEntity",
    "temperatureEntity", "humidityEntity", "indoorTemperatureEntity", "indoorHumidityEntity"
};

void sendJson(httplib::Response &res, const QJsonObject &obj, int status = 200) {
    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    res.status = status;
    res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
    res.set_content(bytes.constData(), bytes.size(), "application/json");
}

} // namespace

Web::Web(QQuickWindow *window,
         QQuickItem *rootItem,
         RenderStream *renderStream,
         YouTubeManager *youtubeManager,
         QObject *parent)
    : QObject{parent},
      m_window(window),
      m_rootItem(rootItem),
      m_renderStream(renderStream),
      m_youtubeManager(youtubeManager)
{
    m_startedMs = nowMs();
    m_enforceIngress = !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
    m_headless = m_enforceIngress || qEnvironmentVariableIntValue("TERRAPIN_HEADLESS") != 0;
    const int envPort = qEnvironmentVariableIntValue("TERRAPIN_WEB_PORT");
    m_port = (envPort > 0) ? envPort : (m_enforceIngress ? 8099 : 8080);
    const int envWsPort = qEnvironmentVariableIntValue("TERRAPIN_WS_PORT");
    m_wsPort = (envWsPort > 0) ? envWsPort : 8081;
    if (qEnvironmentVariableIsSet("TERRAPIN_DIAG_PORT")) {
        m_diagPort = std::max(0, qEnvironmentVariableIntValue("TERRAPIN_DIAG_PORT"));
    } else {
        m_diagPort = m_headless ? 8098 : 0;
    }

    if (m_window) {
        m_go2rtc = m_window->findChild<Go2RtcClient *>("go2rtc");
        m_maskManager = m_window->findChild<MaskManager *>("maskManager");
        m_sensors = m_window->findChild<Sensors *>("sensors");
        m_appSettings = m_window->findChild<QObject *>("appSettings");
        m_haSettings = m_window->findChild<QObject *>("homeAssistantSettings");
        m_cameraManager = m_window->findChild<QObject *>("cameraManager");
        m_reTerminal = m_window->findChild<QObject *>("reTerminal");
    }

    m_encodeThread = std::thread(&Web::encodeLoop, this);
    startCaptureLoop();
}

Web::~Web() {
    stop();
}

int64_t Web::nowMs() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Web::startCaptureLoop() {
    if (!m_window) {
        return;
    }

    QMetaObject::invokeMethod(m_window, [this]() {
        if (!m_window || !m_running.load()) {
            return;
        }
        QTimer *timer = new QTimer(m_window);
        m_captureTimer = timer;
        timer->setSingleShot(false);
        timer->setInterval(900);
        QObject::connect(timer, &QTimer::timeout, m_window, [this]() {
            if (!m_running.load()) {
                return;
            }
            checkBreakingNewsExpiry();
            if (nowMs() - m_lastViewerMs.load() <= 5000) {
                refreshStateCache();
                requestGrab();
            }
        });
        timer->start();

        m_overlays.load(m_appSettings);
        applyBreakingNewsToQml();
        applyChannelOverlaysToQml();
        refreshStateCache();

        m_diagnostics.startHaPublisher(m_window, [this](int lines) {
            return buildDiagnosticsJson(lines);
        });
    }, Qt::QueuedConnection);
}

void Web::applyBreakingNewsToQml() {
    if (!m_window) {
        return;
    }
    QMetaObject::invokeMethod(m_window, "applyBreakingNews", Qt::DirectConnection,
                              Q_ARG(QVariant, QVariant::fromValue(m_overlays.breakingNewsQmlMap())));
}

void Web::applyChannelOverlaysToQml() {
    if (!m_window) {
        return;
    }
    QMetaObject::invokeMethod(m_window, "applyChannelOverlays", Qt::DirectConnection,
                              Q_ARG(QVariant, QVariant::fromValue(m_overlays.channelOverlaysQmlMap())));
}

void Web::checkBreakingNewsExpiry() {
    if (m_overlays.checkBreakingNewsExpiry()) {
        applyBreakingNewsToQml();
        refreshStateCache();
        requestGrab();
    }
}

void Web::currentPipOccupancy(const QString &camKey, bool &pipOnOut, QString &pipCornerOut) const {
    pipOnOut = false;
    pipCornerOut.clear();
    if (!m_go2rtc || camKey.trimmed().isEmpty()) {
        return;
    }
    const QVariantMap pip = m_go2rtc->pipConfigFor(camKey.trimmed());
    pipOnOut = pip.value("enabled").toBool() && !pip.value("sourceStream").toString().trimmed().isEmpty();
    pipCornerOut = pip.value("corner").toString().trimmed();
}

void Web::refreshStateCache() {
    if (!m_window || !m_running.load()) {
        return;
    }

    const int activeIdx = m_window->property("activeCameraIndex").toInt();
    const QVariantList cams = m_window->property("activeCameras").toList();

    QJsonArray arr;
    for (const QVariant &v : cams) {
        const QVariantMap m = v.toMap();
        QJsonObject o;
        const QString name = m.value("name").toString();
        o.insert("index", m.value("index").toInt());
        o.insert("name", name);
        o.insert("streamName", m.value("streamName").toString());
        o.insert("title", m.value("title").toString());
        o.insert("detail", m.value("detail").toString());
        o.insert("kind", m.value("kind").toString());
        if (m_maskManager && !name.isEmpty()) {
            o.insert("maskEnabled", m_maskManager->isEnabled(name));
            o.insert("maskSummary", m_maskManager->summary(name));
        }
        if (m_go2rtc && !name.isEmpty()) {
            const QVariantMap pip = m_go2rtc->pipConfigFor(name);
            const bool pipOn = pip.value("enabled").toBool() && !pip.value("sourceStream").toString().isEmpty();
            o.insert("pipEnabled", pipOn);
            o.insert("pipSummary", pip.value("summary").toString());
            o.insert("pipSource", pip.value("sourceStream").toString());
            o.insert("pipCorner", pip.value("corner").toString());
            o.insert("pipSizePercent", pip.value("sizePercent").toInt());
            o.insert("pipLabel", pip.value("label").toString());
        }
        arr.append(o);
    }

    QJsonObject root;
    root.insert("activeIndex", activeIdx);
    root.insert("cameras", arr);
    root.insert("wsPort", m_wsPort);
    root.insert("headless", m_headless);
    root.insert("screenSeq", static_cast<qint64>(m_screenSeq.load()));
    const int64_t updatedMs = m_screenUpdatedMs.load();
    root.insert("screenAgeMs", updatedMs > 0 ? static_cast<qint64>(std::max<int64_t>(0, nowMs() - updatedMs)) : -1);
    if (m_sensors) {
        const int connState = m_sensors->property("connectionState").toInt();
        root.insert("haConnected", connState == static_cast<int>(SensorTypes::Connection::Connected));
    }
    if (m_renderStream) {
        root.insert("rtmpEnabled", m_renderStream->rtmpEnabled());
        root.insert("rtmpStatus", m_renderStream->rtmpStatus());
        root.insert("rtmpSending", m_renderStream->rtmpSendingActive());
        root.insert("encoderBackend", m_renderStream->encoderBackend());
        root.insert("outputWidth", m_renderStream->outputWidth());
        root.insert("outputHeight", m_renderStream->outputHeight());
        root.insert("outputFramerate", m_renderStream->outputFramerate());
        root.insert("bitrateKbps", m_renderStream->rtmpBitrateKbps());
        root.insert("renderFps", m_renderStream->measuredRenderFps());
        root.insert("encodeFps", m_renderStream->measuredEncodeFps());
        root.insert("maxFrameGapMs", static_cast<qint64>(m_renderStream->measuredMaxFrameGapMs()));
        root.insert("droppedBusyFrames", static_cast<qint64>(m_renderStream->droppedBusyFrames()));
        root.insert("nativeFenceActive", m_renderStream->nativeFenceActive());
    }
    QVariant camFpsVar;
    if (m_window) {
        QMetaObject::invokeMethod(m_window, "getActiveCameraFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, camFpsVar));
    }
    root.insert("cameraFps", camFpsVar.toDouble());
    root.insert("showEnvironmentalOverlay", m_appSettings ? m_appSettings->property("showEnvironmentalOverlay").toBool() : true);
    root.insert("hudCorner", m_appSettings ? OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString()) : QStringLiteral("top-left"));
    root.insert("avoidTortoiseOverlays", m_appSettings ? m_appSettings->property("avoidTortoiseOverlays").toBool() : false);
    root.insert("breakingNews", m_overlays.breakingNewsJson());
    root.insert("channelOverlays", m_overlays.channelOverlaysJson());

    if (m_go2rtc) {
        {
            std::lock_guard<std::mutex> lock(m_rawFrameMutex);
            m_cachedGo2rtcHost = m_go2rtc->host();
            m_cachedGo2rtcApiPort = m_go2rtc->apiPort();
        }
        QJsonArray allArr;
        for (const QVariant &sv : m_go2rtc->allStreamsInfo()) {
            const QVariantMap sm = sv.toMap();
            QJsonObject so;
            so.insert("name", sm.value("name").toString());
            so.insert("title", sm.value("title").toString());
            so.insert("detail", sm.value("detail").toString());
            so.insert("width", sm.value("width").toInt());
            so.insert("height", sm.value("height").toInt());
            allArr.append(so);
        }
        root.insert("allStreams", allArr);
    }

    QJsonObject hud;
    hud.insert("isYard", m_window ? m_window->property("activeCameraIsYard").toBool() : false);
    if (m_appSettings) {
        hud.insert("showEnvironmentalOverlay", m_appSettings->property("showEnvironmentalOverlay").toBool());
        hud.insert("hudCorner", OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString()));
        hud.insert("showHudHeader", m_appSettings->property("showHudHeader").toBool());
        hud.insert("showTimeOverlay", m_appSettings->property("showTimeOverlay").toBool());
        hud.insert("showYardTitleWeather", m_appSettings->property("showYardTitleWeather").toBool());
        hud.insert("showYardForecast", m_appSettings->property("showYardForecast").toBool());
        hud.insert("showTortoiseTag", m_appSettings->property("showTortoiseTag").toBool());
        hud.insert("showTortoiseBox", m_appSettings->property("showTortoiseBox").toBool());
        hud.insert("avoidTortoiseOverlays", m_appSettings->property("avoidTortoiseOverlays").toBool());
    }
    if (m_sensors) {
        hud.insert("houseTemp", m_sensors->property("houseTemp").toDouble());
        hud.insert("hasHouseTemp", m_sensors->property("hasHouseTemp").toBool());
        hud.insert("houseHumidity", m_sensors->property("houseHumidity").toDouble());
        hud.insert("hasHouseHumidity", m_sensors->property("hasHouseHumidity").toBool());
        hud.insert("floorTemp", m_sensors->property("floorTemp").toDouble());
        hud.insert("hasFloorTemp", m_sensors->property("hasFloorTemp").toBool());
        hud.insert("shellTemp", m_sensors->property("shellTemp").toDouble());
        hud.insert("hasShellTemp", m_sensors->property("hasShellTemp").toBool());
        hud.insert("yardTemp", m_sensors->property("yardTemp").toDouble());
        hud.insert("hasYardTemp", m_sensors->property("hasYardTemp").toBool());
        hud.insert("yardHumidity", m_sensors->property("yardHumidity").toDouble());
        hud.insert("hasYardHumidity", m_sensors->property("hasYardHumidity").toBool());
        hud.insert("thermostatAction", m_sensors->property("thermostatAction").toString());
        hud.insert("preset", m_sensors->property("thermostatPreset").toString());
        hud.insert("targetLow", m_sensors->property("targetTempLow").toDouble());
        hud.insert("targetHigh", m_sensors->property("targetTempHigh").toDouble());
        hud.insert("uvOn", m_sensors->property("uvOn").toBool());
        hud.insert("fanOn", m_sensors->property("fanOn").toBool());
        hud.insert("tortoiseInHouse", m_sensors->property("tortoiseInHouse").toBool());
        hud.insert("tortoiseInYard", m_sensors->property("tortoiseInYard").toBool());
        hud.insert("hasHouseBox", m_sensors->property("hasHouseBox").toBool());
        hud.insert("houseBoxCx", m_sensors->property("houseBoxCx").toDouble());
        hud.insert("houseBoxCy", m_sensors->property("houseBoxCy").toDouble());
        hud.insert("houseBoxX1", m_sensors->property("houseBoxX1").toDouble());
        hud.insert("houseBoxY1", m_sensors->property("houseBoxY1").toDouble());
        hud.insert("houseBoxX2", m_sensors->property("houseBoxX2").toDouble());
        hud.insert("houseBoxY2", m_sensors->property("houseBoxY2").toDouble());
        hud.insert("houseBoxCamera", m_sensors->property("houseBoxCamera").toString());
        hud.insert("hasYardBox", m_sensors->property("hasYardBox").toBool());
        hud.insert("yardBoxCx", m_sensors->property("yardBoxCx").toDouble());
        hud.insert("yardBoxCy", m_sensors->property("yardBoxCy").toDouble());
        hud.insert("yardBoxX1", m_sensors->property("yardBoxX1").toDouble());
        hud.insert("yardBoxY1", m_sensors->property("yardBoxY1").toDouble());
        hud.insert("yardBoxX2", m_sensors->property("yardBoxX2").toDouble());
        hud.insert("yardBoxY2", m_sensors->property("yardBoxY2").toDouble());
        hud.insert("yardBoxCamera", m_sensors->property("yardBoxCamera").toString());

        QJsonArray actArr;
        for (const QVariant &av : m_sensors->activityLog()) {
            actArr.append(QJsonObject::fromVariantMap(av.toMap()));
        }
        root.insert("activityLog", actArr);
        root.insert("activityStatus", m_sensors->activityStatus());

        QJsonArray statsArr;
        for (const QVariant &sv : m_sensors->statsSlides()) {
            statsArr.append(QJsonObject::fromVariantMap(sv.toMap()));
        }
        root.insert("statsSlides", statsArr);
    }
    root.insert("hud", hud);

    QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_cachedStateJson = std::move(json);
}

void Web::requestGrab(bool force) {
    if (!m_running.load() || !m_rootItem || !m_window || !m_window->isExposed()) {
        return;
    }

    const int64_t now = nowMs();
    if (!force && (now - m_lastGrabMs.load() < 750)) {
        return;
    }

    if (m_grabInFlight.exchange(true)) {
        return;
    }

    m_lastGrabMs.store(now);

    QSharedPointer<QQuickItemGrabResult> result = m_rootItem->grabToImage(QSize(640, 360));
    if (!result) {
        m_grabInFlight.store(false);
        return;
    }

    QObject::connect(result.data(), &QQuickItemGrabResult::ready, m_window, [this, result]() {
        if (m_running.load()) {
            enqueueImage(result->image());
        }
        m_grabInFlight.store(false);
    }, Qt::SingleShotConnection);
}

void Web::scheduleLiveGrab() {
    requestGrab(true);
    if (m_window && m_running.load()) {
        QTimer::singleShot(360, m_window, [this]() {
            if (m_running.load()) {
                requestGrab(true);
            }
        });
    }
}

void Web::enqueueImage(const QImage &image) {
    if (image.isNull()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_encodeMutex);
        m_pendingImage = image;
        m_hasPendingImage = true;
    }
    m_encodeCv.notify_one();
}

void Web::encodeLoop() {
    while (true) {
        QImage img;
        {
            std::unique_lock<std::mutex> lock(m_encodeMutex);
            m_encodeCv.wait(lock, [this]() {
                return !m_running.load() || m_hasPendingImage;
            });
            if (!m_running.load()) {
                break;
            }
            img = std::move(m_pendingImage);
            m_hasPendingImage = false;
        }

        if (img.isNull()) {
            continue;
        }

        QByteArray jpegBytes;
        QBuffer buffer(&jpegBytes);
        buffer.open(QIODevice::WriteOnly);
        if (img.save(&buffer, "JPG", 70) && !jpegBytes.isEmpty()) {
            bool first = false;
            {
                std::lock_guard<std::mutex> lock(m_jpegMutex);
                first = m_latestJpeg.isEmpty();
                m_latestJpeg = std::move(jpegBytes);
            }
            m_screenSeq.fetch_add(1);
            m_screenUpdatedMs.store(nowMs());
            if (first) {
                qInfo(web) << "First screen.jpg captured" << img.width() << "x" << img.height();
            }
        }
    }
}

void Web::dispatchPointer(const QString &action, double nx, double ny) {
    if (!m_window || !m_rootItem || !m_running.load()) {
        return;
    }

    nx = std::clamp(nx, 0.0, 1.0);
    ny = std::clamp(ny, 0.0, 1.0);

    QMetaObject::invokeMethod(m_window, [this, action, nx, ny]() {
        if (!m_window || !m_rootItem || !m_running.load()) {
            return;
        }

        const QPointF localPos(nx * m_rootItem->width(), ny * m_rootItem->height());
        const QPointF scenePos = m_rootItem->mapToScene(localPos);

        if (action == "press") {
            auto *ev = new QMouseEvent(QEvent::MouseButtonPress, scenePos, scenePos, scenePos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::postEvent(m_window, ev);
        } else if (action == "move") {
            auto *ev = new QMouseEvent(QEvent::MouseMove, scenePos, scenePos, scenePos, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::postEvent(m_window, ev);
        } else if (action == "release") {
            auto *ev = new QMouseEvent(QEvent::MouseButtonRelease, scenePos, scenePos, scenePos, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::postEvent(m_window, ev);
            QTimer::singleShot(150, m_window, [this]() {
                refreshStateCache();
                requestGrab();
            });
        } else if (action == "tap") {
            auto *pressEv = new QMouseEvent(QEvent::MouseButtonPress, scenePos, scenePos, scenePos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            auto *relEv = new QMouseEvent(QEvent::MouseButtonRelease, scenePos, scenePos, scenePos, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::postEvent(m_window, pressEv);
            QCoreApplication::postEvent(m_window, relEv);
            QTimer::singleShot(150, m_window, [this]() {
                refreshStateCache();
                requestGrab();
            });
        }
    }, Qt::QueuedConnection);
}

void Web::selectCamera(int index) {
    if (!m_window || !m_running.load() || index < 0) {
        return;
    }

    QMetaObject::invokeMethod(m_window, [this, index]() {
        if (!m_window || !m_running.load()) {
            return;
        }
        QMetaObject::invokeMethod(m_window, "selectCameraIndex", Qt::DirectConnection, Q_ARG(QVariant, index));
        refreshStateCache();
        QTimer::singleShot(250, m_window, [this]() {
            refreshStateCache();
            requestGrab();
        });
    }, Qt::QueuedConnection);
}

void Web::dispatchKey(const QString &keyName) {
    if (!m_window || !m_running.load()) {
        return;
    }

    int qtKey = 0;
    QString text;
    if (keyName == "A") { qtKey = Qt::Key_A; text = "A"; }
    else if (keyName == "S") { qtKey = Qt::Key_S; text = "S"; }
    else if (keyName == "D") { qtKey = Qt::Key_D; text = "D"; }
    else if (keyName == "F") { qtKey = Qt::Key_F; text = "F"; }
    else { return; }

    QMetaObject::invokeMethod(m_window, [this, qtKey, text]() {
        if (!m_window || !m_running.load()) {
            return;
        }
        QCoreApplication::postEvent(m_window, new QKeyEvent(QEvent::KeyPress, qtKey, Qt::NoModifier, text));
        QCoreApplication::postEvent(m_window, new QKeyEvent(QEvent::KeyRelease, qtKey, Qt::NoModifier, text));
        QTimer::singleShot(250, m_window, [this]() {
            refreshStateCache();
            requestGrab();
        });
    }, Qt::QueuedConnection);
}

void Web::stop() {
    m_running.store(false);

    if (m_server) {
        m_server->stop();
    }
    m_diagnostics.stop();

    if (m_window && m_captureTimer) {
        QPointer<QTimer> t = m_captureTimer;
        QMetaObject::invokeMethod(m_window, [t]() {
            if (t) {
                t->stop();
                t->deleteLater();
            }
        }, Qt::QueuedConnection);
    }

    m_encodeCv.notify_all();
    if (m_encodeThread.joinable()) {
        m_encodeThread.join();
    }
}

bool Web::runOnUiThread(std::function<void()> fn) const {
    if (!m_window || !m_running.load()) {
        return false;
    }
    auto done = std::make_shared<std::promise<void>>();
    std::future<void> fut = done->get_future();
    const bool queued = QMetaObject::invokeMethod(m_window, [fn = std::move(fn), done]() {
        try {
            fn();
        } catch (...) {
        }
        done->set_value();
    }, Qt::QueuedConnection);
    if (!queued) {
        return false;
    }
    return fut.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
}

QJsonObject Web::buildDiagnosticsJson(int maxLogLines) const {
    DiagnosticsService::Sources src;
    src.window = m_window;
    src.renderStream = m_renderStream;
    src.go2rtc = m_go2rtc;
    src.maskManager = m_maskManager;
    src.sensors = m_sensors;
    src.headless = m_headless;
    src.startedMs = m_startedMs;
    src.nowMs = nowMs();
    src.screenSeq = m_screenSeq.load();
    src.screenUpdatedMs = m_screenUpdatedMs.load();
    return DiagnosticsService::buildSnapshot(src, maxLogLines);
}

QByteArray Web::loadResourceBytes(const QString &qrcPath) const {
    QFile f(qrcPath);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    return f.readAll();
}

QJsonObject Web::buildCamerasConfigJson() const {
    QJsonObject out;
    if (m_go2rtc) {
        out.insert("host", m_go2rtc->host());
        out.insert("apiPort", m_go2rtc->apiPort());
        out.insert("rtspPort", m_go2rtc->rtspPort());
        out.insert("online", m_go2rtc->online());
        out.insert("probing", m_go2rtc->probing());
        out.insert("hwDecodeSummary", m_go2rtc->hwDecodeSummary());
        out.insert("minResolutionHeight", m_go2rtc->minResolutionHeight());
        out.insert("decodePolicy", m_go2rtc->decodePolicy());

        QJsonArray groups;
        for (const QVariant &gv : m_go2rtc->cameraGroups()) {
            const QVariantMap gm = gv.toMap();
            QJsonObject gObj = QJsonObject::fromVariantMap(gm);
            const QString gKey = gm.value("groupKey").toString();
            if (m_maskManager && !gKey.isEmpty()) {
                gObj.insert("maskEnabled", m_maskManager->isEnabled(gKey));
                gObj.insert("maskInverted", m_maskManager->isInverted(gKey));
                gObj.insert("maskSummary", m_maskManager->summary(gKey));
            }
            if (!gKey.isEmpty()) {
                gObj.insert("pip", QJsonObject::fromVariantMap(m_go2rtc->pipConfigFor(gKey)));
            }
            groups.append(gObj);
        }
        out.insert("cameraGroups", groups);

        QJsonArray allStreams;
        for (const QVariant &sv : m_go2rtc->allStreamsInfo()) {
            allStreams.append(QJsonObject::fromVariantMap(sv.toMap()));
        }
        out.insert("allStreams", allStreams);
    }

    QJsonArray locals;
    if (m_cameraManager) {
        const QStringList avail = m_cameraManager->property("availableCameras").toStringList();
        for (int i = 0; i < avail.size(); ++i) {
            QJsonObject lo;
            const QString key = QStringLiteral("local_%1").arg(i);
            lo.insert("index", i);
            lo.insert("key", key);
            lo.insert("title", QStringLiteral("Local Camera %1").arg(i));
            lo.insert("description", avail[i]);
            bool en = true;
            if (m_appSettings) {
                en = m_appSettings->property(i == 0 ? "localCamera0Enabled" : "localCamera1Enabled").toBool();
            }
            lo.insert("enabled", en);
            if (m_maskManager) {
                lo.insert("maskEnabled", m_maskManager->isEnabled(key));
                lo.insert("maskSummary", m_maskManager->summary(key));
            }
            if (m_go2rtc) {
                lo.insert("pip", QJsonObject::fromVariantMap(m_go2rtc->pipConfigFor(key)));
            }
            locals.append(lo);
        }
    }
    out.insert("localCameras", locals);
    return out;
}

QJsonObject Web::buildMaskJson(const QString &cameraKey) const {
    QJsonObject out;
    out.insert("cameraKey", cameraKey);
    if (!m_maskManager || cameraKey.isEmpty()) {
        out.insert("enabled", false);
        out.insert("inverted", false);
        out.insert("summary", QStringLiteral("Off"));
        out.insert("zones", QJsonArray{});
        return out;
    }
    out.insert("enabled", m_maskManager->isEnabled(cameraKey));
    out.insert("inverted", m_maskManager->isInverted(cameraKey));
    out.insert("summary", m_maskManager->summary(cameraKey));
    QJsonArray zones;
    for (const QVariant &zv : m_maskManager->zones(cameraKey)) {
        zones.append(QJsonObject::fromVariantMap(zv.toMap()));
    }
    out.insert("zones", zones);
    return out;
}

QJsonObject Web::buildSettingsJson() const {
    QJsonObject root;

    QJsonObject overlays;
    QJsonObject alerts;
    if (m_appSettings) {
        overlays.insert("showTimeOverlay", m_appSettings->property("showTimeOverlay").toBool());
        overlays.insert("showEnvironmentalOverlay", m_appSettings->property("showEnvironmentalOverlay").toBool());
        overlays.insert("hudCorner", OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString()));
        overlays.insert("showHudHeader", m_appSettings->property("showHudHeader").toBool());
        overlays.insert("showYardTitleWeather", m_appSettings->property("showYardTitleWeather").toBool());
        overlays.insert("showYardForecast", m_appSettings->property("showYardForecast").toBool());
        overlays.insert("showTortoiseTag", m_appSettings->property("showTortoiseTag").toBool());
        overlays.insert("showTortoiseBox", m_appSettings->property("showTortoiseBox").toBool());
        overlays.insert("avoidTortoiseOverlays", m_appSettings->property("avoidTortoiseOverlays").toBool());
        overlays.insert("showStatsOverlay", m_appSettings->property("showStatsOverlay").toBool());

        alerts.insert("notificationsEnabled", m_appSettings->property("notificationsEnabled").toBool());
        alerts.insert("buzzerEnabled", m_appSettings->property("buzzerEnabled").toBool());
        alerts.insert("temperatureMin", m_appSettings->property("temperatureMin").toInt());
        alerts.insert("temperatureMax", m_appSettings->property("temperatureMax").toInt());
        alerts.insert("humidityMin", m_appSettings->property("humidityMin").toInt());
        alerts.insert("humidityMax", m_appSettings->property("humidityMax").toInt());
        alerts.insert("heaterPowerMin", m_appSettings->property("heaterPowerMin").toInt());
        alerts.insert("heaterPowerMax", m_appSettings->property("heaterPowerMax").toInt());
        alerts.insert("lightPowerMin", m_appSettings->property("lightPowerMin").toInt());
        alerts.insert("lightPowerMax", m_appSettings->property("lightPowerMax").toInt());
    }
    root.insert("overlays", overlays);
    root.insert("alerts", alerts);

    QJsonObject display;
    display.insert("headless", m_headless);
    if (m_reTerminal) {
        display.insert("backlightLevel", m_reTerminal->property("backlightLevel").toInt());
        display.insert("lux", m_reTerminal->property("lux").toInt());
        display.insert("wifiRSSI", m_reTerminal->property("wifiRSSI").toInt());
    }
    root.insert("display", display);

    QJsonObject ha;
    const bool viaSupervisor = !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
    ha.insert("viaSupervisor", viaSupervisor);
    QSettings qs;
    ha.insert("cameraSelectEntity", qs.value(QStringLiteral("homeassistant/cameraSelectEntity"), QString()).toString());
    ha.insert("url", qs.value(QStringLiteral("homeassistant/url"), QString()).toString());
    ha.insert("hasToken", !qs.value(QStringLiteral("homeassistant/token"), QString()).toString().trimmed().isEmpty());
    if (m_haSettings) {
        ha.insert("enabled", m_haSettings->property("enabled").toBool());
        ha.insert("mdns", m_haSettings->property("mdns").toBool());
        QJsonObject mapping;
        for (const char *k : kHaMappingKeys) {
            mapping.insert(QString::fromLatin1(k), m_haSettings->property(k).toString());
        }
        ha.insert("mapping", mapping);
    }
    if (m_sensors) {
        const int connState = m_sensors->property("connectionState").toInt();
        ha.insert("connected", connState == static_cast<int>(SensorTypes::Connection::Connected));
        QJsonArray ents;
        for (const QString &e : m_sensors->property("homeAssistantEntities").toStringList()) {
            ents.append(e);
        }
        ha.insert("entities", ents);

        QJsonObject tel;
        tel.insert("houseTemp", m_sensors->property("houseTemp").toDouble());
        tel.insert("hasHouseTemp", m_sensors->property("hasHouseTemp").toBool());
        tel.insert("houseHumidity", m_sensors->property("houseHumidity").toDouble());
        tel.insert("hasHouseHumidity", m_sensors->property("hasHouseHumidity").toBool());
        tel.insert("floorTemp", m_sensors->property("floorTemp").toDouble());
        tel.insert("hasFloorTemp", m_sensors->property("hasFloorTemp").toBool());
        tel.insert("shellTemp", m_sensors->property("shellTemp").toDouble());
        tel.insert("hasShellTemp", m_sensors->property("hasShellTemp").toBool());
        tel.insert("shellValid", m_sensors->property("shellValid").toBool());
        tel.insert("hasHouseBox", m_sensors->property("hasHouseBox").toBool());
        tel.insert("houseBoxCx", m_sensors->property("houseBoxCx").toDouble());
        tel.insert("houseBoxCy", m_sensors->property("houseBoxCy").toDouble());
        tel.insert("houseBoxW", m_sensors->property("houseBoxW").toDouble());
        tel.insert("houseBoxH", m_sensors->property("houseBoxH").toDouble());
        tel.insert("houseBoxScore", m_sensors->property("houseBoxScore").toDouble());
        tel.insert("houseBoxCamera", m_sensors->property("houseBoxCamera").toString());
        tel.insert("hasYardBox", m_sensors->property("hasYardBox").toBool());
        tel.insert("yardBoxCx", m_sensors->property("yardBoxCx").toDouble());
        tel.insert("yardBoxCy", m_sensors->property("yardBoxCy").toDouble());
        tel.insert("yardBoxW", m_sensors->property("yardBoxW").toDouble());
        tel.insert("yardBoxH", m_sensors->property("yardBoxH").toDouble());
        tel.insert("yardBoxScore", m_sensors->property("yardBoxScore").toDouble());
        tel.insert("yardBoxCamera", m_sensors->property("yardBoxCamera").toString());
        tel.insert("hasThermalPosition", m_sensors->property("hasThermalPosition").toBool());
        tel.insert("thermalPosX", m_sensors->property("thermalPosX").toDouble());
        tel.insert("thermalPosY", m_sensors->property("thermalPosY").toDouble());
        tel.insert("thermalScore", m_sensors->property("thermalScore").toDouble());
        tel.insert("thermalCameraInUse", m_sensors->property("thermalCameraInUse").toString());
        tel.insert("yardTemp", m_sensors->property("yardTemp").toDouble());
        tel.insert("hasYardTemp", m_sensors->property("hasYardTemp").toBool());
        tel.insert("yardHumidity", m_sensors->property("yardHumidity").toDouble());
        tel.insert("hasYardHumidity", m_sensors->property("hasYardHumidity").toBool());
        tel.insert("thermostatAction", m_sensors->property("thermostatAction").toString());
        tel.insert("thermostatPreset", m_sensors->property("thermostatPreset").toString());
        tel.insert("targetTempLow", m_sensors->property("targetTempLow").toDouble());
        tel.insert("targetTempHigh", m_sensors->property("targetTempHigh").toDouble());
        tel.insert("uvOn", m_sensors->property("uvOn").toBool());
        tel.insert("fanOn", m_sensors->property("fanOn").toBool());
        tel.insert("weatherCondition", m_sensors->property("weatherCondition").toString());
        root.insert("telemetry", tel);
    }
    root.insert("homeassistant", ha);

    if (m_renderStream) {
        QJsonObject rtmp;
        rtmp.insert("enabled", m_renderStream->rtmpEnabled());
        rtmp.insert("url", m_renderStream->rtmpUrl());
        rtmp.insert("has_stream_key", !m_renderStream->rtmpStreamKey().isEmpty());
        rtmp.insert("audio_mode", m_renderStream->rtmpAudioMode());
        rtmp.insert("bitrate_kbps", m_renderStream->rtmpBitrateKbps());
        rtmp.insert("output_width", m_renderStream->outputWidth());
        rtmp.insert("output_height", m_renderStream->outputHeight());
        rtmp.insert("output_framerate", m_renderStream->outputFramerate());
        rtmp.insert("status", m_renderStream->rtmpStatus());
        rtmp.insert("sending", m_renderStream->rtmpSendingActive());
        rtmp.insert("encoder_backend", m_renderStream->encoderBackend());
        root.insert("rtmp", rtmp);
    }

    return root;
}

QString Web::renderHtmlPage(const QString &ingressPath, bool embed) const {
    QFile f(QStringLiteral(":/web/index.html"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QStringLiteral("<html><body>Terrapin web UI resource missing</body></html>");
    }
    QString html = QString::fromUtf8(f.readAll());
    QString cleanPath = ingressPath;
    while (cleanPath.endsWith('/')) {
        cleanPath.chop(1);
    }
    QString escapedPath = QString::fromUtf8(QJsonDocument(QJsonArray{cleanPath}).toJson(QJsonDocument::Compact));
    escapedPath = escapedPath.mid(1, escapedPath.size() - 2);
    const QString boot = QStringLiteral("<script>window.INGRESS_PATH=%1;window.EMBED_MODE=%2;</script>")
                             .arg(escapedPath, embed ? QStringLiteral("true") : QStringLiteral("false"));
    html.replace(QStringLiteral("<!--TERRAPIN_BOOT-->"), boot);
    html.replace(QStringLiteral("<!--TERRAPIN_CSS-->"),
                 QStringLiteral("<link rel=\"stylesheet\" href=\"%1/style.css\">").arg(cleanPath));
    html.replace(QStringLiteral("<!--TERRAPIN_JS-->"),
                 QStringLiteral("<script type=\"module\" src=\"%1/app.js\"></script>").arg(cleanPath));
    return html;
}

void Web::serve() {
    m_server = std::make_unique<httplib::Server>();

    m_server->set_pre_routing_handler([this](const httplib::Request &req, httplib::Response &res) {
        if (m_enforceIngress) {
            const std::string &addr = req.remote_addr;
            if (addr != "172.30.32.2" && addr != "127.0.0.1" && addr != "::1") {
                res.status = 403;
                res.set_content("Forbidden: HA Ingress proxy required", "text/plain");
                return httplib::Server::HandlerResponse::Handled;
            }
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    auto servePage = [this](bool embed) {
        return [this, embed](const httplib::Request &req, httplib::Response &res) {
            m_lastViewerMs.store(nowMs());
            if (m_window) {
                QMetaObject::invokeMethod(m_window, [this]() { requestGrab(); }, Qt::QueuedConnection);
            }
            QString ingressPath;
            if (req.has_header("X-Ingress-Path")) {
                ingressPath = QString::fromStdString(req.get_header_value("X-Ingress-Path"));
            }
            const QByteArray html = renderHtmlPage(ingressPath, embed).toUtf8();
            res.set_header("Cache-Control", "no-cache");
            res.set_content(html.constData(), html.size(), "text/html; charset=utf-8");
        };
    };

    m_server->Get("/", servePage(false));
    m_server->Get("/embed", servePage(true));

    m_server->Get("/style.css", [this](const httplib::Request &, httplib::Response &res) {
        const QByteArray data = loadResourceBytes(QStringLiteral(":/web/style.css"));
        res.set_header("Cache-Control", "no-cache");
        res.set_content(data.constData(), data.size(), "text/css; charset=utf-8");
    });

    // Serve ES modules from qrc:/web/*.js (strict filename whitelist, no path traversal)
    m_server->Get(R"(/([a-zA-Z0-9_-]+\.js))", [this](const httplib::Request &req, httplib::Response &res) {
        const QString name = QString::fromStdString(req.matches[1].str());
        const QByteArray data = loadResourceBytes(QStringLiteral(":/web/") + name);
        if (data.isEmpty()) {
            res.status = 404;
            res.set_content("Not found", "text/plain");
            return;
        }
        res.set_header("Cache-Control", "no-cache");
        res.set_content(data.constData(), data.size(), "application/javascript; charset=utf-8");
    });

    m_server->Get("/api/cameras/config", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildCamerasConfigJson(); })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/cameras/config", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        QJsonObject out;
        if (!runOnUiThread([&]() {
            if (m_go2rtc) {
                if (obj.contains("host")) m_go2rtc->setHost(obj.value("host").toString());
                if (obj.contains("apiPort")) m_go2rtc->setApiPort(obj.value("apiPort").toInt());
                if (obj.contains("rtspPort")) m_go2rtc->setRtspPort(obj.value("rtspPort").toInt());
                if (obj.contains("minResolutionHeight")) m_go2rtc->setMinResolutionHeight(obj.value("minResolutionHeight").toInt());
                if (obj.contains("decodePolicy")) m_go2rtc->setDecodePolicy(obj.value("decodePolicy").toInt());
                if (obj.contains("setCameraEnabled") && obj.value("setCameraEnabled").isObject()) {
                    const QJsonObject s = obj.value("setCameraEnabled").toObject();
                    m_go2rtc->setCameraEnabled(s.value("groupKey").toString(), s.value("enabled").toBool());
                }
                if (obj.contains("selectVariant") && obj.value("selectVariant").isObject()) {
                    const QJsonObject s = obj.value("selectVariant").toObject();
                    m_go2rtc->selectCameraVariant(s.value("groupKey").toString(), s.value("streamName").toString());
                }
                if (obj.contains("setCameraTitle") && obj.value("setCameraTitle").isObject()) {
                    const QJsonObject s = obj.value("setCameraTitle").toObject();
                    m_go2rtc->setCameraTitle(s.value("groupKey").toString(), s.value("title").toString());
                }
                if (obj.value("refresh").toBool(false)) {
                    m_go2rtc->forceRefresh();
                }
            }
            if (m_appSettings && obj.contains("setLocalCameraEnabled") && obj.value("setLocalCameraEnabled").isObject()) {
                const QJsonObject s = obj.value("setLocalCameraEnabled").toObject();
                const int idx = s.value("index").toInt(-1);
                const bool en = s.value("enabled").toBool();
                QSettings qs;
                if (idx == 0) {
                    m_appSettings->setProperty("localCamera0Enabled", en);
                    qs.setValue(QStringLiteral("localCamera0Enabled"), en);
                } else if (idx == 1) {
                    m_appSettings->setProperty("localCamera1Enabled", en);
                    qs.setValue(QStringLiteral("localCamera1Enabled"), en);
                }
                qs.sync();
                QMetaObject::invokeMethod(m_appSettings, "sync");
            }
            refreshStateCache();
            out = buildCamerasConfigJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/masks", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QString camKey = req.has_param("camera") ? QString::fromStdString(req.get_param_value("camera")) : QString();
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildMaskJson(camKey); })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/masks", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        const QString camKey = obj.value("cameraKey").toString();
        QJsonObject out;
        if (!runOnUiThread([&]() {
            if (obj.contains("peek") && m_window) {
                m_window->setProperty("webMaskPeekKey", obj.value("peek").toBool() ? camKey : QString());
            }
            if (m_maskManager && !camKey.isEmpty()) {
                if (obj.value("reset").toBool(false)) {
                    m_maskManager->resetCamera(camKey);
                } else {
                    if (obj.contains("enabled")) m_maskManager->setEnabled(camKey, obj.value("enabled").toBool());
                    if (obj.contains("inverted")) m_maskManager->setInverted(camKey, obj.value("inverted").toBool());
                    if (obj.contains("zones") && obj.value("zones").isArray()) {
                        QVariantList list;
                        for (const QJsonValue &zv : obj.value("zones").toArray()) {
                            list.append(zv.toObject().toVariantMap());
                        }
                        m_maskManager->setZones(camKey, list);
                    }
                }
            }
            refreshStateCache();
            requestGrab();
            out = buildMaskJson(camKey);
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/pip", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QString camKey = req.has_param("camera") ? QString::fromStdString(req.get_param_value("camera")) : QString();
        QJsonObject out;
        if (!runOnUiThread([&]() {
            if (m_go2rtc) {
                out = QJsonObject::fromVariantMap(m_go2rtc->pipConfigFor(camKey));
                out.insert("cameraKey", camKey);
                QJsonArray allStreams;
                for (const QVariant &sv : m_go2rtc->allStreamsInfo()) {
                    allStreams.append(QJsonObject::fromVariantMap(sv.toMap()));
                }
                out.insert("allStreams", allStreams);
            }
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/pip", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        const QString camKey = obj.value("cameraKey").toString().trimmed();
        if (camKey.isEmpty()) {
            sendJson(res, QJsonObject{{"error", "missing cameraKey"}}, 400);
            return;
        }
        QJsonObject out;
        QString conflictErr;
        if (!runOnUiThread([&]() {
            if (m_go2rtc) {
                const QVariantMap cur = m_go2rtc->pipConfigFor(camKey);
                const bool wantEnabled = obj.contains("enabled") ? obj.value("enabled").toBool() : cur.value("enabled").toBool();
                const QString wantSource = obj.contains("sourceStream")
                    ? obj.value("sourceStream").toString().trimmed()
                    : cur.value("sourceStream").toString().trimmed();
                const QString wantCorner = obj.contains("corner")
                    ? obj.value("corner").toString().trimmed()
                    : cur.value("corner").toString().trimmed();
                if (wantEnabled && !wantSource.isEmpty() && !wantCorner.isEmpty()) {
                    const bool hudOn = !m_appSettings || m_appSettings->property("showEnvironmentalOverlay").toBool();
                    const QString hudCorner = m_appSettings
                        ? OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString())
                        : QStringLiteral("top-left");
                    conflictErr = m_overlays.checkPipConflict(wantCorner, camKey, hudOn, hudCorner);
                    if (!conflictErr.isEmpty()) {
                        return;
                    }
                }
                m_go2rtc->setPipConfig(camKey, obj.toVariantMap());
                out = QJsonObject::fromVariantMap(m_go2rtc->pipConfigFor(camKey));
                out.insert("cameraKey", camKey);
            }
            refreshStateCache();
            scheduleLiveGrab();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        if (!conflictErr.isEmpty()) {
            sendJson(res, QJsonObject{{"error", conflictErr}}, 409);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/settings", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildSettingsJson(); })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/settings", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        QJsonObject out;
        QString conflictErr;
        if (!runOnUiThread([&]() {
            bool appSettingsDirty = false;
            QSettings appQs;
            auto setAppProp = [&](const char *key, const QVariant &val) {
                m_appSettings->setProperty(key, val);
                appQs.setValue(QLatin1String(key), val);
                appSettingsDirty = true;
            };
            if (m_appSettings && obj.contains("overlays") && obj.value("overlays").isObject()) {
                const QJsonObject ov = obj.value("overlays").toObject();
                const bool curHudOn = m_appSettings->property("showEnvironmentalOverlay").toBool();
                const QString curHudCorner = OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString());
                const bool wantHudOn = ov.contains("showEnvironmentalOverlay") ? ov.value("showEnvironmentalOverlay").toBool() : curHudOn;
                const QString wantHudCorner = ov.contains("hudCorner") ? OverlayStore::sanitizeHudCorner(ov.value("hudCorner").toString()) : curHudCorner;
                if (wantHudOn && (ov.contains("showEnvironmentalOverlay") || ov.contains("hudCorner"))) {
                    QString checkCam = obj.value("cameraKey").toString().trimmed();
                    if (checkCam.isEmpty() && m_window) {
                        checkCam = m_window->property("activeCameraKey").toString().trimmed();
                    }
                    bool pipOn = false;
                    QString pipCorner;
                    currentPipOccupancy(checkCam, pipOn, pipCorner);
                    conflictErr = m_overlays.checkHudConflict(wantHudCorner, checkCam, pipOn, pipCorner);
                    if (!conflictErr.isEmpty()) {
                        return;
                    }
                }
                if (ov.contains("showTimeOverlay")) setAppProp("showTimeOverlay", ov.value("showTimeOverlay").toBool());
                if (ov.contains("showEnvironmentalOverlay")) setAppProp("showEnvironmentalOverlay", ov.value("showEnvironmentalOverlay").toBool());
                if (ov.contains("hudCorner")) setAppProp("hudCorner", wantHudCorner);
                if (ov.contains("showHudHeader")) setAppProp("showHudHeader", ov.value("showHudHeader").toBool());
                if (ov.contains("showYardTitleWeather")) setAppProp("showYardTitleWeather", ov.value("showYardTitleWeather").toBool());
                if (ov.contains("showYardForecast")) setAppProp("showYardForecast", ov.value("showYardForecast").toBool());
                if (ov.contains("showTortoiseTag")) setAppProp("showTortoiseTag", ov.value("showTortoiseTag").toBool());
                if (ov.contains("showTortoiseBox")) setAppProp("showTortoiseBox", ov.value("showTortoiseBox").toBool());
                if (ov.contains("avoidTortoiseOverlays")) setAppProp("avoidTortoiseOverlays", ov.value("avoidTortoiseOverlays").toBool());
                if (ov.contains("showStatsOverlay")) setAppProp("showStatsOverlay", ov.value("showStatsOverlay").toBool());
            }
            if (m_appSettings && obj.contains("alerts") && obj.value("alerts").isObject()) {
                const QJsonObject al = obj.value("alerts").toObject();
                if (al.contains("notificationsEnabled")) setAppProp("notificationsEnabled", al.value("notificationsEnabled").toBool());
                if (al.contains("buzzerEnabled")) setAppProp("buzzerEnabled", al.value("buzzerEnabled").toBool());
                static const char *kIntAlertKeys[] = {
                    "temperatureMin", "temperatureMax", "humidityMin", "humidityMax",
                    "heaterPowerMin", "heaterPowerMax", "lightPowerMin", "lightPowerMax"
                };
                for (const char *k : kIntAlertKeys) {
                    if (al.contains(QLatin1String(k))) {
                        setAppProp(k, al.value(QLatin1String(k)).toInt());
                    }
                }
            }
            if (appSettingsDirty) {
                appQs.sync();
                QMetaObject::invokeMethod(m_appSettings, "sync");
            }
            if (m_reTerminal && obj.contains("display") && obj.value("display").isObject()) {
                const QJsonObject d = obj.value("display").toObject();
                if (d.contains("backlightLevel")) {
                    m_reTerminal->setProperty("backlightLevel", d.value("backlightLevel").toInt());
                }
            }
            if (obj.contains("homeassistant") && obj.value("homeassistant").isObject()) {
                const QJsonObject ha = obj.value("homeassistant").toObject();
                QSettings qs;
                if (ha.contains("cameraSelectEntity")) {
                    qs.setValue(QStringLiteral("homeassistant/cameraSelectEntity"), ha.value("cameraSelectEntity").toString().trimmed());
                }
                if (ha.contains("url")) {
                    qs.setValue(QStringLiteral("homeassistant/url"), ha.value("url").toString().trimmed());
                }
                if (ha.contains("token")) {
                    const QString tok = ha.value("token").toString().trimmed();
                    if (!tok.isEmpty()) {
                        qs.setValue(QStringLiteral("homeassistant/token"), tok);
                    }
                }
                if (m_haSettings) {
                    if (ha.contains("enabled")) m_haSettings->setProperty("enabled", ha.value("enabled").toBool());
                    if (ha.contains("mdns")) m_haSettings->setProperty("mdns", ha.value("mdns").toBool());
                    if (ha.contains("mapping") && ha.value("mapping").isObject()) {
                        const QJsonObject mp = ha.value("mapping").toObject();
                        for (const char *k : kHaMappingKeys) {
                            if (mp.contains(QLatin1String(k))) {
                                const QString v = mp.value(QLatin1String(k)).toString().trimmed();
                                m_haSettings->setProperty(k, v);
                                qs.setValue(QStringLiteral("homeassistant/") + QString::fromLatin1(k), v);
                            }
                        }
                        qs.sync();
                        if (m_sensors) {
                            QMetaObject::invokeMethod(m_sensors, "reloadEntityMappings");
                        }
                    }
                }
            }
            refreshStateCache();
            scheduleLiveGrab();
            out = buildSettingsJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        if (!conflictErr.isEmpty()) {
            sendJson(res, QJsonObject{{"error", conflictErr}}, 409);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/breaking-news", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonObject out;
        if (!runOnUiThread([&]() {
            checkBreakingNewsExpiry();
            out = m_overlays.breakingNewsJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/breaking-news", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        QJsonObject out;
        QString err;
        int status = 200;
        if (!runOnUiThread([&]() {
            const QString activeCam = m_window ? m_window->property("activeCameraKey").toString().trimmed() : QString();
            const QString checkCam = obj.value("cameraKey").toString().trimmed().isEmpty()
                ? activeCam
                : obj.value("cameraKey").toString().trimmed();
            const bool hudOn = !m_appSettings || m_appSettings->property("showEnvironmentalOverlay").toBool();
            const QString hudCorner = m_appSettings
                ? OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString())
                : QStringLiteral("top-left");
            bool pipOn = false;
            QString pipCorner;
            currentPipOccupancy(checkCam, pipOn, pipCorner);

            bool dirty = false;
            if (!m_overlays.updateBreakingNews(obj, activeCam, hudOn, hudCorner, pipOn, pipCorner, dirty, err, status)) {
                out = m_overlays.breakingNewsJson();
                return;
            }
            if (dirty) {
                applyBreakingNewsToQml();
            }
            refreshStateCache();
            scheduleLiveGrab();
            out = m_overlays.breakingNewsJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        if (!err.isEmpty()) {
            sendJson(res, QJsonObject{{"error", err}}, status);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/channel-overlays", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonObject out;
        if (!runOnUiThread([&]() { out = m_overlays.channelOverlaysJson(); })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/channel-overlays", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "Invalid JSON"}}, 400);
            return;
        }
        const QJsonObject patch = doc.object();
        QJsonObject out;
        QString err;
        int status = 200;
        if (!runOnUiThread([&]() {
            QString checkCam = patch.value("cameraKey").toString().trimmed();
            if (checkCam.isEmpty() && m_window) {
                checkCam = m_window->property("activeCameraKey").toString().trimmed();
            }
            const bool hudOn = !m_appSettings || m_appSettings->property("showEnvironmentalOverlay").toBool();
            const QString hudCorner = m_appSettings
                ? OverlayStore::sanitizeHudCorner(m_appSettings->property("hudCorner").toString())
                : QStringLiteral("top-left");
            bool pipOn = false;
            QString pipCorner;
            currentPipOccupancy(checkCam, pipOn, pipCorner);

            if (!m_overlays.updateChannelOverlays(patch, checkCam, hudOn, hudCorner, pipOn, pipCorner, err, status)) {
                return;
            }
            applyChannelOverlaysToQml();
            refreshStateCache();
            scheduleLiveGrab();
            out = m_overlays.channelOverlaysJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        if (!err.isEmpty()) {
            sendJson(res, QJsonObject{{"error", err}}, status);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/state", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QByteArray json;
        {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            json = m_cachedStateJson;
        }
        if (json.isEmpty()) {
            if (m_window) {
                QMetaObject::invokeMethod(m_window, [this]() { refreshStateCache(); }, Qt::QueuedConnection);
            }
            json = "{\"activeIndex\":0,\"cameras\":[]}";
        }
        res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
        res.set_content(json.constData(), json.size(), "application/json");
    });

    m_server->Post("/api/camera", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject() || !doc.object().contains("index")) {
            res.status = 400;
            return;
        }
        const int idx = doc.object().value("index").toInt(-1);
        if (idx < 0) {
            res.status = 400;
            return;
        }
        selectCamera(idx);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Get("/api/screen.jpg", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QByteArray jpeg;
        {
            std::lock_guard<std::mutex> lock(m_jpegMutex);
            jpeg = m_latestJpeg;
        }
        if (jpeg.isEmpty()) {
            if (m_window) {
                QMetaObject::invokeMethod(m_window, [this]() { requestGrab(); }, Qt::QueuedConnection);
            }
            res.status = 204;
            return;
        }
        res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
        res.set_content(jpeg.constData(), jpeg.size(), "image/jpeg");
    });

    m_server->Get("/api/raw-frame.jpg", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QString src = req.has_param("src") ? QString::fromStdString(req.get_param_value("src")).trimmed() : QString();
        if (src.isEmpty()) {
            res.status = 400;
            return;
        }
        if (src.startsWith(QStringLiteral("rtsp://"), Qt::CaseInsensitive) ||
            src.startsWith(QStringLiteral("rtsps://"), Qt::CaseInsensitive)) {
            const QUrl u(src);
            QString p = u.path();
            while (p.startsWith(QLatin1Char('/'))) p.remove(0, 1);
            if (!p.isEmpty()) {
                src = p;
            }
        }
        QString gHost;
        int gPort = 1984;
        const int64_t now = nowMs();
        {
            std::lock_guard<std::mutex> lock(m_rawFrameMutex);
            gHost = m_cachedGo2rtcHost;
            gPort = m_cachedGo2rtcApiPort;
            auto it = m_rawFrameCache.constFind(src);
            if (it != m_rawFrameCache.constEnd() && !it.value().jpeg.isEmpty() && (now - it.value().tsMs) < 400) {
                res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
                res.set_content(it.value().jpeg.constData(), it.value().jpeg.size(), "image/jpeg");
                return;
            }
        }
        if (gHost.isEmpty() || gPort <= 0) {
            res.status = 204;
            return;
        }
        httplib::Client cli(gHost.toStdString(), gPort);
        cli.set_connection_timeout(2, 0);
        cli.set_read_timeout(2, 500000);
        const QByteArray encodedSrc = QUrl::toPercentEncoding(src);
        const std::string path = std::string("/api/frame.jpeg?src=") + encodedSrc.constData();
        auto r = cli.Get(path.c_str());
        if (!r || r->status != 200 || r->body.empty()) {
            res.status = 204;
            return;
        }
        const QByteArray jpeg(r->body.data(), static_cast<qsizetype>(r->body.size()));
        {
            std::lock_guard<std::mutex> lock(m_rawFrameMutex);
            if (m_rawFrameCache.size() > 12) {
                m_rawFrameCache.clear();
            }
            m_rawFrameCache.insert(src, RawFrameCacheEntry{jpeg, nowMs()});
        }
        res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
        res.set_content(jpeg.constData(), jpeg.size(), "image/jpeg");
    });

    m_server->Post("/api/pointer", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            res.status = 400;
            return;
        }
        const QJsonObject obj = doc.object();
        const QString action = obj.value("action").toString();
        const double x = obj.value("x").toDouble(-1.0);
        const double y = obj.value("y").toDouble(-1.0);
        if (action.isEmpty() || x < 0.0 || y < 0.0) {
            res.status = 400;
            return;
        }
        dispatchPointer(action, x, y);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/key", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            res.status = 400;
            return;
        }
        const QString key = doc.object().value("key").toString();
        if (key.isEmpty()) {
            res.status = 400;
            return;
        }
        dispatchKey(key);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Get("/api/rtmp/config", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_renderStream) {
            sendJson(res, QJsonObject{{"error", "RenderStream unavailable"}}, 503);
            return;
        }
        QJsonObject o;
        o.insert("enabled", m_renderStream->rtmpEnabled());
        o.insert("url", m_renderStream->rtmpUrl());
        o.insert("has_stream_key", !m_renderStream->rtmpStreamKey().isEmpty());
        o.insert("audio_mode", m_renderStream->rtmpAudioMode());
        o.insert("bitrate_kbps", m_renderStream->rtmpBitrateKbps());
        o.insert("output_width", m_renderStream->outputWidth());
        o.insert("output_height", m_renderStream->outputHeight());
        o.insert("output_framerate", m_renderStream->outputFramerate());
        o.insert("status", m_renderStream->rtmpStatus());
        o.insert("sending", m_renderStream->rtmpSendingActive());
        o.insert("encoder_backend", m_renderStream->encoderBackend());
        sendJson(res, o);
    });

    m_server->Post("/api/rtmp/config", [this](const httplib::Request &req, httplib::Response &res) {
        if (!m_renderStream) {
            sendJson(res, QJsonObject{{"error", "RenderStream unavailable"}}, 503);
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        QPointer<RenderStream> rs = m_renderStream;
        QMetaObject::invokeMethod(rs, [this, rs, obj]() {
            if (!rs) return;
            if (obj.contains("url")) rs->setRtmpUrl(obj.value("url").toString());
            if (obj.contains("stream_key")) {
                const QString key = obj.value("stream_key").toString().trimmed();
                if (!key.isEmpty()) rs->setRtmpStreamKey(key);
            }
            if (obj.contains("audio_mode")) rs->setRtmpAudioMode(obj.value("audio_mode").toInt());
            if (obj.contains("bitrate_kbps")) rs->setRtmpBitrateKbps(obj.value("bitrate_kbps").toInt());
            if (obj.contains("output_width")) rs->setOutputWidth(obj.value("output_width").toInt());
            if (obj.contains("output_height")) rs->setOutputHeight(obj.value("output_height").toInt());
            if (obj.contains("output_framerate")) rs->setOutputFramerate(obj.value("output_framerate").toInt());
            if (obj.contains("enabled")) rs->setRtmpEnabled(obj.value("enabled").toBool());
            if (obj.value("restart").toBool(false)) rs->restartRtmp();
            refreshStateCache();
        }, Qt::QueuedConnection);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/import", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "Invalid JSON object"}}, 400);
            return;
        }
        const QJsonObject obj = doc.object();
        QStringList imported;

        if (m_youtubeManager && obj.contains("youtube") && obj.value("youtube").isObject()) {
            QString ytErr;
            if (m_youtubeManager->updateConfig(obj.value("youtube").toObject(), ytErr)) {
                imported.append(QStringLiteral("YouTube OAuth & auto-restart"));
            }
        }

        if (!runOnUiThread([&]() {
            if (m_renderStream) {
                if (obj.contains("rtmp") && obj.value("rtmp").isObject()) {
                    const QJsonObject r = obj.value("rtmp").toObject();
                    QString url = r.value("url").toString().trimmed();
                    QString key = r.value("streamKey").toString().trimmed();
                    if (key.isEmpty()) key = r.value("stream_key").toString().trimmed();
                    if (url.isEmpty() && r.contains("rtmp_url")) {
                        const QString full = r.value("rtmp_url").toString().trimmed();
                        const int slash = full.lastIndexOf('/');
                        if (slash > 7 && slash < full.length() - 1) {
                            url = full.left(slash);
                            if (key.isEmpty()) key = full.mid(slash + 1);
                        } else {
                            url = full;
                        }
                    }
                    if (!url.isEmpty()) m_renderStream->setRtmpUrl(url);
                    if (!key.isEmpty()) m_renderStream->setRtmpStreamKey(key);
                    if (!url.isEmpty() || !key.isEmpty()) {
                        imported.append(QStringLiteral("RTMP URL & stream key"));
                    }
                }
                if (obj.contains("output") && obj.value("output").isObject()) {
                    const QJsonObject o = obj.value("output").toObject();
                    if (o.contains("output_width")) m_renderStream->setOutputWidth(o.value("output_width").toInt());
                    if (o.contains("output_height")) m_renderStream->setOutputHeight(o.value("output_height").toInt());
                    if (o.contains("output_framerate")) m_renderStream->setOutputFramerate(o.value("output_framerate").toInt());
                    if (o.contains("video_bitrate_kbps")) m_renderStream->setRtmpBitrateKbps(o.value("video_bitrate_kbps").toInt());
                    imported.append(QStringLiteral("output resolution & bitrate"));
                }
            }

            if (obj.contains("homeassistant") && obj.value("homeassistant").isObject()) {
                const QJsonObject ha = obj.value("homeassistant").toObject();
                QString camEnt = ha.value("cameraSelectEntity").toString().trimmed();
                if (camEnt.isEmpty()) camEnt = ha.value("ha_entity_id").toString().trimmed();
                if (!camEnt.isEmpty()) {
                    QSettings qs;
                    qs.setValue(QStringLiteral("homeassistant/cameraSelectEntity"), camEnt);
                    qs.sync();
                    imported.append(QStringLiteral("HA entity (%1)").arg(camEnt));
                }
            }

            if (m_go2rtc && obj.value("importStreams").toBool(false) && obj.contains("streams") && obj.value("streams").isArray()) {
                QStringList enabledList;
                for (const QJsonValue &sv : obj.value("streams").toArray()) {
                    if (!sv.isObject()) continue;
                    const QJsonObject so = sv.toObject();
                    QString title = so.value("stream_name").toString().trimmed();
                    if (title.isEmpty()) title = so.value("name").toString().trimmed();
                    QString urlStr = so.value("stream_url").toString().trimmed();
                    if (urlStr.isEmpty()) urlStr = so.value("url").toString().trimmed();
                    if (urlStr.isEmpty()) continue;

                    const QUrl u(urlStr);
                    QString streamName = u.path();
                    while (streamName.startsWith('/')) streamName.remove(0, 1);
                    if (streamName.isEmpty()) continue;

                    if (!u.host().isEmpty() && u.port(0) > 0 && enabledList.isEmpty()) {
                        m_go2rtc->setHost(u.host());
                        m_go2rtc->setRtspPort(u.port());
                    }
                    const QString gKey = m_go2rtc->groupKeyFor(streamName);
                    if (!title.isEmpty()) {
                        m_go2rtc->setCameraTitle(gKey, title);
                    }
                    if (!enabledList.contains(streamName)) {
                        enabledList.append(streamName);
                    }
                }
                if (!enabledList.isEmpty()) {
                    m_go2rtc->setEnabledStreams(enabledList);
                    m_go2rtc->forceRefresh();
                    imported.append(QStringLiteral("%1 cameras & names").arg(enabledList.size()));
                }
            }

            if (m_window) {
                QMetaObject::invokeMethod(m_window, "syncHaCameraOptions", Qt::DirectConnection);
            }
            refreshStateCache();
            requestGrab();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }

        sendJson(res, QJsonObject{
            {"ok", true},
            {"imported", imported.join(QStringLiteral(", "))}
        });
    });

    m_server->Get("/api/youtube/status", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"configured", false}, {"live", false}});
            return;
        }
        sendJson(res, m_youtubeManager->statusJson());
    });

    m_server->Get("/api/youtube/config", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        sendJson(res, m_youtubeManager->configJson());
    });

    m_server->Post("/api/youtube/config", [this](const httplib::Request &req, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QString err;
        if (!m_youtubeManager->updateConfig(doc.object(), err)) {
            sendJson(res, QJsonObject{{"error", err}}, 400);
            return;
        }
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/youtube/auth/start", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        QJsonObject out;
        QString err;
        if (!m_youtubeManager->startDeviceAuth(out, err)) {
            sendJson(res, QJsonObject{{"error", err}}, 400);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/youtube/auth/poll", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        QJsonObject out;
        QString err;
        if (!m_youtubeManager->pollDeviceAuth(out, err)) {
            sendJson(res, QJsonObject{{"error", err}}, 400);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/youtube/auth/revoke", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        m_youtubeManager->revokeAuth();
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/youtube/restart", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        QString msg;
        const bool ok = m_youtubeManager->restartBroadcast(msg);
        sendJson(res, QJsonObject{{"ok", ok}, {"message", msg}}, ok ? 200 : 409);
    });

    m_server->Post("/api/youtube/poll", [this](const httplib::Request &, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        m_youtubeManager->forcePoll();
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/youtube/auto_restart", [this](const httplib::Request &req, httplib::Response &res) {
        if (!m_youtubeManager) {
            sendJson(res, QJsonObject{{"error", "YouTubeManager unavailable"}}, 503);
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        const bool enabled = doc.isObject() && doc.object().value("enabled").toBool(false);
        m_youtubeManager->setAutoRestart(enabled);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Get("/api/diagnostics", [this](const httplib::Request &req, httplib::Response &res) {
        int lines = 80;
        if (req.has_param("lines")) {
            lines = std::max(0, std::min(120, std::atoi(req.get_param_value("lines").c_str())));
        }
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildDiagnosticsJson(lines); })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_diagnostics.startHttpServer(
        m_diagPort,
        [this](std::function<void()> fn) { return runOnUiThread(std::move(fn)); },
        [this](int lines) { return buildDiagnosticsJson(lines); }
    );

    qInfo(web) << "Web server listening on 0.0.0.0:" << m_port << "(ingressOnly=" << m_enforceIngress << ")";
    m_server->listen("0.0.0.0", m_port);
}
