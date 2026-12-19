#include "web.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>

#include <QBuffer>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQuickItemGrabResult>
#include <QSettings>
#include <QUrl>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "../httplib.h"
#include "../util.hpp"
#include "../sensors/sensors.hpp"
#include "../streaming/go2rtc_client.hpp"
#include "../streaming/maskmanager.hpp"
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
    m_startedMs = nowMs();
    m_enforceIngress = !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
    m_headless = m_enforceIngress || qEnvironmentVariableIntValue("TERRAPIN_HEADLESS") != 0;
    int envPort = qEnvironmentVariableIntValue("TERRAPIN_WEB_PORT");
    m_port = (envPort > 0) ? envPort : (m_enforceIngress ? 8099 : 8080);
    int envWsPort = qEnvironmentVariableIntValue("TERRAPIN_WS_PORT");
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
        loadBreakingNews();
        loadChannelOverlays();
        refreshStateCache();

        if (!qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty()) {
            m_diagNam = new QNetworkAccessManager(m_window);
            QTimer *diagTimer = new QTimer(m_window);
            m_diagPubTimer = diagTimer;
            diagTimer->setSingleShot(false);
            diagTimer->setInterval(10000);
            QObject::connect(diagTimer, &QTimer::timeout, m_window, [this]() {
                if (m_running.load()) {
                    publishDiagnosticsToHa();
                }
            });
            diagTimer->start();
            QTimer::singleShot(3000, m_window, [this]() {
                if (m_running.load()) {
                    publishDiagnosticsToHa();
                }
            });
        }
    }, Qt::QueuedConnection);
}

static QString sanitizeBnStyle(const QString &s) {
    const QString v = s.trimmed().toLower();
    if (v == QStringLiteral("glass") || v == QStringLiteral("alert") ||
        v == QStringLiteral("classic") || v == QStringLiteral("occasion")) {
        return v;
    }
    return QStringLiteral("breaking");
}

static QString sanitizeBnIcon(const QString &s) {
    const QString v = s.trimmed().toLower();
    if (v == QStringLiteral("clover") || v == QStringLiteral("lettuce") ||
        v == QStringLiteral("cactus") || v == QStringLiteral("hibiscus") ||
        v == QStringLiteral("tortoise") || v == QStringLiteral("sun") ||
        v == QStringLiteral("bath") || v == QStringLiteral("moon") ||
        v == QStringLiteral("strawberry")) {
        return v;
    }
    return QStringLiteral("hibiscus");
}

static QString sanitizeBnPosition(const QString &p) {
    const QString v = p.trimmed().toLower();
    if (v == QStringLiteral("top-full") || v == QStringLiteral("top-left") ||
        v == QStringLiteral("top-center") || v == QStringLiteral("top-right") ||
        v == QStringLiteral("mid-left") || v == QStringLiteral("mid-right") ||
        v == QStringLiteral("bottom-left") || v == QStringLiteral("bottom-center") ||
        v == QStringLiteral("bottom-right")) {
        return v;
    }
    return QStringLiteral("bottom-full");
}

static QString sanitizeBnSize(const QString &s) {
    const QString v = s.trimmed().toLower();
    if (v == QStringLiteral("small") || v == QStringLiteral("large")) {
        return v;
    }
    return QStringLiteral("normal");
}

static bool overlayZonesConflict(const QString &a, const QString &b) {
    if (a.isEmpty() || b.isEmpty()) {
        return false;
    }
    if (a == b) {
        return true;
    }
    auto isTopRow = [](const QString &z) {
        return z == QStringLiteral("top-left") || z == QStringLiteral("top-center") || z == QStringLiteral("top-right");
    };
    auto isBottomRow = [](const QString &z) {
        return z == QStringLiteral("bottom-left") || z == QStringLiteral("bottom-center") || z == QStringLiteral("bottom-right");
    };
    if ((a == QStringLiteral("top-full") && isTopRow(b)) || (b == QStringLiteral("top-full") && isTopRow(a))) {
        return true;
    }
    if ((a == QStringLiteral("bottom-full") && isBottomRow(b)) || (b == QStringLiteral("bottom-full") && isBottomRow(a))) {
        return true;
    }
    return false;
}

static QString prettyZoneLabel(const QString &z) {
    if (z == QStringLiteral("top-left")) return QStringLiteral("Top-Left");
    if (z == QStringLiteral("top-center")) return QStringLiteral("Top-Center");
    if (z == QStringLiteral("top-right")) return QStringLiteral("Top-Right");
    if (z == QStringLiteral("mid-left")) return QStringLiteral("Mid-Left");
    if (z == QStringLiteral("mid-right")) return QStringLiteral("Mid-Right");
    if (z == QStringLiteral("bottom-left")) return QStringLiteral("Bottom-Left");
    if (z == QStringLiteral("bottom-center")) return QStringLiteral("Bottom-Center");
    if (z == QStringLiteral("bottom-right")) return QStringLiteral("Bottom-Right");
    if (z == QStringLiteral("top-full")) return QStringLiteral("Top Full-Width");
    if (z == QStringLiteral("bottom-full")) return QStringLiteral("Bottom Full-Width");
    return z;
}

