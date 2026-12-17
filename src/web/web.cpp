#include "web.hpp"

#include <chrono>

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItemGrabResult>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "../httplib.h"
#include "../streaming/renderstream.hpp"
#include "../streaming/youtube_manager.hpp"

Q_DECLARE_LOGGING_CATEGORY(web)
Q_LOGGING_CATEGORY(web, "web")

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
    m_enforceIngress = !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
    int envPort = qEnvironmentVariableIntValue("TERRAPIN_WEB_PORT");
    m_port = (envPort > 0) ? envPort : (m_enforceIngress ? 8099 : 8080);
    int envWsPort = qEnvironmentVariableIntValue("TERRAPIN_WS_PORT");
    m_wsPort = (envWsPort > 0) ? envWsPort : 8081;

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
        timer->setInterval(330);
        QObject::connect(timer, &QTimer::timeout, m_window, [this]() {
            if (!m_running.load()) {
                return;
            }
            if (nowMs() - m_lastViewerMs.load() <= 5000) {
                refreshStateCache();
                requestGrab();
            }
        });
        timer->start();
        refreshStateCache();
    }, Qt::QueuedConnection);
}

void Web::refreshStateCache() {
    if (!m_window || !m_running.load()) {
        return;
    }

    int activeIdx = m_window->property("activeCameraIndex").toInt();
    QVariantList cams = m_window->property("activeCameras").toList();

    QJsonArray arr;
    for (const QVariant &v : cams) {
        QVariantMap m = v.toMap();
        QJsonObject o;
        o.insert("index", m.value("index").toInt());
        o.insert("name", m.value("name").toString());
        o.insert("title", m.value("title").toString());
        o.insert("detail", m.value("detail").toString());
        o.insert("kind", m.value("kind").toString());
        arr.append(o);
    }

    QJsonObject root;
    root.insert("activeIndex", activeIdx);
    root.insert("cameras", arr);
    root.insert("wsPort", m_wsPort);
    if (m_renderStream) {
        root.insert("rtmpEnabled", m_renderStream->rtmpEnabled());
        root.insert("rtmpStatus", m_renderStream->rtmpStatus());
        root.insert("rtmpSending", m_renderStream->rtmpSendingActive());
        root.insert("encoderBackend", m_renderStream->encoderBackend());
    }

    QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_cachedStateJson = std::move(json);
}

void Web::requestGrab() {
    if (!m_running.load() || !m_rootItem || !m_window || !m_window->isExposed()) {
        return;
    }

    int64_t now = nowMs();
    if (now - m_lastGrabMs.load() < 180) {
        return;
    }

    if (m_grabInFlight.exchange(true)) {
        return;
    }

    m_lastGrabMs.store(now);

    QSharedPointer<QQuickItemGrabResult> result = m_rootItem->grabToImage(QSize(960, 540));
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

    if (nx < 0.0) nx = 0.0;
    if (nx > 1.0) nx = 1.0;
    if (ny < 0.0) ny = 0.0;
    if (ny > 1.0) ny = 1.0;

    QMetaObject::invokeMethod(m_window, [this, action, nx, ny]() {
        if (!m_window || !m_rootItem || !m_running.load()) {
            return;
        }

        QPointF localPos(nx * m_rootItem->width(), ny * m_rootItem->height());
        QPointF scenePos = m_rootItem->mapToScene(localPos);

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

QString Web::renderHtmlPage(const QString &ingressPath, bool embed) const {
    QFile f(QStringLiteral(":/web/index.html"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QStringLiteral("<html><body>Terrapin web UI resource missing</body></html>");
    }
    QString html = QString::fromUtf8(f.readAll());
    QString escapedPath = QString::fromUtf8(QJsonDocument(QJsonArray{ingressPath}).toJson(QJsonDocument::Compact));
    escapedPath = escapedPath.mid(1, escapedPath.size() - 2);
    QString boot = QStringLiteral("<script>window.INGRESS_PATH=%1;window.EMBED_MODE=%2;</script>")
                       .arg(escapedPath, embed ? QStringLiteral("true") : QStringLiteral("false"));
    html.replace(QStringLiteral("<!--TERRAPIN_BOOT-->"), boot);
    return html;
}

static void sendJson(httplib::Response &res, const QJsonObject &obj, int status = 200) {
    QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    res.status = status;
    res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
    res.set_content(bytes.constData(), bytes.size(), "application/json");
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
            QByteArray html = renderHtmlPage(ingressPath, embed).toUtf8();
            res.set_header("Cache-Control", "no-cache");
            res.set_content(html.constData(), html.size(), "text/html; charset=utf-8");
        };
    };

    m_server->Get("/", servePage(false));
    m_server->Get("/embed", servePage(true));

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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject() || !doc.object().contains("index")) {
            res.status = 400;
            return;
        }
        int idx = doc.object().value("index").toInt(-1);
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

    m_server->Post("/api/pointer", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            res.status = 400;
            return;
        }
        QJsonObject obj = doc.object();
        QString action = obj.value("action").toString();
        double x = obj.value("x").toDouble(-1.0);
        double y = obj.value("y").toDouble(-1.0);
        if (action.isEmpty() || x < 0.0 || y < 0.0) {
            res.status = 400;
            return;
        }
        dispatchPointer(action, x, y);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/key", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            res.status = 400;
            return;
        }
        QString key = doc.object().value("key").toString();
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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QJsonObject obj = doc.object();
        QPointer<RenderStream> rs = m_renderStream;
        QMetaObject::invokeMethod(rs, [this, rs, obj]() {
            if (!rs) return;
            if (obj.contains("url")) {
                rs->setRtmpUrl(obj.value("url").toString());
            }
            if (obj.contains("stream_key")) {
                QString key = obj.value("stream_key").toString().trimmed();
                if (!key.isEmpty()) {
                    rs->setRtmpStreamKey(key);
                }
            }
            if (obj.contains("audio_mode")) {
                rs->setRtmpAudioMode(obj.value("audio_mode").toInt());
            }
            if (obj.contains("bitrate_kbps")) {
                rs->setRtmpBitrateKbps(obj.value("bitrate_kbps").toInt());
            }
            if (obj.contains("enabled")) {
                rs->setRtmpEnabled(obj.value("enabled").toBool());
            }
            refreshStateCache();
        }, Qt::QueuedConnection);
        sendJson(res, QJsonObject{{"ok", true}});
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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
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
        bool ok = m_youtubeManager->restartBroadcast(msg);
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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        bool enabled = doc.isObject() && doc.object().value("enabled").toBool(false);
        m_youtubeManager->setAutoRestart(enabled);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    qInfo(web) << "Web server listening on 0.0.0.0:" << m_port << "(ingressOnly=" << m_enforceIngress << ")";
    m_server->listen("0.0.0.0", m_port);
}
