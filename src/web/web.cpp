#include "web.hpp"

#include <chrono>

#include <QBuffer>
#include <QCoreApplication>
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

Q_DECLARE_LOGGING_CATEGORY(web)
Q_LOGGING_CATEGORY(web, "web")

Web::Web(QQuickWindow *window, QQuickItem *rootItem, QObject *parent)
    : QObject{parent},
      m_window(window),
      m_rootItem(rootItem)
{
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
            std::lock_guard<std::mutex> lock(m_jpegMutex);
            m_latestJpeg = std::move(jpegBytes);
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

void Web::serve() {
    m_server = std::make_unique<httplib::Server>();

    m_server->Get("/", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        if (m_window) {
            QMetaObject::invokeMethod(m_window, [this]() { requestGrab(); }, Qt::QueuedConnection);
        }

        res.set_content(R"html(<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
  <title>Terrapin Remote Display</title>
  <style>
    * { box-sizing: border-box; user-select: none; -webkit-user-select: none; }
    html, body {
      margin: 0;
      padding: 0;
      min-height: 100vh;
      background: #070A0E;
      color: #F0F4F8;
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      gap: 12px;
      padding: 14px;
    }
    .bar {
      width: 100%;
      max-width: 1120px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      flex-wrap: wrap;
      gap: 10px;
    }
    .status {
      display: flex;
      align-items: center;
      gap: 8px;
      font-size: 14px;
      color: #98A8B8;
    }
    .dot {
      width: 10px;
      height: 10px;
      border-radius: 50%;
      background: #2ECC71;
    }
    .dot.stale { background: #E74C3C; }
    .actions {
      display: flex;
      gap: 8px;
      flex-wrap: wrap;
    }
    button {
      background: #17202A;
      color: #E4ECF4;
      border: 1px solid #2C3947;
      border-radius: 8px;
      padding: 8px 14px;
      font-size: 14px;
      cursor: pointer;
    }
    button:hover { background: #1F2B38; border-color: #3D5063; }
    button:active { background: #1D3B32; border-color: #2CA67A; }
    button.primary { background: #1D3B32; border-color: #2CA67A; color: #4CD4A4; }
    button.cam-active { background: #1D3B32; border-color: #4CD4A4; color: #F0F4F8; }
    button .sub { display: block; font-size: 11px; color: #8A9BAE; margin-top: 2px; }
    button.cam-active .sub { color: #7BE0BC; }
    .stage {
      position: relative;
      width: 100%;
      max-width: 1120px;
      aspect-ratio: 16 / 9;
      background: #0D1218;
      border: 1px solid #25303C;
      border-radius: 14px;
      overflow: hidden;
      touch-action: none;
      cursor: crosshair;
      box-shadow: 0 20px 60px rgba(0,0,0,0.65);
    }
    #screenImg {
      width: 100%;
      height: 100%;
      object-fit: contain;
      display: block;
      pointer-events: none;
    }
    .ripple {
      position: absolute;
      width: 28px;
      height: 28px;
      margin-left: -14px;
      margin-top: -14px;
      border-radius: 50%;
      border: 2px solid #4CD4A4;
      background: rgba(76, 212, 164, 0.25);
      pointer-events: none;
      animation: fadeout 450ms ease-out forwards;
    }
    @keyframes fadeout {
      from { transform: scale(0.7); opacity: 1; }
      to { transform: scale(1.8); opacity: 0; }
    }
  </style>
</head>
<body>
  <div class="bar">
    <div class="status">
      <div id="dot" class="dot"></div>
      <span id="statusText">Connecting...</span>
    </div>
    <div class="actions">
      <div id="camButtons" class="actions"></div>
      <button class="primary" id="btnHoldSettings">Hold for Settings</button>
      <button onclick="sendKey('F')">Backlight</button>
    </div>
  </div>
  <div id="stage" class="stage">
    <img id="screenImg" alt="Terrapin screen">
  </div>
  <script>
    const stage = document.getElementById("stage");
    const img = document.getElementById("screenImg");
    const dot = document.getElementById("dot");
    const statusText = document.getElementById("statusText");
    const camButtons = document.getElementById("camButtons");

    let refreshTimer = null;
    let loading = false;
    let lastStateSig = "";

    async function fetchState() {
      try {
        const res = await fetch("/api/state?t=" + Date.now(), { cache: "no-store" });
        if (!res.ok) return;
        const st = await res.json();
        const sig = JSON.stringify(st);
        if (sig === lastStateSig) return;
        lastStateSig = sig;
        camButtons.innerHTML = "";
        const cams = Array.isArray(st.cameras) ? st.cameras : [];
        cams.forEach((c) => {
          const btn = document.createElement("button");
          if (c.index === st.activeIndex) btn.className = "cam-active";
          btn.title = c.detail || c.name || "";
          const label = document.createElement("span");
          label.textContent = c.title || c.name || ("Camera " + (c.index + 1));
          btn.appendChild(label);
          if (c.detail) {
            const sub = document.createElement("span");
            sub.className = "sub";
            sub.textContent = c.detail;
            btn.appendChild(sub);
          }
          btn.addEventListener("click", () => selectCamera(c.index));
          camButtons.appendChild(btn);
        });
      } catch (e) {}
    }

    async function selectCamera(index) {
      try {
        await fetch("/api/camera", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ index })
        });
        setTimeout(() => { fetchState(); fetchFrame(); }, 180);
      } catch (e) {}
    }

    async function fetchFrame() {
      if (loading) return;
      loading = true;
      try {
        const res = await fetch("/api/screen.jpg?t=" + Date.now(), { cache: "no-store" });
        if (res.status === 200) {
          const blob = await res.blob();
          const url = URL.createObjectURL(blob);
          const prev = img.dataset.objUrl;
          img.src = url;
          img.dataset.objUrl = url;
          if (prev) URL.revokeObjectURL(prev);
          dot.classList.remove("stale");
          statusText.textContent = "Live · 3 FPS · " + new Date().toLocaleTimeString();
        } else if (res.status === 204) {
          statusText.textContent = "Waiting for first frame...";
          loading = false;
          scheduleNext(200);
          return;
        } else {
          dot.classList.add("stale");
          statusText.textContent = "HTTP " + res.status;
        }
      } catch (e) {
        dot.classList.add("stale");
        statusText.textContent = "Disconnected";
      }
      loading = false;
      scheduleNext(330);
    }

    function scheduleNext(ms) {
      if (refreshTimer) clearTimeout(refreshTimer);
      refreshTimer = setTimeout(fetchFrame, ms);
    }

    function showRipple(clientX, clientY) {
      const rect = stage.getBoundingClientRect();
      const el = document.createElement("div");
      el.className = "ripple";
      el.style.left = (clientX - rect.left) + "px";
      el.style.top = (clientY - rect.top) + "px";
      stage.appendChild(el);
      setTimeout(() => el.remove(), 460);
    }

    function normCoords(e) {
      const rect = stage.getBoundingClientRect();
      return {
        x: Math.max(0, Math.min(1, (e.clientX - rect.left) / rect.width)),
        y: Math.max(0, Math.min(1, (e.clientY - rect.top) / rect.height))
      };
    }

    async function sendPointer(action, x, y) {
      try {
        await fetch("/api/pointer", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ action, x, y })
        });
      } catch (e) {}
    }

    async function sendKey(key) {
      try {
        await fetch("/api/key", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ key })
        });
        scheduleNext(180);
      } catch (e) {}
    }

    let isDown = false;
    let lastMove = 0;

    stage.addEventListener("pointerdown", (e) => {
      e.preventDefault();
      stage.setPointerCapture(e.pointerId);
      isDown = true;
      const p = normCoords(e);
      showRipple(e.clientX, e.clientY);
      sendPointer("press", p.x, p.y);
    });

    stage.addEventListener("pointermove", (e) => {
      if (!isDown) return;
      const now = Date.now();
      if (now - lastMove < 60) return;
      lastMove = now;
      const p = normCoords(e);
      sendPointer("move", p.x, p.y);
    });

    function endPointer(e) {
      if (!isDown) return;
      isDown = false;
      const p = normCoords(e);
      sendPointer("release", p.x, p.y);
      scheduleNext(180);
    }
    stage.addEventListener("pointerup", endPointer);
    stage.addEventListener("pointercancel", endPointer);

    document.getElementById("btnHoldSettings").addEventListener("click", async () => {
      await sendPointer("press", 0.5, 0.5);
      setTimeout(async () => {
        await sendPointer("release", 0.5, 0.5);
        scheduleNext(180);
      }, 900);
    });

    fetchState();
    setInterval(fetchState, 2500);
    fetchFrame();
  </script>
</body>
</html>)html", "text/html");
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
        res.set_content("{\"ok\":true}", "application/json");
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
        res.set_content("{\"ok\":true}", "application/json");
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
        res.set_content("{\"ok\":true}", "application/json");
    });

    m_server->listen("0.0.0.0", 8080);
}