void Web::loadBreakingNews() {
    QSettings qs;
    m_bnEnabled = qs.value(QStringLiteral("breakingNews/enabled"), false).toBool();
    m_bnStyle = sanitizeBnStyle(qs.value(QStringLiteral("breakingNews/style"), QStringLiteral("breaking")).toString());
    m_bnIcon = sanitizeBnIcon(qs.value(QStringLiteral("breakingNews/icon"), QStringLiteral("hibiscus")).toString());
    m_bnSize = sanitizeBnSize(qs.value(QStringLiteral("breakingNews/size"), QStringLiteral("normal")).toString());
    if (m_appSettings && !qs.contains(QStringLiteral("avoidTortoiseOverlays")) &&
        qs.value(QStringLiteral("breakingNews/avoidTortoise"), false).toBool()) {
        m_appSettings->setProperty("avoidTortoiseOverlays", true);
    }
    m_bnKicker = qs.value(QStringLiteral("breakingNews/kicker"), QStringLiteral("BREAKING NEWS")).toString().trimmed();
    m_bnHeadline = qs.value(QStringLiteral("breakingNews/headline"), QString()).toString().trimmed();
    m_bnSubline = qs.value(QStringLiteral("breakingNews/subline"), QString()).toString().trimmed();
    m_bnDefaultPosition = sanitizeBnPosition(qs.value(QStringLiteral("breakingNews/defaultPosition"), QStringLiteral("bottom-full")).toString());
    m_bnDurationMinutes = qs.value(QStringLiteral("breakingNews/durationMinutes"), 0).toInt();
    m_bnExpiresAtEpochMs = qs.value(QStringLiteral("breakingNews/expiresAtMs"), 0).toLongLong();

    m_bnCameraPositions.clear();
    const QByteArray rawPos = qs.value(QStringLiteral("breakingNews/cameraPositions")).toByteArray();
    if (!rawPos.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(rawPos);
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
                if (!it.key().isEmpty()) {
                    if (it.value().isString()) {
                        m_bnCameraPositions.insert(it.key(), sanitizeBnPosition(it.value().toString()));
                    } else if (it.value().isObject()) {
                        m_bnCameraPositions.insert(it.key(), sanitizeBnPosition(it.value().toObject().value(QStringLiteral("mode")).toString()));
                    }
                }
            }
        }
    }

    m_bnHistory.clear();
    const bool initialized = qs.value(QStringLiteral("breakingNews/historyInitialized"), false).toBool();
    const QByteArray rawHist = qs.value(QStringLiteral("breakingNews/history")).toByteArray();
    auto hasHeadline = [this](const QString &h) {
        for (const auto &it : m_bnHistory) {
            if (it.headline.compare(h, Qt::CaseInsensitive) == 0) return true;
        }
        return false;
    };
    if (!rawHist.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(rawHist);
        if (doc.isArray()) {
            for (const QJsonValue &v : doc.array()) {
                BreakingNewsItem item;
                if (v.isObject()) {
                    QJsonObject o = v.toObject();
                    item.headline = o.value("headline").toString().trimmed();
                    item.kicker = o.value("kicker").toString().trimmed();
                    item.subline = o.value("subline").toString().trimmed();
                    item.style = sanitizeBnStyle(o.value("style").toString(QStringLiteral("breaking")));
                    item.icon = sanitizeBnIcon(o.value("icon").toString(QStringLiteral("hibiscus")));
                } else if (v.isString()) {
                    item.headline = v.toString().trimmed();
                    item.style = QStringLiteral("breaking");
                    item.icon = QStringLiteral("hibiscus");
                }
                if (!item.headline.isEmpty() && !hasHeadline(item.headline)) {
                    m_bnHistory.append(item);
                }
            }
        }
    }
    if (!initialized) {
        static const char *kDefaultHeadlines[] = {
            "Local Tortoise Takes Nap",
            "Local Tortoise Has Food Delivered",
            "Local Tortoise Takes Bath",
            "Local Tortoise Takes Vacation",
            "Local Tortoise Enjoys The Heat",
            "Pickle went outside to play"
        };
        for (const char *h : kDefaultHeadlines) {
            QString s = QString::fromLatin1(h);
            if (!hasHeadline(s)) {
                m_bnHistory.append(BreakingNewsItem{s, QStringLiteral("BREAKING NEWS"), QString(), QStringLiteral("breaking"), QStringLiteral("tortoise")});
            }
        }
        qs.setValue(QStringLiteral("breakingNews/historyInitialized"), true);
        saveBreakingNews();
    }

    const int64_t nowEpoch = QDateTime::currentMSecsSinceEpoch();
    if (m_bnEnabled && (m_bnHeadline.isEmpty() || (m_bnExpiresAtEpochMs > 0 && nowEpoch >= m_bnExpiresAtEpochMs))) {
        m_bnEnabled = false;
        m_bnExpiresAtEpochMs = 0;
        saveBreakingNews();
    }
    applyBreakingNewsToQml();
}

void Web::saveBreakingNews() const {
    QSettings qs;
    qs.setValue(QStringLiteral("breakingNews/enabled"), m_bnEnabled);
    qs.setValue(QStringLiteral("breakingNews/style"), m_bnStyle);
    qs.setValue(QStringLiteral("breakingNews/icon"), m_bnIcon);
    qs.setValue(QStringLiteral("breakingNews/size"), m_bnSize);
    qs.setValue(QStringLiteral("breakingNews/kicker"), m_bnKicker);
    qs.setValue(QStringLiteral("breakingNews/headline"), m_bnHeadline);
    qs.setValue(QStringLiteral("breakingNews/subline"), m_bnSubline);
    qs.setValue(QStringLiteral("breakingNews/defaultPosition"), m_bnDefaultPosition);
    qs.setValue(QStringLiteral("breakingNews/cameraPositions"),
                QJsonDocument(QJsonObject::fromVariantMap(m_bnCameraPositions)).toJson(QJsonDocument::Compact));
    qs.setValue(QStringLiteral("breakingNews/durationMinutes"), m_bnDurationMinutes);
    qs.setValue(QStringLiteral("breakingNews/expiresAtMs"), static_cast<qint64>(m_bnExpiresAtEpochMs));
    QJsonArray arr;
    for (const auto &it : m_bnHistory) {
        QJsonObject o;
        o.insert("headline", it.headline);
        o.insert("kicker", it.kicker);
        o.insert("subline", it.subline);
        o.insert("style", it.style);
        o.insert("icon", it.icon);
        arr.append(o);
    }
    qs.setValue(QStringLiteral("breakingNews/history"), QJsonDocument(arr).toJson(QJsonDocument::Compact));
    qs.setValue(QStringLiteral("breakingNews/historyInitialized"), true);
    qs.sync();
}

void Web::applyBreakingNewsToQml() {
    if (!m_window) {
        return;
    }
    QVariantMap cfg;
    cfg.insert(QStringLiteral("enabled"), m_bnEnabled);
    cfg.insert(QStringLiteral("style"), m_bnStyle);
    cfg.insert(QStringLiteral("icon"), m_bnIcon);
    cfg.insert(QStringLiteral("size"), m_bnSize);
    cfg.insert(QStringLiteral("kicker"), m_bnKicker);
    cfg.insert(QStringLiteral("headline"), m_bnHeadline);
    cfg.insert(QStringLiteral("subline"), m_bnSubline);
    cfg.insert(QStringLiteral("defaultPosition"), m_bnDefaultPosition);
    cfg.insert(QStringLiteral("cameraPositions"), m_bnCameraPositions);
    cfg.insert(QStringLiteral("expiresAtMs"), static_cast<double>(m_bnExpiresAtEpochMs));
    QMetaObject::invokeMethod(m_window, "applyBreakingNews", Qt::DirectConnection,
                              Q_ARG(QVariant, QVariant::fromValue(cfg)));
}

void Web::checkBreakingNewsExpiry() {
    if (!m_bnEnabled || m_bnExpiresAtEpochMs <= 0) {
        return;
    }
    if (QDateTime::currentMSecsSinceEpoch() >= m_bnExpiresAtEpochMs) {
        m_bnEnabled = false;
        m_bnExpiresAtEpochMs = 0;
        saveBreakingNews();
        applyBreakingNewsToQml();
        refreshStateCache();
        requestGrab();
    }
}

QJsonObject Web::buildBreakingNewsJson() const {
    QJsonObject bn;
    bn.insert("enabled", m_bnEnabled);
    bn.insert("style", m_bnStyle);
    bn.insert("icon", m_bnIcon);
    bn.insert("size", m_bnSize);
    bn.insert("kicker", m_bnKicker);
    bn.insert("headline", m_bnHeadline);
    bn.insert("subline", m_bnSubline);
    bn.insert("defaultPosition", m_bnDefaultPosition);
    bn.insert("cameraPositions", QJsonObject::fromVariantMap(m_bnCameraPositions));
    bn.insert("durationMinutes", m_bnDurationMinutes);
    bn.insert("expiresAtMs", static_cast<qint64>(m_bnExpiresAtEpochMs));
    int64_t remSec = 0;
    if (m_bnEnabled && m_bnExpiresAtEpochMs > 0) {
        remSec = std::max<int64_t>(0, (m_bnExpiresAtEpochMs - QDateTime::currentMSecsSinceEpoch()) / 1000);
    }
    bn.insert("remainingSeconds", static_cast<qint64>(remSec));
    QJsonArray hist;
    for (const auto &it : m_bnHistory) {
        QJsonObject o;
        o.insert("headline", it.headline);
        o.insert("kicker", it.kicker);
        o.insert("subline", it.subline);
        o.insert("style", it.style);
        o.insert("icon", it.icon);
        hist.append(o);
    }
    bn.insert("history", hist);
    return bn;
}

