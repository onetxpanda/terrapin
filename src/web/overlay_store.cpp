#include "overlay_store.hpp"

#include <algorithm>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QSettings>

Q_DECLARE_LOGGING_CATEGORY(overlayStoreLog)
Q_LOGGING_CATEGORY(overlayStoreLog, "overlays")

namespace {

QString sanitizeCorner4(const QString &c, const QString &fallback) {
    const QString v = c.trimmed().toLower();
    if (v == QStringLiteral("top-left") || v == QStringLiteral("top-right") ||
        v == QStringLiteral("mid-left") || v == QStringLiteral("mid-right") ||
        v == QStringLiteral("bottom-left") || v == QStringLiteral("bottom-right")) {
        return v;
    }
    return fallback;
}

QString sanitizeCountdownPos(const QString &p) {
    const QString v = p.trimmed().toLower();
    if (v == QStringLiteral("top-left") || v == QStringLiteral("top-center") ||
        v == QStringLiteral("top-right") || v == QStringLiteral("mid-left") ||
        v == QStringLiteral("mid-right") || v == QStringLiteral("bottom-left") ||
        v == QStringLiteral("bottom-center") || v == QStringLiteral("bottom-right")) {
        return v;
    }
    return QStringLiteral("top-center");
}

QString sanitizeTargetTime(const QString &t) {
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

} // namespace

OverlayStore::OverlayStore()
    : m_channelOverlays(defaultChannelOverlaysJson())
{
}

QString OverlayStore::storageFilePath() {
    const QString base = qEnvironmentVariable("TERRAPIN_CONFIG_DIR", QStringLiteral("/var/lib")).trimmed();
    const QString root = base.isEmpty() ? QStringLiteral("/var/lib") : base;
    return QDir(root).filePath(QStringLiteral("terrapin/overlays.json"));
}

QString OverlayStore::sanitizeBnStyle(const QString &s) {
    const QString v = s.trimmed().toLower();
    if (v == QStringLiteral("glass") || v == QStringLiteral("alert") ||
        v == QStringLiteral("classic") || v == QStringLiteral("occasion")) {
        return v;
    }
    return QStringLiteral("breaking");
}

QString OverlayStore::sanitizeBnIcon(const QString &s) {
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

QString OverlayStore::sanitizeBnPosition(const QString &p) {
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

QString OverlayStore::sanitizeBnSize(const QString &s) {
    const QString v = s.trimmed().toLower();
    if (v == QStringLiteral("small") || v == QStringLiteral("large")) {
        return v;
    }
    return QStringLiteral("normal");
}

QString OverlayStore::sanitizeHudCorner(const QString &c) {
    return sanitizeCorner4(c, QStringLiteral("top-left"));
}

QJsonObject OverlayStore::defaultChannelOverlaysJson() {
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

QJsonObject OverlayStore::mergeSanitizeChannelOverlays(const QJsonObject &base, const QJsonObject &patch) {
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

void OverlayStore::seedDefaultHistoryIfEmpty() {
    if (m_bnHistoryInitialized) {
        return;
    }
    auto hasHeadline = [this](const QString &h) {
        for (const auto &it : m_bnHistory) {
            if (it.headline.compare(h, Qt::CaseInsensitive) == 0) return true;
        }
        return false;
    };
    static const char *kDefaultHeadlines[] = {
        "Local Tortoise Takes Nap",
        "Local Tortoise Has Food Delivered",
        "Local Tortoise Takes Bath",
        "Local Tortoise Takes Vacation",
        "Local Tortoise Enjoys The Heat",
        "Pickle went outside to play"
    };
    for (const char *h : kDefaultHeadlines) {
        const QString s = QString::fromLatin1(h);
        if (!hasHeadline(s)) {
            m_bnHistory.append(BreakingNewsItem{
                s, QStringLiteral("BREAKING NEWS"), QString(),
                QStringLiteral("breaking"), QStringLiteral("tortoise")
            });
        }
    }
    m_bnHistoryInitialized = true;
}

void OverlayStore::loadBreakingNewsFromJson(const QJsonObject &obj) {
    m_bnEnabled = obj.value("enabled").toBool(false);
    m_bnStyle = sanitizeBnStyle(obj.value("style").toString(QStringLiteral("breaking")));
    m_bnIcon = sanitizeBnIcon(obj.value("icon").toString(QStringLiteral("hibiscus")));
    m_bnSize = sanitizeBnSize(obj.value("size").toString(QStringLiteral("normal")));
    m_bnKicker = obj.value("kicker").toString(QStringLiteral("BREAKING NEWS")).trimmed();
    m_bnHeadline = obj.value("headline").toString().trimmed();
    m_bnSubline = obj.value("subline").toString().trimmed();
    m_bnDefaultPosition = sanitizeBnPosition(obj.value("defaultPosition").toString(QStringLiteral("bottom-full")));
    m_bnDurationMinutes = std::max(0, std::min(1440, obj.value("durationMinutes").toInt(0)));
    m_bnExpiresAtEpochMs = static_cast<int64_t>(obj.value("expiresAtMs").toDouble(0.0));
    m_bnHistoryInitialized = obj.value("historyInitialized").toBool(false);

    m_bnCameraPositions.clear();
    if (obj.value("cameraPositions").isObject()) {
        const QJsonObject posObj = obj.value("cameraPositions").toObject();
        for (auto it = posObj.constBegin(); it != posObj.constEnd(); ++it) {
            if (it.key().isEmpty()) continue;
            if (it.value().isString()) {
                m_bnCameraPositions.insert(it.key(), sanitizeBnPosition(it.value().toString()));
            } else if (it.value().isObject()) {
                m_bnCameraPositions.insert(it.key(), sanitizeBnPosition(it.value().toObject().value(QStringLiteral("mode")).toString()));
            }
        }
    }

    m_bnHistory.clear();
    auto hasHeadline = [this](const QString &h) {
        for (const auto &it : m_bnHistory) {
            if (it.headline.compare(h, Qt::CaseInsensitive) == 0) return true;
        }
        return false;
    };
    if (obj.value("history").isArray()) {
        for (const QJsonValue &v : obj.value("history").toArray()) {
            BreakingNewsItem item;
            if (v.isObject()) {
                const QJsonObject o = v.toObject();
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
    seedDefaultHistoryIfEmpty();
}

bool OverlayStore::loadFromJsonFile(const QString &path) {
    QFile f(path);
    if (!f.exists()) {
        return false;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning(overlayStoreLog) << "Failed to open overlay store" << path << ":" << f.errorString();
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        qWarning(overlayStoreLog) << "Invalid JSON in overlay store" << path;
        return false;
    }
    const QJsonObject root = doc.object();
    m_channelOverlays = defaultChannelOverlaysJson();
    if (root.value("channelOverlays").isObject()) {
        m_channelOverlays = mergeSanitizeChannelOverlays(m_channelOverlays, root.value("channelOverlays").toObject());
    }
    if (root.value("breakingNews").isObject()) {
        loadBreakingNewsFromJson(root.value("breakingNews").toObject());
    } else {
        seedDefaultHistoryIfEmpty();
    }
    qInfo(overlayStoreLog) << "Loaded overlay config from" << path;
    return true;
}

void OverlayStore::loadLegacyFromQSettings(QObject *appSettings) {
    QSettings qs;
    m_bnEnabled = qs.value(QStringLiteral("breakingNews/enabled"), false).toBool();
    m_bnStyle = sanitizeBnStyle(qs.value(QStringLiteral("breakingNews/style"), QStringLiteral("breaking")).toString());
    m_bnIcon = sanitizeBnIcon(qs.value(QStringLiteral("breakingNews/icon"), QStringLiteral("hibiscus")).toString());
    m_bnSize = sanitizeBnSize(qs.value(QStringLiteral("breakingNews/size"), QStringLiteral("normal")).toString());
    m_bnKicker = qs.value(QStringLiteral("breakingNews/kicker"), QStringLiteral("BREAKING NEWS")).toString().trimmed();
    m_bnHeadline = qs.value(QStringLiteral("breakingNews/headline"), QString()).toString().trimmed();
    m_bnSubline = qs.value(QStringLiteral("breakingNews/subline"), QString()).toString().trimmed();
    m_bnDefaultPosition = sanitizeBnPosition(qs.value(QStringLiteral("breakingNews/defaultPosition"), QStringLiteral("bottom-full")).toString());
    m_bnDurationMinutes = qs.value(QStringLiteral("breakingNews/durationMinutes"), 0).toInt();
    m_bnExpiresAtEpochMs = qs.value(QStringLiteral("breakingNews/expiresAtMs"), 0).toLongLong();
    m_bnHistoryInitialized = qs.value(QStringLiteral("breakingNews/historyInitialized"), false).toBool();

    m_bnCameraPositions.clear();
    const QByteArray rawPos = qs.value(QStringLiteral("breakingNews/cameraPositions")).toByteArray();
    if (!rawPos.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(rawPos);
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
                if (it.key().isEmpty()) continue;
                if (it.value().isString()) {
                    m_bnCameraPositions.insert(it.key(), sanitizeBnPosition(it.value().toString()));
                } else if (it.value().isObject()) {
                    m_bnCameraPositions.insert(it.key(), sanitizeBnPosition(it.value().toObject().value(QStringLiteral("mode")).toString()));
                }
            }
        }
    }

    m_bnHistory.clear();
    auto hasHeadline = [this](const QString &h) {
        for (const auto &it : m_bnHistory) {
            if (it.headline.compare(h, Qt::CaseInsensitive) == 0) return true;
        }
        return false;
    };
    const QByteArray rawHist = qs.value(QStringLiteral("breakingNews/history")).toByteArray();
    if (!rawHist.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(rawHist);
        if (doc.isArray()) {
            for (const QJsonValue &v : doc.array()) {
                BreakingNewsItem item;
                if (v.isObject()) {
                    const QJsonObject o = v.toObject();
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
    seedDefaultHistoryIfEmpty();

    m_channelOverlays = defaultChannelOverlaysJson();
    const QByteArray rawCo = qs.value(QStringLiteral("channelOverlays/json")).toByteArray();
    if (!rawCo.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(rawCo);
        if (doc.isObject()) {
            m_channelOverlays = mergeSanitizeChannelOverlays(m_channelOverlays, doc.object());
        }
    }
}

void OverlayStore::load(QObject *appSettings) {
    const QString path = storageFilePath();
    bool needsSave = false;
    if (!loadFromJsonFile(path)) {
        loadLegacyFromQSettings(appSettings);
        needsSave = true;
        qInfo(overlayStoreLog) << "Migrating overlay config from QSettings to" << path;
    }

    // One-time durable migration of legacy breakingNews/avoidTortoise -> avoidTortoiseOverlays.
    // Runs even if overlays.json already exists (recovers installs where QML Settings never flushed).
    if (appSettings) {
        QSettings qs;
        if (!qs.contains(QStringLiteral("avoidTortoiseOverlays")) &&
            qs.value(QStringLiteral("breakingNews/avoidTortoise"), false).toBool()) {
            qs.setValue(QStringLiteral("avoidTortoiseOverlays"), true);
            qs.sync();
            appSettings->setProperty("avoidTortoiseOverlays", true);
            QMetaObject::invokeMethod(appSettings, "sync");
            qInfo(overlayStoreLog) << "Migrated legacy breakingNews/avoidTortoise -> avoidTortoiseOverlays=true";
        }
    }

    const int64_t nowEpoch = QDateTime::currentMSecsSinceEpoch();
    if (m_bnEnabled && (m_bnHeadline.isEmpty() || (m_bnExpiresAtEpochMs > 0 && nowEpoch >= m_bnExpiresAtEpochMs))) {
        m_bnEnabled = false;
        m_bnExpiresAtEpochMs = 0;
        needsSave = true;
    }

    if (needsSave) {
        save();
    }
}

QJsonObject OverlayStore::serializeBreakingNewsForStorage() const {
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
    bn.insert("historyInitialized", true);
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

bool OverlayStore::save() const {
    const QString path = storageFilePath();
    const QFileInfo fi(path);
    QDir().mkpath(fi.absolutePath());

    QJsonObject root;
    root.insert("version", 1);
    root.insert("breakingNews", serializeBreakingNewsForStorage());
    root.insert("channelOverlays", m_channelOverlays);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning(overlayStoreLog) << "Failed to open overlay store for write:" << path << file.errorString();
        return false;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        qWarning(overlayStoreLog) << "Short write to overlay store:" << path;
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        qWarning(overlayStoreLog) << "Failed to commit overlay store:" << path << file.errorString();
        return false;
    }
    return true;
}

bool OverlayStore::checkBreakingNewsExpiry() {
    if (!m_bnEnabled || m_bnExpiresAtEpochMs <= 0) {
        return false;
    }
    if (QDateTime::currentMSecsSinceEpoch() >= m_bnExpiresAtEpochMs) {
        m_bnEnabled = false;
        m_bnExpiresAtEpochMs = 0;
        save();
        return true;
    }
    return false;
}

QString OverlayStore::breakingNewsZoneForCamera(const QString &cameraKey) const {
    const QString cam = cameraKey.trimmed();
    if (!cam.isEmpty() && m_bnCameraPositions.contains(cam)) {
        return m_bnCameraPositions.value(cam).toString();
    }
    return m_bnDefaultPosition;
}

QJsonObject OverlayStore::breakingNewsJson() const {
    QJsonObject bn = serializeBreakingNewsForStorage();
    bn.remove("historyInitialized");
    int64_t remSec = 0;
    if (m_bnEnabled && m_bnExpiresAtEpochMs > 0) {
        remSec = std::max<int64_t>(0, (m_bnExpiresAtEpochMs - QDateTime::currentMSecsSinceEpoch()) / 1000);
    }
    bn.insert("remainingSeconds", static_cast<qint64>(remSec));
    return bn;
}

QVariantMap OverlayStore::breakingNewsQmlMap() const {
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
    return cfg;
}

QList<OverlayLayout::ZoneOccupancy> OverlayStore::zoneOccupancies(
    bool hudOn,
    const QString &hudCorner,
    bool pipOn,
    const QString &pipCorner,
    const QString &cameraKey,
    const QJsonObject *candidateWidgets) const
{
    QList<OverlayLayout::ZoneOccupancy> list;
    list.append({QStringLiteral("hud"), QStringLiteral("Habitat HUD"), sanitizeHudCorner(hudCorner), hudOn});
    list.append({QStringLiteral("pip"), QStringLiteral("PiP overlay"), pipCorner.trimmed(), pipOn});
    list.append({QStringLiteral("banner"), QStringLiteral("Banner"), breakingNewsZoneForCamera(cameraKey), m_bnEnabled});

    const QJsonObject &co = candidateWidgets ? *candidateWidgets : m_channelOverlays;
    struct WidgetSpec {
        const char *key;
        const char *posField;
        const char *label;
    };
    static const WidgetSpec kWidgets[] = {
        {"bio", "corner", "Fact Card"},
        {"activity", "corner", "Activity Log"},
        {"countdown", "position", "Countdown"},
        {"watermark", "corner", "Watermark"},
    };
    for (const auto &ws : kWidgets) {
        const QString k = QLatin1String(ws.key);
        const QJsonObject wObj = co.value(k).toObject();
        list.append({
            k,
            QLatin1String(ws.label),
            wObj.value(QLatin1String(ws.posField)).toString().trimmed(),
            wObj.value("enabled").toBool()
        });
    }
    return list;
}

QString OverlayStore::checkPipConflict(const QString &desiredCorner,
                                       const QString &cameraKey,
                                       bool hudOn,
                                       const QString &hudCorner) const {
    return OverlayLayout::findZoneConflict(
        QStringLiteral("pip"),
        desiredCorner,
        zoneOccupancies(hudOn, hudCorner, false, QString(), cameraKey)
    );
}

QString OverlayStore::checkHudConflict(const QString &desiredCorner,
                                       const QString &cameraKey,
                                       bool pipOn,
                                       const QString &pipCorner) const {
    return OverlayLayout::findZoneConflict(
        QStringLiteral("hud"),
        sanitizeHudCorner(desiredCorner),
        zoneOccupancies(false, QString(), pipOn, pipCorner, cameraKey)
    );
}

bool OverlayStore::updateBreakingNews(const QJsonObject &obj,
                                      const QString &activeCamKey,
                                      bool hudOn,
                                      const QString &hudCorner,
                                      bool pipOn,
                                      const QString &pipCorner,
                                      bool &dirtyOut,
                                      QString &errorOut,
                                      int &httpStatusOut)
{
    dirtyOut = false;
    errorOut.clear();
    httpStatusOut = 200;

    if (obj.contains("deleteHistory")) {
        const QString target = obj.value("deleteHistory").toString().trimmed();
        if (!target.isEmpty()) {
            for (int i = m_bnHistory.size() - 1; i >= 0; --i) {
                if (m_bnHistory[i].headline.compare(target, Qt::CaseInsensitive) == 0) {
                    m_bnHistory.removeAt(i);
                }
            }
            save();
        }
    }
    if (obj.value("clearHistory").toBool(false)) {
        m_bnHistory.clear();
        save();
    }

    const bool wantEnabledNow = obj.contains("enabled") ? obj.value("enabled").toBool() : m_bnEnabled;
    if (wantEnabledNow) {
        QString checkCam = obj.value("cameraKey").toString().trimmed();
        if (checkCam.isEmpty()) {
            checkCam = activeCamKey.trimmed();
        }
        QString checkPos = m_bnDefaultPosition;
        if (obj.contains("cameraKey") && obj.contains("position")) {
            checkPos = sanitizeBnPosition(obj.value("position").toString());
        } else if (obj.contains("defaultPosition")) {
            checkPos = sanitizeBnPosition(obj.value("defaultPosition").toString());
        } else if (!checkCam.isEmpty() && m_bnCameraPositions.contains(checkCam)) {
            checkPos = m_bnCameraPositions.value(checkCam).toString();
        }
        const QString conflict = OverlayLayout::findZoneConflict(
            QStringLiteral("banner"),
            checkPos,
            zoneOccupancies(hudOn, hudCorner, pipOn, pipCorner, checkCam)
        );
        if (!conflict.isEmpty()) {
            errorOut = conflict;
            httpStatusOut = 409;
            return false;
        }
    }

    if (obj.contains("style")) {
        m_bnStyle = sanitizeBnStyle(obj.value("style").toString());
        dirtyOut = true;
    }
    if (obj.contains("icon")) {
        m_bnIcon = sanitizeBnIcon(obj.value("icon").toString());
        dirtyOut = true;
    }
    if (obj.contains("size")) {
        m_bnSize = sanitizeBnSize(obj.value("size").toString());
        dirtyOut = true;
    }
    if (obj.contains("kicker")) {
        m_bnKicker = obj.value("kicker").toString().trimmed();
        dirtyOut = true;
    }
    if (obj.contains("subline")) {
        m_bnSubline = obj.value("subline").toString().trimmed();
        dirtyOut = true;
    }
    if (obj.contains("defaultPosition")) {
        m_bnDefaultPosition = sanitizeBnPosition(obj.value("defaultPosition").toString());
        dirtyOut = true;
    }
    if (obj.contains("cameraKey") && obj.contains("position")) {
        const QString camKey = obj.value("cameraKey").toString().trimmed();
        const QString pos = sanitizeBnPosition(obj.value("position").toString());
        if (!camKey.isEmpty()) {
            m_bnCameraPositions.insert(camKey, pos);
        } else {
            m_bnDefaultPosition = pos;
        }
        dirtyOut = true;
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
                errorOut = QStringLiteral("Headline cannot be empty");
                httpStatusOut = 400;
                return false;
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
        dirtyOut = true;
    }

    if (dirtyOut) {
        save();
    }
    return true;
}

bool OverlayStore::updateChannelOverlays(const QJsonObject &patch,
                                         const QString &activeCamKey,
                                         bool hudOn,
                                         const QString &hudCorner,
                                         bool pipOn,
                                         const QString &pipCorner,
                                         QString &errorOut,
                                         int &httpStatusOut)
{
    errorOut.clear();
    httpStatusOut = 200;

    const QJsonObject candidate = mergeSanitizeChannelOverlays(m_channelOverlays, patch);
    const QList<OverlayLayout::ZoneOccupancy> occ = zoneOccupancies(hudOn, hudCorner, pipOn, pipCorner, activeCamKey, &candidate);

    struct CheckSpec {
        const char *key;
        const char *posField;
    };
    static const CheckSpec kChecks[] = {
        {"bio", "corner"},
        {"activity", "corner"},
        {"countdown", "position"},
        {"watermark", "corner"},
    };
    for (const auto &c : kChecks) {
        const QString k = QLatin1String(c.key);
        if (!patch.contains(k)) continue;
        const QJsonObject wObj = candidate.value(k).toObject();
        if (!wObj.value("enabled").toBool()) continue;
        const QString pos = wObj.value(QLatin1String(c.posField)).toString().trimmed();
        const QString err = OverlayLayout::findZoneConflict(k, pos, occ);
        if (!err.isEmpty()) {
            errorOut = err;
            httpStatusOut = 409;
            return false;
        }
    }

    m_channelOverlays = candidate;
    save();
    return true;
}
