#include "diagnostics_service.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "../httplib.h"
#include "../uiwatchdog.h"
#include "../util.hpp"
#include "../sensors/sensors.hpp"
#include "../sensors/sensortypes.hpp"
#include "../streaming/go2rtc_client.hpp"
#include "../streaming/maskmanager.hpp"
#include "../streaming/renderstream.hpp"

Q_DECLARE_LOGGING_CATEGORY(diagLog)
Q_LOGGING_CATEGORY(diagLog, "diagnostics")

DiagnosticsService::DiagnosticsService(QObject *parent)
    : QObject(parent)
{
}

DiagnosticsService::~DiagnosticsService() {
    stop();
}

QJsonObject DiagnosticsService::buildSnapshot(const Sources &src, int maxLogLines) {
    QJsonObject out;
    out.insert("uptimeSec", static_cast<qint64>(std::max<int64_t>(0, (src.nowMs - src.startedMs) / 1000)));
    out.insert("headless", src.headless);

    const int activeIdx = src.window ? src.window->property("activeCameraIndex").toInt() : -1;
    const QString activeKey = src.window ? src.window->property("activeCameraKey").toString() : QString();
    QString activeTitle = activeKey;
    const QVariantList cams = src.window ? src.window->property("activeCameras").toList() : QVariantList();
    QJsonArray camArr;
    for (const QVariant &v : cams) {
        const QVariantMap m = v.toMap();
        const QString name = m.value("name").toString();
        const QString title = m.value("title").toString();
        if (m.value("index").toInt() == activeIdx && !title.isEmpty()) {
            activeTitle = title;
        }
        QJsonObject c;
        c.insert("index", m.value("index").toInt());
        c.insert("name", name);
        c.insert("title", title);
        c.insert("detail", m.value("detail").toString());
        if (src.go2rtc && !name.isEmpty()) {
            const QVariantMap pip = src.go2rtc->pipConfigFor(name);
            const bool pipOn = pip.value("enabled").toBool() && !pip.value("sourceStream").toString().isEmpty();
            c.insert("pipEnabled", pipOn);
            c.insert("pipSummary", pip.value("summary").toString());
        }
        if (src.maskManager && !name.isEmpty()) {
            c.insert("maskEnabled", src.maskManager->isEnabled(name));
        }
        camArr.append(c);
    }
    out.insert("activeIndex", activeIdx);
    out.insert("activeCameraKey", activeKey);
    out.insert("activeCamera", activeTitle);

    QVariant diagCamFps;
    QVariant diagDecInFps;
    QVariant diagDecOutFps;
    if (src.window) {
        QMetaObject::invokeMethod(src.window, "getActiveCameraFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, diagCamFps));
        QMetaObject::invokeMethod(src.window, "getActiveCameraDecInFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, diagDecInFps));
        QMetaObject::invokeMethod(src.window, "getActiveCameraDecOutFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, diagDecOutFps));
    }
    out.insert("cameraFps", std::round(diagCamFps.toDouble() * 10.0) / 10.0);
    out.insert("cameraDecInFps", std::round(diagDecInFps.toDouble() * 10.0) / 10.0);
    out.insert("cameraDecOutFps", std::round(diagDecOutFps.toDouble() * 10.0) / 10.0);
    out.insert("cameras", camArr);

    out.insert("screenSeq", static_cast<qint64>(src.screenSeq));
    out.insert("screenAgeMs", src.screenUpdatedMs > 0
        ? static_cast<qint64>(std::max<int64_t>(0, src.nowMs - src.screenUpdatedMs))
        : -1);

    if (src.renderStream) {
        const int w = src.renderStream->outputWidth();
        const int h = src.renderStream->outputHeight();
        const int fps = src.renderStream->outputFramerate();
        out.insert("encoderBackend", src.renderStream->encoderBackend());
        out.insert("encoderZeroCopy", src.renderStream->encoderZeroCopy());
        out.insert("outputWidth", w);
        out.insert("outputHeight", h);
        out.insert("outputFramerate", fps);
        out.insert("outputResolution", (w > 0 && h > 0) ? QStringLiteral("%1x%2@%3").arg(w).arg(h).arg(fps) : QString());
        out.insert("bitrateKbps", src.renderStream->rtmpBitrateKbps());
        out.insert("renderFps", std::round(src.renderStream->measuredRenderFps() * 10.0) / 10.0);
        out.insert("encodeFps", std::round(src.renderStream->measuredEncodeFps() * 10.0) / 10.0);
        out.insert("maxFrameGapMs", static_cast<qint64>(src.renderStream->measuredMaxFrameGapMs()));
        out.insert("droppedBusyFrames", static_cast<qint64>(src.renderStream->droppedBusyFrames()));
        out.insert("nativeFenceActive", src.renderStream->nativeFenceActive());
        out.insert("rtmpEnabled", src.renderStream->rtmpEnabled());
        out.insert("rtmpStatus", src.renderStream->rtmpStatus());
        out.insert("rtmpSending", src.renderStream->rtmpSendingActive());
        out.insert("rtmpStableSec", std::round(src.renderStream->rtmpStableSec() * 10.0) / 10.0);
    }
    if (src.go2rtc) {
        out.insert("go2rtcOnline", src.go2rtc->online());
        out.insert("hwDecodeSummary", src.go2rtc->hwDecodeSummary());
    }
    if (src.sensors) {
        const int connState = src.sensors->property("connectionState").toInt();
        out.insert("haConnected", connState == static_cast<int>(SensorTypes::Connection::Connected));
    }

    QJsonArray logs;
    const QStringList lines = getRecentLogLines(std::max(0, std::min(120, maxLogLines)));
    for (const QString &l : lines) {
        logs.append(l);
    }
    out.insert("recentLogs", logs);
    return out;
}

void DiagnosticsService::startHaPublisher(QQuickWindow *window, DiagBuilder buildDiag) {
    if (!window || qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty()) {
        return;
    }
    m_window = window;
    m_haDiagBuilder = std::move(buildDiag);
    m_nam = new QNetworkAccessManager(window);
    QTimer *timer = new QTimer(window);
    m_pubTimer = timer;
    timer->setSingleShot(false);
    timer->setInterval(10000);
    QObject::connect(timer, &QTimer::timeout, window, [this]() {
        if (m_running.load()) {
            publishToHa();
        }
    });
    timer->start();
    QTimer::singleShot(3000, window, [this]() {
        if (m_running.load()) {
            publishToHa();
        }
    });
}

void DiagnosticsService::publishToHa() {
    if (!m_nam || !m_running.load() || !m_haDiagBuilder) {
        return;
    }
    const QString token = qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed();
    if (token.isEmpty()) {
        return;
    }

    const QJsonObject d = m_haDiagBuilder(25);
    const double encodeFps = d.value("encodeFps").toDouble(0.0);

    QJsonObject attrs;
    attrs.insert("friendly_name", QStringLiteral("Terrapin Diagnostics"));
    attrs.insert("unit_of_measurement", QStringLiteral("fps"));
    attrs.insert("state_class", QStringLiteral("measurement"));
    attrs.insert("icon", QStringLiteral("mdi:video-check"));
    attrs.insert("camera_fps", d.value("cameraFps"));
    attrs.insert("camera_dec_in_fps", d.value("cameraDecInFps"));
    attrs.insert("camera_dec_out_fps", d.value("cameraDecOutFps"));
    attrs.insert("render_fps", d.value("renderFps"));
    attrs.insert("encode_fps", d.value("encodeFps"));
    attrs.insert("target_fps", d.value("outputFramerate"));
    attrs.insert("max_frame_gap_ms", d.value("maxFrameGapMs"));
    attrs.insert("dropped_frames", d.value("droppedBusyFrames"));
    attrs.insert("native_fence", d.value("nativeFenceActive"));
    attrs.insert("encoder_backend", d.value("encoderBackend"));
    attrs.insert("encoder_zero_copy", d.value("encoderZeroCopy"));
    attrs.insert("output_resolution", d.value("outputResolution"));
    attrs.insert("bitrate_kbps", d.value("bitrateKbps"));
    attrs.insert("rtmp_enabled", d.value("rtmpEnabled"));
    attrs.insert("rtmp_status", d.value("rtmpStatus"));
    attrs.insert("rtmp_sending", d.value("rtmpSending"));
    attrs.insert("rtmp_stable_sec", d.value("rtmpStableSec"));
    attrs.insert("active_camera", d.value("activeCamera"));
    attrs.insert("active_camera_key", d.value("activeCameraKey"));
    attrs.insert("screen_age_ms", d.value("screenAgeMs"));
    attrs.insert("uptime_sec", d.value("uptimeSec"));
    attrs.insert("go2rtc_online", d.value("go2rtcOnline"));
    attrs.insert("hw_decode_summary", d.value("hwDecodeSummary"));

    QJsonArray compactLogs;
    for (const QJsonValue &v : d.value("recentLogs").toArray()) {
        QString s = v.toString();
        if (s.size() > 200) s = s.left(197) + QStringLiteral("...");
        compactLogs.append(s);
    }
    attrs.insert("recent_logs", compactLogs);

    QJsonObject payload;
    payload.insert("state", QString::number(encodeFps, 'f', 1));
    payload.insert("attributes", attrs);

    QNetworkRequest req(QUrl(QStringLiteral("http://supervisor/core/api/states/sensor.terrapin_diagnostics")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + token.toUtf8());
    req.setTransferTimeout(5000);

    QPointer<DiagnosticsService> self(this);
    QNetworkReply *reply = m_nam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QObject::connect(reply, &QNetworkReply::finished, reply, [self, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            if (self && !self->m_pubErrLogged) {
                self->m_pubErrLogged = true;
                qWarning(diagLog) << "Failed to publish sensor.terrapin_diagnostics:" << reply->errorString();
            }
        } else if (self) {
            self->m_pubErrLogged = false;
        }
        reply->deleteLater();
    });
}

void DiagnosticsService::startHttpServer(int port, UiThreadRunner runOnUiThread, DiagBuilder buildDiag) {
    if (port <= 0 || m_server) {
        return;
    }
    m_server = std::make_unique<httplib::Server>();
    auto sendDiagJson = [](httplib::Response &res, const QJsonObject &obj, int status = 200) {
        res.status = status;
        res.set_header("Cache-Control", "no-store");
        res.set_content(QJsonDocument(obj).toJson(QJsonDocument::Compact).toStdString(), "application/json");
    };
    auto readLastHangLog = []() -> QString {
        QFile f(UiWatchdogState::hangLogPath());
        if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
            return QString();
        }
        return QString::fromUtf8(f.read(32768));
    };

    m_server->Get("/api/health", [sendDiagJson](const httplib::Request &, httplib::Response &res) {
        const qint64 blockedMs = UiWatchdogState::currentBlockedMs();
        const bool ok = blockedMs < 15000;
        sendDiagJson(res, QJsonObject{{"ok", ok}, {"uiBlockedMs", blockedMs}}, ok ? 200 : 503);
    });

    // Lock-free of the Qt UI thread: always works even if the UI thread is hung.
    m_server->Get("/api/logs", [sendDiagJson, readLastHangLog](const httplib::Request &req, httplib::Response &res) {
        int lines = 120;
        if (req.has_param("lines")) {
            lines = std::max(0, std::min(120, std::atoi(req.get_param_value("lines").c_str())));
        }
        QJsonArray logs;
        for (const QString &l : getRecentLogLines(lines)) {
            logs.append(l);
        }
        QJsonObject out{
            {"ok", true},
            {"uiBlockedMs", UiWatchdogState::currentBlockedMs()},
            {"recentLogs", logs}
        };
        const QString hang = readLastHangLog();
        if (!hang.isEmpty()) {
            out.insert("lastHangLog", hang);
        }
        sendDiagJson(res, out);
    });

    m_server->Get("/api/diagnostics", [runOnUiThread = std::move(runOnUiThread), buildDiag = std::move(buildDiag), sendDiagJson, readLastHangLog](
                                          const httplib::Request &req, httplib::Response &res) {
        int lines = 80;
        if (req.has_param("lines")) {
            lines = std::max(0, std::min(120, std::atoi(req.get_param_value("lines").c_str())));
        }
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildDiag(lines); })) {
            QJsonArray logs;
            for (const QString &l : getRecentLogLines(lines)) {
                logs.append(l);
            }
            QJsonObject errObj{
                {"error", "UI thread timeout"},
                {"uiBlockedMs", UiWatchdogState::currentBlockedMs()},
                {"recentLogs", logs}
            };
            const QString hang = readLastHangLog();
            if (!hang.isEmpty()) {
                errObj.insert("lastHangLog", hang);
            }
            sendDiagJson(res, errObj, 503);
            return;
        }
        out.insert("uiBlockedMs", UiWatchdogState::currentBlockedMs());
        const QString hang = readLastHangLog();
        if (!hang.isEmpty()) {
            out.insert("lastHangLog", hang);
        }
        sendDiagJson(res, out);
    });
    m_thread = std::thread([this, port]() {
        qInfo(diagLog) << "Read-only diagnostics server listening on 0.0.0.0:" << port;
        m_server->listen("0.0.0.0", port);
    });
}

void DiagnosticsService::stop() {
    m_running.store(false);
    if (m_server) {
        m_server->stop();
    }
    if (m_thread.joinable()) {
        m_thread.join();
    }
    if (m_window && m_pubTimer) {
        QPointer<QTimer> t = m_pubTimer;
        QMetaObject::invokeMethod(m_window, [t]() {
            if (t) {
                t->stop();
                t->deleteLater();
            }
        }, Qt::QueuedConnection);
    }
}