static QString sanitizeCorner4(const QString &c, const QString &fallback) {
    const QString v = c.trimmed().toLower();
    if (v == QStringLiteral("top-left") || v == QStringLiteral("top-right") ||
        v == QStringLiteral("mid-left") || v == QStringLiteral("mid-right") ||
        v == QStringLiteral("bottom-left") || v == QStringLiteral("bottom-right")) {
        return v;
    }
    return fallback;
}

static QString sanitizeCountdownPos(const QString &p) {
    const QString v = p.trimmed().toLower();
    if (v == QStringLiteral("top-center") || v == QStringLiteral("top-right") ||
        v == QStringLiteral("mid-left") || v == QStringLiteral("mid-right") ||
        v == QStringLiteral("bottom-left") || v == QStringLiteral("bottom-center") ||
        v == QStringLiteral("bottom-right")) {
        return v;
    }
    return QStringLiteral("top-center");
}

static QString sanitizeTargetTime(const QString &t) {
    const QString s = t.trimmed();
    const QStringList parts = s.split(QLatin1Char(':'));
    if (parts.size() == 2) {
        bool okH = false, okM = false;
        const int hh = parts[0].toInt(&okH);
        const int mm = parts[1].toInt(&okM);
        if (okH && okM && hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59) {
            return QStringLiteral("%1:%2").arg(hh, 2, 10, QLatin1Char('0')).arg(mm, 2, 10, QLatin1Char('0'));
        }
    }
    return QStringLiteral("16:30");
}

static QJsonObject defaultChannelOverlaysJson() {
    QJsonObject root;

    QJsonObject bubble;
    bubble.insert("enabled", false);
    bubble.insert("mode", QStringLiteral("thought"));
    bubble.insert("text", QStringLiteral("Wonder if there's hibiscus today..."));
    bubble.insert("presets", QJsonArray{
        QStringLiteral("Wonder if there's hibiscus today..."),
        QStringLiteral("Just five more minutes of basking..."),
        QStringLiteral("Is that fresh lettuce I hear?"),
        QStringLiteral("Nap time is sacred."),
        QStringLiteral("Plotting my next yard adventure...")
    });
    root.insert("bubble", bubble);

    QJsonObject ticker;
    ticker.insert("enabled", false);
    ticker.insert("badge", QStringLiteral("PICKLE LIVE"));
    ticker.insert("speed", QStringLiteral("normal"));
    ticker.insert("items", QJsonArray{
        QStringLiteral("Sulcata Tortoise · Hatched 2019 · Lives in Texas"),
        QStringLiteral("Thermal cam tracks basking floor & shell temperature live"),
        QStringLiteral("Camera switches automatically when Pickle roams outside"),
        QStringLiteral("Say hi in chat! New viewers welcome")
    });
    root.insert("ticker", ticker);

    QJsonObject bio;
    bio.insert("enabled", false);
    bio.insert("corner", QStringLiteral("bottom-right"));
    bio.insert("cadenceMinutes", 10);
    bio.insert("showSeconds", 20);
    bio.insert("slides", QJsonArray{
        QJsonObject{
            {"kicker", QStringLiteral("MEET THE TORTOISE")},
            {"title", QStringLiteral("Pickle the Sulcata")},
            {"body", QStringLiteral("African Spurred Tortoise (Centrochelys sulcata). Lives in a heated & cooled smart house with a backyard roam.")}
        },
        QJsonObject{
            {"kicker", QStringLiteral("THERMAL CAMERA")},
            {"title", QStringLiteral("Reading the Heat Map")},
            {"body", QStringLiteral("Warm oranges & yellows show basking zones (~85–95°F). Cooler purples show shaded rest spots.")}
        },
        QJsonObject{
            {"kicker", QStringLiteral("SULCATA FACT")},
            {"title", QStringLiteral("3rd Largest Tortoise")},
            {"body", QStringLiteral("Sulcatas can live 70+ years and graze mostly on grasses, weeds, cactus pads, and hibiscus flowers.")}
        }
    });
    root.insert("bio", bio);

    QJsonObject activity;
    activity.insert("enabled", false);
    activity.insert("corner", QStringLiteral("bottom-left"));
    activity.insert("maxItems", 4);
    activity.insert("showHeader", true);
    root.insert("activity", activity);

    QJsonObject countdown;
    countdown.insert("enabled", false);
    countdown.insert("position", QStringLiteral("top-center"));
    countdown.insert("icon", QStringLiteral("lettuce"));
    countdown.insert("label", QStringLiteral("Next Feeding"));
    countdown.insert("targetTime", QStringLiteral("16:30"));
    root.insert("countdown", countdown);

    QJsonObject watermark;
    watermark.insert("enabled", false);
    watermark.insert("corner", QStringLiteral("top-right"));
    watermark.insert("title", QStringLiteral("PICKLE CAM"));
    watermark.insert("subtitle", QStringLiteral("LIVE TORTOISE HABITAT"));
    watermark.insert("showStatus", true);
    root.insert("watermark", watermark);

    return root;
}

static QJsonObject mergeSanitizeChannelOverlays(const QJsonObject &base, const QJsonObject &patch) {
    QJsonObject out = base;

    if (patch.contains("bubble") && patch.value("bubble").isObject()) {
        QJsonObject cur = out.value("bubble").toObject();
        const QJsonObject p = patch.value("bubble").toObject();
        if (p.contains("enabled")) cur.insert("enabled", p.value("enabled").toBool());
        if (p.contains("mode")) {
            const QString m = p.value("mode").toString().trimmed().toLower();
            cur.insert("mode", m == QStringLiteral("speech") ? QStringLiteral("speech") : QStringLiteral("thought"));
        }
        if (p.contains("text")) cur.insert("text", p.value("text").toString().trimmed().left(140));
        if (p.contains("presets") && p.value("presets").isArray()) {
            QJsonArray clean;
            for (const QJsonValue &v : p.value("presets").toArray()) {
                const QString s = v.toString().trimmed().left(140);
                if (!s.isEmpty() && clean.size() < 12) clean.append(s);
            }
            if (!clean.isEmpty()) cur.insert("presets", clean);
        }
        out.insert("bubble", cur);
    }

    if (patch.contains("ticker") && patch.value("ticker").isObject()) {
        QJsonObject cur = out.value("ticker").toObject();
        const QJsonObject p = patch.value("ticker").toObject();
        if (p.contains("enabled")) cur.insert("enabled", p.value("enabled").toBool());
        if (p.contains("badge")) {
            const QString b = p.value("badge").toString().trimmed().left(28);
            cur.insert("badge", b.isEmpty() ? QStringLiteral("PICKLE LIVE") : b);
        }
        if (p.contains("speed")) {
            const QString sp = p.value("speed").toString().trimmed().toLower();
            cur.insert("speed", (sp == QStringLiteral("slow") || sp == QStringLiteral("fast")) ? sp : QStringLiteral("normal"));
        }
        if (p.contains("items") && p.value("items").isArray()) {
            QJsonArray clean;
            for (const QJsonValue &v : p.value("items").toArray()) {
                const QString s = v.toString().trimmed().left(160);
                if (!s.isEmpty() && clean.size() < 16) clean.append(s);
            }
            if (!clean.isEmpty()) cur.insert("items", clean);
        }
        out.insert("ticker", cur);
    }

    if (patch.contains("bio") && patch.value("bio").isObject()) {
        QJsonObject cur = out.value("bio").toObject();
        const QJsonObject p = patch.value("bio").toObject();
        if (p.contains("enabled")) cur.insert("enabled", p.value("enabled").toBool());
        if (p.contains("corner")) cur.insert("corner", sanitizeCorner4(p.value("corner").toString(), QStringLiteral("bottom-right")));
        if (p.contains("cadenceMinutes")) cur.insert("cadenceMinutes", std::max(0, std::min(60, p.value("cadenceMinutes").toInt(10))));
        if (p.contains("showSeconds")) cur.insert("showSeconds", std::max(5, std::min(120, p.value("showSeconds").toInt(20))));
        if (p.contains("slides") && p.value("slides").isArray()) {
            QJsonArray clean;
            for (const QJsonValue &v : p.value("slides").toArray()) {
                if (!v.isObject()) continue;
                const QJsonObject so = v.toObject();
                const QString title = so.value("title").toString().trimmed().left(60);
                const QString body = so.value("body").toString().trimmed().left(220);
                if (title.isEmpty() && body.isEmpty()) continue;
                QJsonObject c;
                c.insert("kicker", so.value("kicker").toString().trimmed().left(32));
                c.insert("title", title);
                c.insert("body", body);
                clean.append(c);
                if (clean.size() >= 100) break;
            }
            if (!clean.isEmpty()) cur.insert("slides", clean);
        }
        out.insert("bio", cur);
    }

    if (patch.contains("activity") && patch.value("activity").isObject()) {
        QJsonObject cur = out.value("activity").toObject();
        const QJsonObject p = patch.value("activity").toObject();
        if (p.contains("enabled")) cur.insert("enabled", p.value("enabled").toBool());
        if (p.contains("corner")) cur.insert("corner", sanitizeCorner4(p.value("corner").toString(), QStringLiteral("bottom-left")));
        if (p.contains("maxItems")) cur.insert("maxItems", std::max(2, std::min(6, p.value("maxItems").toInt(4))));
        if (p.contains("showHeader")) cur.insert("showHeader", p.value("showHeader").toBool());
        out.insert("activity", cur);
    }

    if (patch.contains("countdown") && patch.value("countdown").isObject()) {
        QJsonObject cur = out.value("countdown").toObject();
        const QJsonObject p = patch.value("countdown").toObject();
        if (p.contains("enabled")) cur.insert("enabled", p.value("enabled").toBool());
        if (p.contains("position")) cur.insert("position", sanitizeCountdownPos(p.value("position").toString()));
        if (p.contains("icon")) cur.insert("icon", sanitizeBnIcon(p.value("icon").toString()));
        if (p.contains("label")) {
            const QString lbl = p.value("label").toString().trimmed().left(40);
            cur.insert("label", lbl.isEmpty() ? QStringLiteral("Next Event") : lbl);
        }
        if (p.contains("targetTime")) cur.insert("targetTime", sanitizeTargetTime(p.value("targetTime").toString()));
        out.insert("countdown", cur);
    }

    if (patch.contains("watermark") && patch.value("watermark").isObject()) {
        QJsonObject cur = out.value("watermark").toObject();
        const QJsonObject p = patch.value("watermark").toObject();
        if (p.contains("enabled")) cur.insert("enabled", p.value("enabled").toBool());
        if (p.contains("corner")) cur.insert("corner", sanitizeCorner4(p.value("corner").toString(), QStringLiteral("top-right")));
        if (p.contains("title")) {
            const QString t = p.value("title").toString().trimmed().left(36);
            cur.insert("title", t.isEmpty() ? QStringLiteral("PICKLE CAM") : t);
        }
        if (p.contains("subtitle")) cur.insert("subtitle", p.value("subtitle").toString().trimmed().left(48));
        if (p.contains("showStatus")) cur.insert("showStatus", p.value("showStatus").toBool());
        out.insert("watermark", cur);
    }

    return out;
}

void Web::loadChannelOverlays() {
    m_channelOverlays = defaultChannelOverlaysJson();
    QSettings qs;
    const QByteArray raw = qs.value(QStringLiteral("channelOverlays/json")).toByteArray();
    if (!raw.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject()) {
            m_channelOverlays = mergeSanitizeChannelOverlays(m_channelOverlays, doc.object());
        }
    }
    applyChannelOverlaysToQml();
}

void Web::saveChannelOverlays() const {
    QSettings qs;
    qs.setValue(QStringLiteral("channelOverlays/json"),
                QJsonDocument(m_channelOverlays).toJson(QJsonDocument::Compact));
    qs.sync();
}

void Web::applyChannelOverlaysToQml() {
    if (!m_window) {
        return;
    }
    QMetaObject::invokeMethod(m_window, "applyChannelOverlays", Qt::DirectConnection,
                              Q_ARG(QVariant, QVariant::fromValue(m_channelOverlays.toVariantMap())));
}

QJsonObject Web::buildChannelOverlaysJson() const {
    return m_channelOverlays;
}

QString Web::findOverlayZoneConflict(const QString &excludeKey,
                                     const QString &desiredZone,
                                     const QString &cameraKey,
                                     const QJsonObject *candidateWidgets) const {
    if (desiredZone.isEmpty()) {
        return {};
    }
    QString camKey = cameraKey.trimmed();
    if (camKey.isEmpty() && m_window) {
        camKey = m_window->property("activeCameraKey").toString().trimmed();
    }

    if (excludeKey != QStringLiteral("hud")) {
        const bool hudOn = !m_appSettings || m_appSettings->property("showEnvironmentalOverlay").toBool();
        if (hudOn && overlayZonesConflict(desiredZone, QStringLiteral("top-left"))) {
            return QStringLiteral("%1 is occupied by Habitat HUD").arg(prettyZoneLabel(desiredZone));
        }
    }

    if (excludeKey != QStringLiteral("pip") && m_go2rtc && !camKey.isEmpty()) {
        const QVariantMap pip = m_go2rtc->pipConfigFor(camKey);
        const bool pipOn = pip.value("enabled").toBool() && !pip.value("sourceStream").toString().trimmed().isEmpty();
        const QString pipCorner = pip.value("corner").toString().trimmed();
        if (pipOn && overlayZonesConflict(desiredZone, pipCorner)) {
            return QStringLiteral("%1 is occupied by PiP overlay").arg(prettyZoneLabel(desiredZone));
        }
    }

    if (excludeKey != QStringLiteral("banner") && m_bnEnabled) {
        const QString bnPos = (!camKey.isEmpty() && m_bnCameraPositions.contains(camKey))
            ? m_bnCameraPositions.value(camKey).toString()
            : m_bnDefaultPosition;
        if (overlayZonesConflict(desiredZone, bnPos)) {
            return QStringLiteral("%1 is occupied by Banner").arg(prettyZoneLabel(desiredZone));
        }
    }

    const QJsonObject &co = candidateWidgets ? *candidateWidgets : m_channelOverlays;
    struct WidgetSlot {
        const char *key;
        const char *posField;
        const char *label;
    };
    static const WidgetSlot kWidgets[] = {
        { "bio", "corner", "Fact Card" },
        { "activity", "corner", "Activity Log" },
        { "countdown", "position", "Countdown" },
        { "watermark", "corner", "Watermark" },
    };
    for (const auto &ws : kWidgets) {
        const QString k = QLatin1String(ws.key);
        if (excludeKey == k) continue;
        const QJsonObject wObj = co.value(k).toObject();
        if (!wObj.value("enabled").toBool()) continue;
        const QString wPos = wObj.value(QLatin1String(ws.posField)).toString().trimmed();
        if (!wPos.isEmpty() && overlayZonesConflict(desiredZone, wPos)) {
            return QStringLiteral("%1 is occupied by %2").arg(prettyZoneLabel(desiredZone), QLatin1String(ws.label));
        }
    }

    return {};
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
            QVariantMap pip = m_go2rtc->pipConfigFor(name);
            bool pipOn = pip.value("enabled").toBool() && !pip.value("sourceStream").toString().isEmpty();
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
    int64_t updatedMs = m_screenUpdatedMs.load();
    root.insert("screenAgeMs", updatedMs > 0 ? static_cast<qint64>(std::max<int64_t>(0, nowMs() - updatedMs)) : -1);
    if (m_sensors) {
        int connState = m_sensors->property("connectionState").toInt();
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
    root.insert("avoidTortoiseOverlays", m_appSettings ? m_appSettings->property("avoidTortoiseOverlays").toBool() : false);
    root.insert("breakingNews", buildBreakingNewsJson());
    root.insert("channelOverlays", buildChannelOverlaysJson());

    if (m_go2rtc) {
        {
            std::lock_guard<std::mutex> lock(m_rawFrameMutex);
            m_cachedGo2rtcHost = m_go2rtc->host();
            m_cachedGo2rtcApiPort = m_go2rtc->apiPort();
        }
        QJsonArray allArr;
        const QVariantList allList = m_go2rtc->allStreamsInfo();
        for (const QVariant &sv : allList) {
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

    int64_t now = nowMs();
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
    if (m_diagServer) {
        m_diagServer->stop();
    }
    if (m_diagThread.joinable()) {
        m_diagThread.join();
    }

    if (m_window && (m_captureTimer || m_diagPubTimer)) {
        QPointer<QTimer> t = m_captureTimer;
        QPointer<QTimer> dt = m_diagPubTimer;
        QMetaObject::invokeMethod(m_window, [t, dt]() {
            if (t) {
                t->stop();
                t->deleteLater();
            }
            if (dt) {
                dt->stop();
                dt->deleteLater();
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
    bool queued = QMetaObject::invokeMethod(m_window, [fn = std::move(fn), done]() {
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
    QJsonObject out;
    const int64_t now = nowMs();
    out.insert("uptimeSec", static_cast<qint64>(std::max<int64_t>(0, (now - m_startedMs) / 1000)));
    out.insert("headless", m_headless);

    int activeIdx = m_window ? m_window->property("activeCameraIndex").toInt() : -1;
    QString activeKey = m_window ? m_window->property("activeCameraKey").toString() : QString();
    QString activeTitle = activeKey;
    QVariantList cams = m_window ? m_window->property("activeCameras").toList() : QVariantList();
    QJsonArray camArr;
    for (const QVariant &v : cams) {
        QVariantMap m = v.toMap();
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
        if (m_go2rtc && !name.isEmpty()) {
            QVariantMap pip = m_go2rtc->pipConfigFor(name);
            bool pipOn = pip.value("enabled").toBool() && !pip.value("sourceStream").toString().isEmpty();
            c.insert("pipEnabled", pipOn);
            c.insert("pipSummary", pip.value("summary").toString());
        }
        if (m_maskManager && !name.isEmpty()) {
            c.insert("maskEnabled", m_maskManager->isEnabled(name));
        }
        camArr.append(c);
    }
    out.insert("activeIndex", activeIdx);
    out.insert("activeCameraKey", activeKey);
    out.insert("activeCamera", activeTitle);
    QVariant diagCamFps;
    QVariant diagDecInFps;
    QVariant diagDecOutFps;
    if (m_window) {
        QMetaObject::invokeMethod(m_window, "getActiveCameraFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, diagCamFps));
        QMetaObject::invokeMethod(m_window, "getActiveCameraDecInFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, diagDecInFps));
        QMetaObject::invokeMethod(m_window, "getActiveCameraDecOutFps", Qt::DirectConnection, Q_RETURN_ARG(QVariant, diagDecOutFps));
    }
    out.insert("cameraFps", std::round(diagCamFps.toDouble() * 10.0) / 10.0);
    out.insert("cameraDecInFps", std::round(diagDecInFps.toDouble() * 10.0) / 10.0);
    out.insert("cameraDecOutFps", std::round(diagDecOutFps.toDouble() * 10.0) / 10.0);
    out.insert("cameras", camArr);

    int64_t updatedMs = m_screenUpdatedMs.load();
    out.insert("screenSeq", static_cast<qint64>(m_screenSeq.load()));
    out.insert("screenAgeMs", updatedMs > 0 ? static_cast<qint64>(std::max<int64_t>(0, now - updatedMs)) : -1);

    if (m_renderStream) {
        const int w = m_renderStream->outputWidth();
        const int h = m_renderStream->outputHeight();
        const int fps = m_renderStream->outputFramerate();
        out.insert("encoderBackend", m_renderStream->encoderBackend());
        out.insert("encoderZeroCopy", m_renderStream->encoderZeroCopy());
        out.insert("outputWidth", w);
        out.insert("outputHeight", h);
        out.insert("outputFramerate", fps);
        out.insert("outputResolution", (w > 0 && h > 0) ? QStringLiteral("%1x%2@%3").arg(w).arg(h).arg(fps) : QString());
        out.insert("bitrateKbps", m_renderStream->rtmpBitrateKbps());
        out.insert("renderFps", std::round(m_renderStream->measuredRenderFps() * 10.0) / 10.0);
        out.insert("encodeFps", std::round(m_renderStream->measuredEncodeFps() * 10.0) / 10.0);
        out.insert("maxFrameGapMs", static_cast<qint64>(m_renderStream->measuredMaxFrameGapMs()));
        out.insert("droppedBusyFrames", static_cast<qint64>(m_renderStream->droppedBusyFrames()));
        out.insert("nativeFenceActive", m_renderStream->nativeFenceActive());
        out.insert("rtmpEnabled", m_renderStream->rtmpEnabled());
        out.insert("rtmpStatus", m_renderStream->rtmpStatus());
        out.insert("rtmpSending", m_renderStream->rtmpSendingActive());
        out.insert("rtmpStableSec", std::round(m_renderStream->rtmpStableSec() * 10.0) / 10.0);
    }
    if (m_go2rtc) {
        out.insert("go2rtcOnline", m_go2rtc->online());
        out.insert("hwDecodeSummary", m_go2rtc->hwDecodeSummary());
    }
    if (m_sensors) {
        int connState = m_sensors->property("connectionState").toInt();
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

void Web::publishDiagnosticsToHa() {
    if (!m_diagNam || !m_running.load()) {
        return;
    }
    const QString token = qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed();
    if (token.isEmpty()) {
        return;
    }

    QJsonObject d = buildDiagnosticsJson(25);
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

    QPointer<Web> self(this);
    QNetworkReply *reply = m_diagNam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QObject::connect(reply, &QNetworkReply::finished, reply, [self, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            if (self && !self->m_diagPubErrLogged) {
                self->m_diagPubErrLogged = true;
                qWarning(web) << "Failed to publish sensor.terrapin_diagnostics:" << reply->errorString();
            }
        } else if (self) {
            self->m_diagPubErrLogged = false;
        }
        reply->deleteLater();
    });
}

void Web::startDiagServer() {
    if (m_diagPort <= 0 || m_diagServer) {
        return;
    }
    m_diagServer = std::make_unique<httplib::Server>();
    auto sendDiagJson = [](httplib::Response &res, const QJsonObject &obj, int status = 200) {
        res.status = status;
        res.set_header("Cache-Control", "no-store");
        res.set_content(QJsonDocument(obj).toJson(QJsonDocument::Compact).toStdString(), "application/json");
    };
    m_diagServer->Get("/api/health", [sendDiagJson](const httplib::Request &, httplib::Response &res) {
        sendDiagJson(res, QJsonObject{{"ok", true}});
    });
    m_diagServer->Get("/api/diagnostics", [this, sendDiagJson](const httplib::Request &req, httplib::Response &res) {
        int lines = 80;
        if (req.has_param("lines")) {
            lines = std::max(0, std::min(120, std::atoi(req.get_param_value("lines").c_str())));
        }
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildDiagnosticsJson(lines); })) {
            sendDiagJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendDiagJson(res, out);
    });
    m_diagThread = std::thread([this]() {
        qInfo(web) << "Read-only diagnostics server listening on 0.0.0.0:" << m_diagPort;
        m_diagServer->listen("0.0.0.0", m_diagPort);
    });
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
            QVariantMap gm = gv.toMap();
            QJsonObject gObj = QJsonObject::fromVariantMap(gm);
            QString gKey = gm.value("groupKey").toString();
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
        QStringList avail = m_cameraManager->property("availableCameras").toStringList();
        for (int i = 0; i < avail.size(); ++i) {
            QJsonObject lo;
            QString key = QStringLiteral("local_%1").arg(i);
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
        static const char *kMapKeys[] = {
            "houseTempEntity", "houseHumidityEntity", "thermostatEntity", "uvSwitchEntity",
            "fanEntity", "floorTempEntity", "shellTempEntity", "shellValidEntity",
            "houseBoxEntity", "thermalPositionEntity", "thermalCameraInUseEntity",
            "yardTempEntity", "yardHumidityEntity",
            "weatherEntity", "messageEntity",
            "heaterPowerEntity", "heaterSwitchEntity", "lightPowerEntity", "lightSwitchEntity",
            "temperatureEntity", "humidityEntity", "indoorTemperatureEntity", "indoorHumidityEntity"
        };
        for (const char *k : kMapKeys) {
            mapping.insert(QString::fromLatin1(k), m_haSettings->property(k).toString());
        }
        ha.insert("mapping", mapping);
    }
    if (m_sensors) {
        int connState = m_sensors->property("connectionState").toInt();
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
    QString boot = QStringLiteral("<script>window.INGRESS_PATH=%1;window.EMBED_MODE=%2;</script>")
                       .arg(escapedPath, embed ? QStringLiteral("true") : QStringLiteral("false"));
    html.replace(QStringLiteral("<!--TERRAPIN_BOOT-->"), boot);
    html.replace(QStringLiteral("<!--TERRAPIN_CSS-->"),
                 QStringLiteral("<link rel=\"stylesheet\" href=\"%1/style.css\">").arg(cleanPath));
    html.replace(QStringLiteral("<!--TERRAPIN_JS-->"),
                 QStringLiteral("<script src=\"%1/app.js\" defer></script>").arg(cleanPath));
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

    m_server->Get("/style.css", [this](const httplib::Request &, httplib::Response &res) {
        QByteArray data = loadResourceBytes(QStringLiteral(":/web/style.css"));
        res.set_header("Cache-Control", "no-cache");
        res.set_content(data.constData(), data.size(), "text/css; charset=utf-8");
    });

    m_server->Get("/app.js", [this](const httplib::Request &, httplib::Response &res) {
        QByteArray data = loadResourceBytes(QStringLiteral(":/web/app.js"));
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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QJsonObject obj = doc.object();
        QJsonObject out;
        if (!runOnUiThread([&]() {
            if (m_go2rtc) {
                if (obj.contains("host")) m_go2rtc->setHost(obj.value("host").toString());
                if (obj.contains("apiPort")) m_go2rtc->setApiPort(obj.value("apiPort").toInt());
                if (obj.contains("rtspPort")) m_go2rtc->setRtspPort(obj.value("rtspPort").toInt());
                if (obj.contains("minResolutionHeight")) m_go2rtc->setMinResolutionHeight(obj.value("minResolutionHeight").toInt());
                if (obj.contains("decodePolicy")) m_go2rtc->setDecodePolicy(obj.value("decodePolicy").toInt());
                if (obj.contains("setCameraEnabled") && obj.value("setCameraEnabled").isObject()) {
                    QJsonObject s = obj.value("setCameraEnabled").toObject();
                    m_go2rtc->setCameraEnabled(s.value("groupKey").toString(), s.value("enabled").toBool());
                }
                if (obj.contains("selectVariant") && obj.value("selectVariant").isObject()) {
                    QJsonObject s = obj.value("selectVariant").toObject();
                    m_go2rtc->selectCameraVariant(s.value("groupKey").toString(), s.value("streamName").toString());
                }
                if (obj.contains("setCameraTitle") && obj.value("setCameraTitle").isObject()) {
                    QJsonObject s = obj.value("setCameraTitle").toObject();
                    m_go2rtc->setCameraTitle(s.value("groupKey").toString(), s.value("title").toString());
                }
                if (obj.value("refresh").toBool(false)) {
                    m_go2rtc->forceRefresh();
                }
            }
            if (m_appSettings && obj.contains("setLocalCameraEnabled") && obj.value("setLocalCameraEnabled").isObject()) {
                QJsonObject s = obj.value("setLocalCameraEnabled").toObject();
                int idx = s.value("index").toInt(-1);
                if (idx == 0) m_appSettings->setProperty("localCamera0Enabled", s.value("enabled").toBool());
                else if (idx == 1) m_appSettings->setProperty("localCamera1Enabled", s.value("enabled").toBool());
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
        QString camKey = req.has_param("camera") ? QString::fromStdString(req.get_param_value("camera")) : QString();
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildMaskJson(camKey); })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/masks", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QJsonObject obj = doc.object();
        QString camKey = obj.value("cameraKey").toString();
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
        QString camKey = req.has_param("camera") ? QString::fromStdString(req.get_param_value("camera")) : QString();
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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QJsonObject obj = doc.object();
        QString camKey = obj.value("cameraKey").toString().trimmed();
        if (camKey.isEmpty()) {
            sendJson(res, QJsonObject{{"error", "missing cameraKey"}}, 400);
            return;
        }
        QJsonObject out;
        QString conflictErr;
        if (!runOnUiThread([&]() {
            if (m_go2rtc) {
                QVariantMap cur = m_go2rtc->pipConfigFor(camKey);
                const bool wantEnabled = obj.contains("enabled") ? obj.value("enabled").toBool() : cur.value("enabled").toBool();
                const QString wantSource = obj.contains("sourceStream")
                    ? obj.value("sourceStream").toString().trimmed()
                    : cur.value("sourceStream").toString().trimmed();
                const QString wantCorner = obj.contains("corner")
                    ? obj.value("corner").toString().trimmed()
                    : cur.value("corner").toString().trimmed();
                if (wantEnabled && !wantSource.isEmpty() && !wantCorner.isEmpty()) {
                    conflictErr = findOverlayZoneConflict(QStringLiteral("pip"), wantCorner, camKey);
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
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QJsonObject obj = doc.object();
        QJsonObject out;
        if (!runOnUiThread([&]() {
            if (m_appSettings && obj.contains("overlays") && obj.value("overlays").isObject()) {
                QJsonObject ov = obj.value("overlays").toObject();
                if (ov.contains("showTimeOverlay")) m_appSettings->setProperty("showTimeOverlay", ov.value("showTimeOverlay").toBool());
                if (ov.contains("showEnvironmentalOverlay")) m_appSettings->setProperty("showEnvironmentalOverlay", ov.value("showEnvironmentalOverlay").toBool());
                if (ov.contains("showHudHeader")) m_appSettings->setProperty("showHudHeader", ov.value("showHudHeader").toBool());
                if (ov.contains("showYardTitleWeather")) m_appSettings->setProperty("showYardTitleWeather", ov.value("showYardTitleWeather").toBool());
                if (ov.contains("showYardForecast")) m_appSettings->setProperty("showYardForecast", ov.value("showYardForecast").toBool());
                if (ov.contains("showTortoiseTag")) m_appSettings->setProperty("showTortoiseTag", ov.value("showTortoiseTag").toBool());
                if (ov.contains("showTortoiseBox")) m_appSettings->setProperty("showTortoiseBox", ov.value("showTortoiseBox").toBool());
                if (ov.contains("avoidTortoiseOverlays")) m_appSettings->setProperty("avoidTortoiseOverlays", ov.value("avoidTortoiseOverlays").toBool());
                if (ov.contains("showStatsOverlay")) m_appSettings->setProperty("showStatsOverlay", ov.value("showStatsOverlay").toBool());
            }
            if (m_appSettings && obj.contains("alerts") && obj.value("alerts").isObject()) {
                QJsonObject al = obj.value("alerts").toObject();
                if (al.contains("notificationsEnabled")) m_appSettings->setProperty("notificationsEnabled", al.value("notificationsEnabled").toBool());
                if (al.contains("buzzerEnabled")) m_appSettings->setProperty("buzzerEnabled", al.value("buzzerEnabled").toBool());
                static const char *kIntAlertKeys[] = {
                    "temperatureMin", "temperatureMax", "humidityMin", "humidityMax",
                    "heaterPowerMin", "heaterPowerMax", "lightPowerMin", "lightPowerMax"
                };
                for (const char *k : kIntAlertKeys) {
                    if (al.contains(QLatin1String(k))) {
                        m_appSettings->setProperty(k, al.value(QLatin1String(k)).toInt());
                    }
                }
            }
            if (m_reTerminal && obj.contains("display") && obj.value("display").isObject()) {
                QJsonObject d = obj.value("display").toObject();
                if (d.contains("backlightLevel")) {
                    m_reTerminal->setProperty("backlightLevel", d.value("backlightLevel").toInt());
                }
            }
            if (obj.contains("homeassistant") && obj.value("homeassistant").isObject()) {
                QJsonObject ha = obj.value("homeassistant").toObject();
                QSettings qs;
                if (ha.contains("cameraSelectEntity")) {
                    qs.setValue(QStringLiteral("homeassistant/cameraSelectEntity"), ha.value("cameraSelectEntity").toString().trimmed());
                }
                if (ha.contains("url")) {
                    qs.setValue(QStringLiteral("homeassistant/url"), ha.value("url").toString().trimmed());
                }
                if (ha.contains("token")) {
                    QString tok = ha.value("token").toString().trimmed();
                    if (!tok.isEmpty()) {
                        qs.setValue(QStringLiteral("homeassistant/token"), tok);
                    }
                }
                if (m_haSettings) {
                    if (ha.contains("enabled")) m_haSettings->setProperty("enabled", ha.value("enabled").toBool());
                    if (ha.contains("mdns")) m_haSettings->setProperty("mdns", ha.value("mdns").toBool());
                    if (ha.contains("mapping") && ha.value("mapping").isObject()) {
                        QJsonObject mp = ha.value("mapping").toObject();
                        static const char *kMapKeys[] = {
                            "houseTempEntity", "houseHumidityEntity", "thermostatEntity", "uvSwitchEntity",
                            "fanEntity", "floorTempEntity", "shellTempEntity", "shellValidEntity",
                            "houseBoxEntity", "thermalPositionEntity", "thermalCameraInUseEntity",
                            "yardTempEntity", "yardHumidityEntity",
                            "weatherEntity", "messageEntity",
                            "heaterPowerEntity", "heaterSwitchEntity", "lightPowerEntity", "lightSwitchEntity",
                            "temperatureEntity", "humidityEntity", "indoorTemperatureEntity", "indoorHumidityEntity"
                        };
                        for (const char *k : kMapKeys) {
                            if (mp.contains(QLatin1String(k))) {
                                QString v = mp.value(QLatin1String(k)).toString().trimmed();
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
        sendJson(res, out);
    });

    m_server->Get("/api/breaking-news", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonObject out;
        if (!runOnUiThread([&]() {
            checkBreakingNewsExpiry();
            out = buildBreakingNewsJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        sendJson(res, out);
    });

    m_server->Post("/api/breaking-news", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
        if (!doc.isObject()) {
            sendJson(res, QJsonObject{{"error", "invalid body"}}, 400);
            return;
        }
        QJsonObject obj = doc.object();
        QJsonObject out;
        QString err;
        if (!runOnUiThread([&]() {
            if (obj.contains("deleteHistory")) {
                const QString target = obj.value("deleteHistory").toString().trimmed();
                if (!target.isEmpty()) {
                    for (int i = m_bnHistory.size() - 1; i >= 0; --i) {
                        if (m_bnHistory[i].headline.compare(target, Qt::CaseInsensitive) == 0) {
                            m_bnHistory.removeAt(i);
                        }
                    }
                    saveBreakingNews();
                }
            }
            if (obj.value("clearHistory").toBool(false)) {
                m_bnHistory.clear();
                saveBreakingNews();
            }
            bool dirty = false;
            if (obj.contains("style")) {
                m_bnStyle = sanitizeBnStyle(obj.value("style").toString());
                dirty = true;
            }
            if (obj.contains("icon")) {
                m_bnIcon = sanitizeBnIcon(obj.value("icon").toString());
                dirty = true;
            }
            if (obj.contains("size")) {
                m_bnSize = sanitizeBnSize(obj.value("size").toString());
                dirty = true;
            }
            if (obj.contains("kicker")) {
                m_bnKicker = obj.value("kicker").toString().trimmed();
                dirty = true;
            }
            if (obj.contains("subline")) {
                m_bnSubline = obj.value("subline").toString().trimmed();
                dirty = true;
            }
            const bool wantEnabledNow = obj.contains("enabled") ? obj.value("enabled").toBool() : m_bnEnabled;
            if (wantEnabledNow) {
                QString checkCam = obj.value("cameraKey").toString().trimmed();
                if (checkCam.isEmpty() && m_window) {
                    checkCam = m_window->property("activeCameraKey").toString().trimmed();
                }
                QString checkPos = m_bnDefaultPosition;
                if (obj.contains("cameraKey") && obj.contains("position")) {
                    checkPos = sanitizeBnPosition(obj.value("position").toString());
                } else if (obj.contains("defaultPosition")) {
                    checkPos = sanitizeBnPosition(obj.value("defaultPosition").toString());
                } else if (!checkCam.isEmpty() && m_bnCameraPositions.contains(checkCam)) {
                    checkPos = m_bnCameraPositions.value(checkCam).toString();
                }
                err = findOverlayZoneConflict(QStringLiteral("banner"), checkPos, checkCam);
                if (!err.isEmpty()) {
                    out = buildBreakingNewsJson();
                    return;
                }
            }
            if (obj.contains("defaultPosition")) {
                m_bnDefaultPosition = sanitizeBnPosition(obj.value("defaultPosition").toString());
                dirty = true;
            }
            if (obj.contains("cameraKey") && obj.contains("position")) {
                const QString camKey = obj.value("cameraKey").toString().trimmed();
                const QString pos = sanitizeBnPosition(obj.value("position").toString());
                if (!camKey.isEmpty()) {
                    m_bnCameraPositions.insert(camKey, pos);
                } else {
                    m_bnDefaultPosition = pos;
                }
                dirty = true;
            }
            if (obj.contains("enabled") || obj.contains("headline") || obj.contains("durationMinutes")) {
                if (obj.contains("headline")) {
                    m_bnHeadline = obj.value("headline").toString().trimmed();
                }
                if (obj.contains("durationMinutes")) {
                    m_bnDurationMinutes = std::max(0, std::min(1440, obj.value("durationMinutes").toInt(0)));
                }
                const bool wantEnabled = obj.contains("enabled") ? obj.value("enabled").toBool() : m_bnEnabled;
                if (wantEnabled) {
                    if (m_bnHeadline.isEmpty()) {
                        err = QStringLiteral("Headline cannot be empty");
                        out = buildBreakingNewsJson();
                        return;
                    }
                    m_bnEnabled = true;
                    m_bnExpiresAtEpochMs = (m_bnDurationMinutes > 0)
                        ? (QDateTime::currentMSecsSinceEpoch() + static_cast<int64_t>(m_bnDurationMinutes) * 60000LL)
                        : 0;
                    for (int i = m_bnHistory.size() - 1; i >= 0; --i) {
                        if (m_bnHistory[i].headline.compare(m_bnHeadline, Qt::CaseInsensitive) == 0) {
                            m_bnHistory.removeAt(i);
                        }
                    }
                    m_bnHistory.prepend(BreakingNewsItem{m_bnHeadline, m_bnKicker, m_bnSubline, m_bnStyle, m_bnIcon});
                    while (m_bnHistory.size() > 25) {
                        m_bnHistory.removeLast();
                    }
                } else {
                    m_bnEnabled = false;
                    m_bnExpiresAtEpochMs = 0;
                }
                dirty = true;
            }
            if (dirty) {
                saveBreakingNews();
                applyBreakingNewsToQml();
            }
            refreshStateCache();
            scheduleLiveGrab();
            out = buildBreakingNewsJson();
        })) {
            sendJson(res, QJsonObject{{"error", "UI thread timeout"}}, 503);
            return;
        }
        if (!err.isEmpty()) {
            sendJson(res, QJsonObject{{"error", err}}, 400);
            return;
        }
        sendJson(res, out);
    });

    m_server->Get("/api/channel-overlays", [this](const httplib::Request &, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonObject out;
        if (!runOnUiThread([&]() { out = buildChannelOverlaysJson(); })) {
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
        QString conflictErr;
        if (!runOnUiThread([&]() {
            const QJsonObject candidate = mergeSanitizeChannelOverlays(m_channelOverlays, patch);
            const QString activeCam = m_window ? m_window->property("activeCameraKey").toString().trimmed() : QString();
            struct CheckSpec { const char *key; const char *posField; };
            static const CheckSpec kChecks[] = {
                { "bio", "corner" },
                { "activity", "corner" },
                { "countdown", "position" },
                { "watermark", "corner" },
            };
            for (const auto &c : kChecks) {
                const QString k = QLatin1String(c.key);
                if (!patch.contains(k)) continue;
                const QJsonObject wObj = candidate.value(k).toObject();
                if (!wObj.value("enabled").toBool()) continue;
                const QString pos = wObj.value(QLatin1String(c.posField)).toString().trimmed();
                const QString err = findOverlayZoneConflict(k, pos, activeCam, &candidate);
                if (!err.isEmpty()) {
                    conflictErr = err;
                    return;
                }
            }
            m_channelOverlays = candidate;
            saveChannelOverlays();
            applyChannelOverlaysToQml();
            refreshStateCache();
            scheduleLiveGrab();
            out = buildChannelOverlaysJson();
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

    m_server->Get("/api/raw-frame.jpg", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QString src = req.has_param("src") ? QString::fromStdString(req.get_param_value("src")).trimmed() : QString();
        if (src.isEmpty()) {
            res.status = 400;
            return;
        }
        if (src.startsWith(QStringLiteral("rtsp://"), Qt::CaseInsensitive) ||
            src.startsWith(QStringLiteral("rtsps://"), Qt::CaseInsensitive)) {
            QUrl u(src);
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
        QByteArray jpeg(r->body.data(), static_cast<qsizetype>(r->body.size()));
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
            if (obj.contains("output_width")) {
                rs->setOutputWidth(obj.value("output_width").toInt());
            }
            if (obj.contains("output_height")) {
                rs->setOutputHeight(obj.value("output_height").toInt());
            }
            if (obj.contains("output_framerate")) {
                rs->setOutputFramerate(obj.value("output_framerate").toInt());
            }
            if (obj.contains("enabled")) {
                rs->setRtmpEnabled(obj.value("enabled").toBool());
            }
            if (obj.value("restart").toBool(false)) {
                rs->restartRtmp();
            }
            refreshStateCache();
        }, Qt::QueuedConnection);
        sendJson(res, QJsonObject{{"ok", true}});
    });

    m_server->Post("/api/import", [this](const httplib::Request &req, httplib::Response &res) {
        m_lastViewerMs.store(nowMs());
        QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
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
                    QJsonObject r = obj.value("rtmp").toObject();
                    QString url = r.value("url").toString().trimmed();
                    QString key = r.value("streamKey").toString().trimmed();
                    if (key.isEmpty()) key = r.value("stream_key").toString().trimmed();
                    if (url.isEmpty() && r.contains("rtmp_url")) {
                        QString full = r.value("rtmp_url").toString().trimmed();
                        int slash = full.lastIndexOf('/');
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
                    QJsonObject o = obj.value("output").toObject();
                    if (o.contains("output_width")) m_renderStream->setOutputWidth(o.value("output_width").toInt());
                    if (o.contains("output_height")) m_renderStream->setOutputHeight(o.value("output_height").toInt());
                    if (o.contains("output_framerate")) m_renderStream->setOutputFramerate(o.value("output_framerate").toInt());
                    if (o.contains("video_bitrate_kbps")) m_renderStream->setRtmpBitrateKbps(o.value("video_bitrate_kbps").toInt());
                    imported.append(QStringLiteral("output resolution & bitrate"));
                }
            }

            if (obj.contains("homeassistant") && obj.value("homeassistant").isObject()) {
                QJsonObject ha = obj.value("homeassistant").toObject();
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
                const QJsonArray arr = obj.value("streams").toArray();
                for (const QJsonValue &sv : arr) {
                    if (!sv.isObject()) continue;
                    QJsonObject so = sv.toObject();
                    QString title = so.value("stream_name").toString().trimmed();
                    if (title.isEmpty()) title = so.value("name").toString().trimmed();
                    QString urlStr = so.value("stream_url").toString().trimmed();
                    if (urlStr.isEmpty()) urlStr = so.value("url").toString().trimmed();
                    if (urlStr.isEmpty()) continue;

                    QUrl u(urlStr);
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

    startDiagServer();

    qInfo(web) << "Web server listening on 0.0.0.0:" << m_port << "(ingressOnly=" << m_enforceIngress << ")";
    m_server->listen("0.0.0.0", m_port);
}
