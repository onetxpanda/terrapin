#include "youtube_manager.hpp"

#include "renderstream.hpp"

#include <algorithm>
#include <chrono>
#include <optional>

#include <QDateTime>
#include <QEventLoop>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QTimeZone>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

Q_DECLARE_LOGGING_CATEGORY(youtubemanager)
Q_LOGGING_CATEGORY(youtubemanager, "youtubemanager")

namespace {

constexpr const char *kTokenUrl = "https://oauth2.googleapis.com/token";
constexpr const char *kDeviceUrl = "https://oauth2.googleapis.com/device/code";
constexpr const char *kApiBase = "https://www.googleapis.com/youtube/v3";

constexpr const char *kClientIdKey = "youtube/clientId";
constexpr const char *kClientSecretKey = "youtube/clientSecret";
constexpr const char *kRefreshTokenKey = "youtube/refreshToken";
constexpr const char *kAutoRestartKey = "youtube/autoRestart";
constexpr const char *kDailyQuotaKey = "youtube/dailyQuota";

constexpr int kPollSec = 60;
constexpr int kHealthPollSec = 60;
constexpr int kFastPollSec = 10;
constexpr int kFastPollWindowSec = 120;
constexpr int kSlowPollSec = 300;
constexpr int kDefaultDailyQuota = 10000;
constexpr double kSlowPollQuotaFraction = 0.8;
constexpr double kMinSendingSec = 15.0;

int64_t monoMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

int64_t epochSec() {
    return QDateTime::currentSecsSinceEpoch();
}

} // namespace

YouTubeManager::YouTubeManager(RenderStream *renderStream, QObject *parent)
    : QObject(parent),
      m_renderStream(renderStream)
{
    QSettings s;
    m_autoRestart = s.value(kAutoRestartKey, false).toBool();
}

YouTubeManager::~YouTubeManager() {
    stop();
}

void YouTubeManager::start() {
    if (m_running.exchange(true)) {
        return;
    }
    m_worker = std::thread(&YouTubeManager::workerLoop, this);
}

void YouTubeManager::stop() {
    if (!m_running.exchange(false)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pollNow = true;
    }
    m_wakeCv.notify_all();
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

QDate YouTubeManager::currentPacificDate() {
    QTimeZone tz("America/Los_Angeles");
    if (!tz.isValid()) {
        tz = QTimeZone::fromSecondsAheadOfUtc(-8 * 3600);
    }
    return QDateTime::currentDateTimeUtc().toTimeZone(tz).date();
}

int64_t YouTubeManager::nextPacificMidnightEpoch() {
    QTimeZone tz("America/Los_Angeles");
    if (!tz.isValid()) {
        tz = QTimeZone::fromSecondsAheadOfUtc(-8 * 3600);
    }
    QDateTime nowPt = QDateTime::currentDateTimeUtc().toTimeZone(tz);
    QDate tomorrow = nowPt.date().addDays(1);
    QDateTime reset(tomorrow, QTime(0, 5, 0), tz);
    return reset.toSecsSinceEpoch();
}

QString YouTubeManager::utcIsoNow() {
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

bool YouTubeManager::configured() const {
    QSettings s;
    return !s.value(kClientIdKey).toString().trimmed().isEmpty() &&
           !s.value(kClientSecretKey).toString().trimmed().isEmpty() &&
           !s.value(kRefreshTokenKey).toString().trimmed().isEmpty();
}

bool YouTubeManager::live() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.live;
}

bool YouTubeManager::starting() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.starting;
}

QString YouTubeManager::broadcastId() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.broadcastId;
}

QString YouTubeManager::title() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.title;
}

QString YouTubeManager::streamHealth() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.streamHealth;
}

QString YouTubeManager::lastError() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.lastError;
}

QString YouTubeManager::startedAt() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.startedAt;
}

QString YouTubeManager::endedAt() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status.endedAt;
}

bool YouTubeManager::autoRestart() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_autoRestart;
}

int YouTubeManager::quotaUsed() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    const QDate day = currentPacificDate();
    if (day != m_quotaDay) {
        return 0;
    }
    return m_quotaUsed;
}

int YouTubeManager::quotaBudget() const {
    QSettings s;
    int budget = s.value(kDailyQuotaKey, kDefaultDailyQuota).toInt();
    return budget > 0 ? budget : kDefaultDailyQuota;
}

void YouTubeManager::setAutoRestart(bool enabled) {
    {
        QSettings s;
        s.setValue(kAutoRestartKey, enabled);
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_autoRestart = enabled;
        m_autoRestartBackoffSec = 0.0;
        m_autoRestartRetryAtMs = 0;
    }
    Q_EMIT statusChanged();
}

void YouTubeManager::forcePoll() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pollNow = true;
    }
    m_wakeCv.notify_all();
}

void YouTubeManager::triggerRestartAsync() {
    std::thread([this]() {
        QString msg;
        restartBroadcast(msg);
        qInfo(youtubemanager) << "Manual broadcast restart:" << msg;
    }).detach();
}

QJsonObject YouTubeManager::statusJson() const {
    QJsonObject o;
    Status st;
    int pollInterval = kPollSec;
    int used = 0;
    bool autoRest = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        st = m_status;
        pollInterval = m_pollIntervalSec;
        autoRest = m_autoRestart;
        used = (currentPacificDate() == m_quotaDay) ? m_quotaUsed : 0;
    }

    o.insert("configured", configured());
    o.insert("live", st.live);
    o.insert("starting", st.starting);
    o.insert("broadcast_id", st.broadcastId.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.broadcastId));
    o.insert("title", st.title.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.title));
    o.insert("stream_health", st.streamHealth.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.streamHealth));
    o.insert("stream_issues", st.streamIssues);
    o.insert("last_error", st.lastError.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.lastError));
    o.insert("started_at", st.startedAt.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.startedAt));
    o.insert("ended_at", st.endedAt.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.endedAt));
    o.insert("checked_at", st.checkedAt.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(st.checkedAt));
    o.insert("auto_restart", autoRest);
    o.insert("rtmp_sending", m_renderStream ? m_renderStream->rtmpSendingActive() : false);
    o.insert("poll_interval_sec", pollInterval);
    o.insert("quota_used", used);
    o.insert("quota_budget", quotaBudget());
    return o;
}

QJsonObject YouTubeManager::configJson() const {
    QSettings s;
    QJsonObject o;
    o.insert("client_id", s.value(kClientIdKey).toString());
    o.insert("client_secret", QString());
    o.insert("has_client_secret", !s.value(kClientSecretKey).toString().trimmed().isEmpty());
    o.insert("has_refresh_token", !s.value(kRefreshTokenKey).toString().trimmed().isEmpty());
    o.insert("auto_restart", autoRestart());
    o.insert("daily_quota", quotaBudget());
    return o;
}

bool YouTubeManager::updateConfig(const QJsonObject &obj, QString &errorOut) {
    Q_UNUSED(errorOut);
    QSettings s;
    auto pickStr = [&](const char *k1, const char *k2) -> std::optional<QString> {
        if (obj.contains(QLatin1String(k1))) return obj.value(QLatin1String(k1)).toString().trimmed();
        if (obj.contains(QLatin1String(k2))) return obj.value(QLatin1String(k2)).toString().trimmed();
        return std::nullopt;
    };
    bool credsChanged = false;
    if (auto v = pickStr("client_id", "clientId")) {
        s.setValue(kClientIdKey, *v);
        credsChanged = true;
    }
    if (auto v = pickStr("client_secret", "clientSecret")) {
        if (!v->isEmpty()) {
            s.setValue(kClientSecretKey, *v);
            credsChanged = true;
        }
    }
    if (auto v = pickStr("refresh_token", "refreshToken")) {
        if (!v->isEmpty()) {
            s.setValue(kRefreshTokenKey, *v);
            credsChanged = true;
        }
    }
    if (obj.contains("daily_quota") || obj.contains("dailyQuota")) {
        int q = obj.contains("daily_quota")
            ? obj.value("daily_quota").toInt(kDefaultDailyQuota)
            : obj.value("dailyQuota").toInt(kDefaultDailyQuota);
        if (q >= 100 && q <= 1000000) {
            s.setValue(kDailyQuotaKey, q);
        }
    }
    if (obj.contains("auto_restart")) {
        setAutoRestart(obj.value("auto_restart").toBool());
    } else if (obj.contains("autoRestart")) {
        setAutoRestart(obj.value("autoRestart").toBool());
    }
    if (credsChanged) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_accessToken.clear();
        m_tokenExpiresAtMs = 0;
        m_status.lastError.clear();
    }
    s.sync();
    forcePoll();
    Q_EMIT statusChanged();
    return true;
}

bool YouTubeManager::httpRequest(const QString &method,
                                 const QString &url,
                                 const QByteArray &body,
                                 const QString &contentType,
                                 const QString &bearerToken,
                                 int &httpCode,
                                 QByteArray &responseBody,
                                 QString &netError) {
    httpCode = 0;
    responseBody.clear();
    netError.clear();

    QNetworkAccessManager nam;
    QNetworkRequest req{QUrl(url)};
    req.setTransferTimeout(15000);
    if (!bearerToken.isEmpty()) {
        req.setRawHeader("Authorization", ("Bearer " + bearerToken).toUtf8());
    }
    if (!contentType.isEmpty()) {
        req.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
    }

    QNetworkReply *reply = nullptr;
    if (method == QStringLiteral("GET")) {
        reply = nam.get(req);
    } else if (method == QStringLiteral("POST")) {
        reply = nam.post(req, body);
    } else if (method == QStringLiteral("DELETE")) {
        reply = nam.deleteResource(req);
    } else {
        netError = QStringLiteral("Unsupported HTTP method");
        return false;
    }

    QEventLoop loop;
    QTimer timeoutTimer;
    timeoutTimer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, [&]() {
        reply->abort();
        loop.quit();
    });
    timeoutTimer.start(16000);
    loop.exec();

    httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    responseBody = reply->readAll();
    bool ok = (reply->error() == QNetworkReply::NoError);
    if (!ok) {
        netError = reply->errorString();
    }
    reply->deleteLater();
    return ok;
}

void YouTubeManager::rollQuotaDayLocked() {
    QDate today = currentPacificDate();
    if (today != m_quotaDay) {
        m_quotaDay = today;
        m_quotaUsed = 0;
    }
}

bool YouTubeManager::spendQuota(int units, QString &errOut) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_quotaPausedUntilEpoch > 0 && epochSec() < m_quotaPausedUntilEpoch) {
        QString resume = QDateTime::fromSecsSinceEpoch(m_quotaPausedUntilEpoch).toLocalTime().toString("HH:mm");
        errOut = QStringLiteral("YouTube API quota exhausted — paused until ") + resume;
        return false;
    }
    rollQuotaDayLocked();
    m_quotaUsed += units;
    return true;
}

void YouTubeManager::pauseForQuota() {
    int64_t until = nextPacificMidnightEpoch();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quotaPausedUntilEpoch = until;
    }
    qWarning(youtubemanager) << "API quota exceeded — pausing YouTube API calls until"
                             << QDateTime::fromSecsSinceEpoch(until).toLocalTime().toString("yyyy-MM-dd HH:mm");
}

QString YouTubeManager::refreshAccessToken() {
    QSettings s;
    QString clientId = s.value(kClientIdKey).toString().trimmed();
    QString clientSecret = s.value(kClientSecretKey).toString().trimmed();
    QString refreshToken = s.value(kRefreshTokenKey).toString().trimmed();
    if (clientId.isEmpty() || clientSecret.isEmpty() || refreshToken.isEmpty()) {
        return QString();
    }

    QUrlQuery q;
    q.addQueryItem("client_id", clientId);
    q.addQueryItem("client_secret", clientSecret);
    q.addQueryItem("refresh_token", refreshToken);
    q.addQueryItem("grant_type", "refresh_token");

    int code = 0;
    QByteArray resp;
    QString netErr;
    bool ok = httpRequest(QStringLiteral("POST"), QString::fromLatin1(kTokenUrl),
                          q.toString(QUrl::FullyEncoded).toUtf8(),
                          QStringLiteral("application/x-www-form-urlencoded"),
                          QString(), code, resp, netErr);

    if (!ok || code >= 400) {
        qWarning(youtubemanager) << "Token refresh failed:" << code << netErr << resp;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_accessToken.clear();
        m_tokenExpiresAtMs = 0;
        return QString();
    }

    QJsonObject obj = QJsonDocument::fromJson(resp).object();
    QString token = obj.value("access_token").toString();
    int expiresIn = obj.value("expires_in").toInt(3600);
    if (token.isEmpty()) {
        return QString();
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    m_accessToken = token;
    m_tokenExpiresAtMs = monoMs() + std::max(60, expiresIn - 60) * 1000LL;
    return token;
}

QString YouTubeManager::getAccessToken() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_accessToken.isEmpty() && monoMs() < m_tokenExpiresAtMs) {
            return m_accessToken;
        }
    }
    return refreshAccessToken();
}

bool YouTubeManager::apiCall(const QString &method,
                             const QString &path,
                             const QList<QPair<QString, QString>> &params,
                             const QJsonObject &body,
                             int cost,
                             QJsonObject &out,
                             QString &errOut) {
    QString token = getAccessToken();
    if (token.isEmpty()) {
        errOut = QStringLiteral("No access token — check OAuth credentials");
        return false;
    }
    if (!spendQuota(cost, errOut)) {
        return false;
    }

    QUrl url(QString::fromLatin1(kApiBase) + "/" + path);
    if (!params.isEmpty()) {
        QUrlQuery q;
        for (const auto &p : params) {
            q.addQueryItem(p.first, p.second);
        }
        url.setQuery(q);
    }

    QByteArray payload;
    QString ct;
    if (method == QStringLiteral("POST")) {
        payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
        ct = QStringLiteral("application/json");
    }

    int code = 0;
    QByteArray resp;
    QString netErr;
    bool ok = httpRequest(method, url.toString(), payload, ct, token, code, resp, netErr);

    if (!ok || code >= 400) {
        QJsonObject errObj = QJsonDocument::fromJson(resp).object().value("error").toObject();
        QString detail = errObj.value("message").toString();
        if (detail.isEmpty()) {
            detail = resp.isEmpty() ? netErr : QString::fromUtf8(resp);
        }
        const QJsonArray errors = errObj.value("errors").toArray();
        for (const QJsonValue &ev : errors) {
            QString reason = ev.toObject().value("reason").toString();
            if (reason == QStringLiteral("quotaExceeded") || reason == QStringLiteral("dailyLimitExceeded")) {
                pauseForQuota();
                break;
            }
        }
        errOut = QStringLiteral("%1 %2: %3 %4").arg(method, path).arg(code).arg(detail);
        return false;
    }

    out = resp.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(resp).object();
    return true;
}

bool YouTubeManager::startDeviceAuth(QJsonObject &resultOut, QString &errorOut) {
    QSettings s;
    QString clientId = s.value(kClientIdKey).toString().trimmed();
    if (clientId.isEmpty()) {
        errorOut = QStringLiteral("youtube_client_id not configured");
        return false;
    }

    QUrlQuery q;
    q.addQueryItem("client_id", clientId);
    q.addQueryItem("scope", "https://www.googleapis.com/auth/youtube");

    int code = 0;
    QByteArray resp;
    QString netErr;
    bool ok = httpRequest(QStringLiteral("POST"), QString::fromLatin1(kDeviceUrl),
                          q.toString(QUrl::FullyEncoded).toUtf8(),
                          QStringLiteral("application/x-www-form-urlencoded"),
                          QString(), code, resp, netErr);

    if (!ok || code >= 400) {
        errorOut = resp.isEmpty() ? netErr : QString::fromUtf8(resp);
        return false;
    }

    QJsonObject obj = QJsonDocument::fromJson(resp).object();
    QString devCode = obj.value("device_code").toString();
    if (devCode.isEmpty()) {
        errorOut = QStringLiteral("Missing device_code in response");
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_deviceCode = devCode;
    }

    resultOut = QJsonObject{
        {"user_code", obj.value("user_code").toString()},
        {"verification_url", obj.value("verification_url").toString()},
        {"expires_in", obj.value("expires_in").toInt(1800)}
    };
    return true;
}

bool YouTubeManager::pollDeviceAuth(QJsonObject &resultOut, QString &errorOut) {
    QString devCode;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        devCode = m_deviceCode;
    }
    if (devCode.isEmpty()) {
        errorOut = QStringLiteral("No active auth flow");
        return false;
    }

    QSettings s;
    QString clientId = s.value(kClientIdKey).toString().trimmed();
    QString clientSecret = s.value(kClientSecretKey).toString().trimmed();

    QUrlQuery q;
    q.addQueryItem("client_id", clientId);
    q.addQueryItem("client_secret", clientSecret);
    q.addQueryItem("device_code", devCode);
    q.addQueryItem("grant_type", "urn:ietf:params:oauth:grant-type:device_code");

    int code = 0;
    QByteArray resp;
    QString netErr;
    bool ok = httpRequest(QStringLiteral("POST"), QString::fromLatin1(kTokenUrl),
                          q.toString(QUrl::FullyEncoded).toUtf8(),
                          QStringLiteral("application/x-www-form-urlencoded"),
                          QString(), code, resp, netErr);

    QJsonObject obj = QJsonDocument::fromJson(resp).object();
    if (!ok || code >= 400) {
        QString errCode = obj.value("error").toString();
        if (errCode == QStringLiteral("authorization_pending") || errCode == QStringLiteral("slow_down")) {
            resultOut = QJsonObject{{"pending", true}};
            return true;
        }
        errorOut = errCode.isEmpty() ? netErr : errCode;
        return false;
    }

    QString refreshToken = obj.value("refresh_token").toString();
    if (refreshToken.isEmpty()) {
        errorOut = QStringLiteral("No refresh_token returned");
        return false;
    }
    s.setValue(kRefreshTokenKey, refreshToken);
    s.sync();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_deviceCode.clear();
        m_accessToken = obj.value("access_token").toString();
        m_tokenExpiresAtMs = monoMs() + std::max(60, obj.value("expires_in").toInt(3600) - 60) * 1000LL;
    }
    forcePoll();
    Q_EMIT statusChanged();
    resultOut = QJsonObject{{"ok", true}};
    return true;
}

void YouTubeManager::revokeAuth() {
    QSettings s;
    s.setValue(kRefreshTokenKey, QString());
    s.sync();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_accessToken.clear();
        m_tokenExpiresAtMs = 0;
        m_deviceCode.clear();
        bool prevLive = m_status.live;
        m_expectLive = false;
        m_fastPollUntilMs = 0;
        QString prevEnded = m_status.endedAt;
        m_status = Status{};
        m_status.endedAt = prevLive ? utcIsoNow() : prevEnded;
    }
    Q_EMIT statusChanged();
}

bool YouTubeManager::getActiveBroadcast(QJsonObject &out, QString &errOut) {
    QJsonObject resp;
    if (!apiCall(QStringLiteral("GET"), QStringLiteral("liveBroadcasts"),
                 {{"part", "snippet,status,contentDetails"}, {"broadcastStatus", "active"}},
                 {}, 1, resp, errOut)) {
        return false;
    }
    QJsonArray items = resp.value("items").toArray();
    out = items.isEmpty() ? QJsonObject() : items.first().toObject();
    return true;
}

QJsonObject YouTubeManager::getStreamHealth(const QString &streamId) {
    QJsonObject resp;
    QString err;
    if (!apiCall(QStringLiteral("GET"), QStringLiteral("liveStreams"),
                 {{"part", "status"}, {"id", streamId}}, {}, 1, resp, err)) {
        return QJsonObject();
    }
    QJsonArray items = resp.value("items").toArray();
    if (items.isEmpty()) {
        return QJsonObject();
    }
    return items.first().toObject().value("status").toObject().value("healthStatus").toObject();
}

bool YouTubeManager::getLiveStream(QJsonObject &out, QString &errOut) {
    QString streamKey = m_renderStream ? m_renderStream->rtmpStreamKey().trimmed() : QString();
    if (streamKey.isEmpty() && m_renderStream) {
        QString url = m_renderStream->rtmpUrl().trimmed();
        int slash = url.lastIndexOf('/');
        if (slash >= 0) {
            streamKey = url.mid(slash + 1);
        }
    }
    if (streamKey.isEmpty()) {
        errOut = QStringLiteral("No RTMP stream key configured");
        return false;
    }

    QJsonObject resp;
    if (!apiCall(QStringLiteral("GET"), QStringLiteral("liveStreams"),
                 {{"part", "cdn,status"}, {"mine", "true"}, {"maxResults", "50"}},
                 {}, 1, resp, errOut)) {
        return false;
    }
    const QJsonArray items = resp.value("items").toArray();
    for (const QJsonValue &iv : items) {
        QJsonObject item = iv.toObject();
        QString name = item.value("cdn").toObject().value("ingestionInfo").toObject().value("streamName").toString();
        if (name == streamKey) {
            out = item;
            return true;
        }
    }
    out = QJsonObject();
    return true;
}

QList<QJsonObject> YouTubeManager::getStaleBroadcasts(const QString &streamId) {
    QJsonObject resp;
    QString err;
    if (!apiCall(QStringLiteral("GET"), QStringLiteral("liveBroadcasts"),
                 {{"part", "snippet,status,contentDetails"}, {"broadcastStatus", "upcoming"}, {"maxResults", "50"}},
                 {}, 1, resp, err)) {
        return {};
    }
    QDateTime now = QDateTime::currentDateTimeUtc();
    QList<QPair<QDateTime, QJsonObject>> stale;
    const QJsonArray items = resp.value("items").toArray();
    for (const QJsonValue &iv : items) {
        QJsonObject item = iv.toObject();
        if (item.value("contentDetails").toObject().value("boundStreamId").toString() != streamId) {
            continue;
        }
        QDateTime sched = QDateTime::fromString(item.value("snippet").toObject().value("scheduledStartTime").toString(), Qt::ISODate);
        if (sched.isValid() && sched <= now) {
            stale.append({sched, item});
        }
    }
    std::sort(stale.begin(), stale.end(), [](const auto &a, const auto &b) {
        return a.first > b.first;
    });
    QList<QJsonObject> result;
    for (const auto &p : stale) {
        result.append(p.second);
    }
    return result;
}

void YouTubeManager::deleteBroadcast(const QString &broadcastId) {
    QJsonObject resp;
    QString err;
    if (apiCall(QStringLiteral("DELETE"), QStringLiteral("liveBroadcasts"), {{"id", broadcastId}}, {}, 50, resp, err)) {
        qInfo(youtubemanager) << "Deleted stale broadcast" << broadcastId;
    } else {
        qWarning(youtubemanager) << "Could not delete broadcast" << broadcastId << ":" << err;
    }
}

bool YouTubeManager::getLastCompletedBroadcast(QJsonObject &out) {
    QJsonObject resp;
    QString err;
    if (!apiCall(QStringLiteral("GET"), QStringLiteral("liveBroadcasts"),
                 {{"part", "snippet,status,contentDetails"}, {"broadcastStatus", "completed"}, {"maxResults", "1"}},
                 {}, 1, resp, err)) {
        return false;
    }
    QJsonArray items = resp.value("items").toArray();
    if (items.isEmpty()) {
        return false;
    }
    out = items.first().toObject();
    return true;
}

QString YouTubeManager::createBroadcast(const QJsonObject &source, QString &errOut) {
    QJsonObject snippet;
    QJsonObject status;
    QJsonObject cd;

    if (!source.isEmpty()) {
        QJsonObject srcSnip = source.value("snippet").toObject();
        QJsonObject srcStat = source.value("status").toObject();
        QJsonObject srcCd = source.value("contentDetails").toObject();
        snippet.insert("title", srcSnip.value("title").toString(QStringLiteral("Live Stream")));
        snippet.insert("description", srcSnip.value("description").toString());
        snippet.insert("scheduledStartTime", utcIsoNow());

        status.insert("privacyStatus", srcStat.value("privacyStatus").toString(QStringLiteral("public")));
        status.insert("selfDeclaredMadeForKids", srcStat.value("selfDeclaredMadeForKids").toBool(false));

        const QStringList copyKeys = {
            "enableDvr", "enableContentEncryption", "enableEmbed",
            "recordFromStart", "startWithSlate", "projection",
            "latencyPreference", "closedCaptionsType"
        };
        for (const QString &k : copyKeys) {
            if (srcCd.contains(k)) {
                cd.insert(k, srcCd.value(k));
            }
        }
        if (srcCd.contains("monitorStream")) {
            QJsonObject srcMon = srcCd.value("monitorStream").toObject();
            QJsonObject mon;
            if (srcMon.contains("enableMonitorStream")) mon.insert("enableMonitorStream", srcMon.value("enableMonitorStream"));
            if (srcMon.contains("broadcastStreamDelayMs")) mon.insert("broadcastStreamDelayMs", srcMon.value("broadcastStreamDelayMs"));
            if (!mon.isEmpty()) cd.insert("monitorStream", mon);
        }
    } else {
        snippet.insert("title", QStringLiteral("Live Stream"));
        snippet.insert("description", QString());
        snippet.insert("scheduledStartTime", utcIsoNow());
        status.insert("privacyStatus", QStringLiteral("public"));
        status.insert("selfDeclaredMadeForKids", false);
    }
    cd.insert("enableAutoStart", false);
    cd.insert("enableAutoStop", false);

    QJsonObject body{{"snippet", snippet}, {"status", status}, {"contentDetails", cd}};
    QJsonObject resp;
    if (!apiCall(QStringLiteral("POST"), QStringLiteral("liveBroadcasts"),
                 {{"part", "snippet,status,contentDetails"}}, body, 50, resp, errOut)) {
        return QString();
    }
    return resp.value("id").toString();
}

bool YouTubeManager::bindBroadcast(const QString &broadcastId, const QString &streamId, QString &errOut) {
    QJsonObject resp;
    return apiCall(QStringLiteral("POST"), QStringLiteral("liveBroadcasts/bind"),
                   {{"id", broadcastId}, {"streamId", streamId}, {"part", "snippet"}},
                   {}, 50, resp, errOut);
}

bool YouTubeManager::transitionBroadcast(const QString &broadcastId, const QString &toStatus, QString &errOut) {
    QJsonObject resp;
    return apiCall(QStringLiteral("POST"), QStringLiteral("liveBroadcasts/transition"),
                   {{"broadcastStatus", toStatus}, {"id", broadcastId}, {"part", "status"}},
                   {}, 50, resp, errOut);
}

QString YouTubeManager::waitForLifecycle(const QString &broadcastId,
                                         const QStringList &wanted,
                                         int timeoutSec,
                                         int intervalSec,
                                         QJsonObject &itemOut,
                                         QString &errOut) {
    int64_t deadline = monoMs() + timeoutSec * 1000LL;
    while (m_running.load()) {
        QJsonObject resp;
        if (!apiCall(QStringLiteral("GET"), QStringLiteral("liveBroadcasts"),
                     {{"part", "status,contentDetails"}, {"id", broadcastId}}, {}, 1, resp, errOut)) {
            return QString();
        }
        QJsonArray items = resp.value("items").toArray();
        itemOut = items.isEmpty() ? QJsonObject() : items.first().toObject();
        QString status = itemOut.value("status").toObject().value("lifeCycleStatus").toString();
        if (wanted.contains(status) || monoMs() >= deadline) {
            return status;
        }
        std::this_thread::sleep_for(std::chrono::seconds(intervalSec));
    }
    return QString();
}

void YouTubeManager::markStarted(const QString &broadcastId, const QString &title) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        QString prevEnded = m_status.endedAt;
        QString prevChecked = m_status.checkedAt;
        m_status = Status{};
        m_status.starting = true;
        m_status.broadcastId = broadcastId;
        m_status.title = title;
        m_status.endedAt = prevEnded;
        m_status.checkedAt = prevChecked;
        m_autoRestartBackoffSec = 0.0;
        m_autoRestartRetryAtMs = 0;
        m_expectLive = true;
        m_fastPollUntilMs = monoMs() + kFastPollWindowSec * 1000LL;
        m_pollNow = true;
    }
    m_wakeCv.notify_all();
    Q_EMIT statusChanged();
}

bool YouTubeManager::restartBroadcast(QString &messageOut) {
    if (m_renderStream && !m_renderStream->rtmpSendingActive()) {
        messageOut = QStringLiteral("Not sending video to YouTube — RTMP stream is not active");
        return false;
    }
    std::unique_lock<std::mutex> lock(m_restartMutex, std::try_to_lock);
    if (!lock.owns_lock()) {
        messageOut = QStringLiteral("Restart already in progress");
        return false;
    }
    return restartBroadcastLocked(messageOut);
}

bool YouTubeManager::restartBroadcastLocked(QString &messageOut) {
    QJsonObject active;
    QString err;
    if (!getActiveBroadcast(active, err)) {
        messageOut = err;
        return false;
    }
    if (!active.isEmpty()) {
        messageOut = QStringLiteral("Already live");
        return true;
    }

    QJsonObject liveStream;
    if (!getLiveStream(liveStream, err)) {
        messageOut = err;
        return false;
    }
    if (liveStream.isEmpty()) {
        messageOut = QStringLiteral("No liveStream found matching RTMP stream key");
        return false;
    }
    QString streamId = liveStream.value("id").toString();
    if (liveStream.value("status").toObject().value("streamStatus").toString() != QStringLiteral("active")) {
        messageOut = QStringLiteral("Stream not active — is RTMP pushing?");
        return false;
    }

    QList<QJsonObject> stale = getStaleBroadcasts(streamId);
    QString broadcastId;
    QString title = QStringLiteral("Live Stream");
    if (!stale.isEmpty()) {
        broadcastId = stale.first().value("id").toString();
        title = stale.first().value("snippet").toObject().value("title").toString(title);
        qInfo(youtubemanager) << "Reusing broadcast" << broadcastId << title;
    } else {
        QJsonObject last;
        getLastCompletedBroadcast(last);
        broadcastId = createBroadcast(last, err);
        if (broadcastId.isEmpty()) {
            messageOut = err.isEmpty() ? QStringLiteral("Failed to create broadcast") : err;
            return false;
        }
        if (!last.isEmpty()) {
            title = last.value("snippet").toObject().value("title").toString(title);
        }
        if (!bindBroadcast(broadcastId, streamId, err)) {
            deleteBroadcast(broadcastId);
            messageOut = err;
            return false;
        }
        qInfo(youtubemanager) << "Created and bound broadcast" << broadcastId << title;
    }

    const QStringList usable = {"ready", "testStarting", "testing", "liveStarting", "live"};
    QJsonObject item;
    QString status = waitForLifecycle(broadcastId, usable, 15, 1, item, err);
    if (!usable.contains(status)) {
        messageOut = QStringLiteral("Broadcast did not reach ready state (stuck in '%1')").arg(status);
        return false;
    }
    if (status == QStringLiteral("liveStarting") || status == QStringLiteral("live")) {
        markStarted(broadcastId, title);
        messageOut = QStringLiteral("Broadcast already live: ") + title;
        return true;
    }

    bool monitor = item.value("contentDetails").toObject().value("monitorStream").toObject().value("enableMonitorStream").toBool(true);
    if (status == QStringLiteral("ready") && monitor) {
        if (!transitionBroadcast(broadcastId, QStringLiteral("testing"), err)) {
            messageOut = err;
            return false;
        }
        status = QStringLiteral("testStarting");
    }
    if (status == QStringLiteral("testStarting")) {
        status = waitForLifecycle(broadcastId, {"testing"}, 60, 3, item, err);
        if (status != QStringLiteral("testing")) {
            messageOut = QStringLiteral("Broadcast did not reach testing state (stuck in '%1')").arg(status);
            return false;
        }
    }

    if (!transitionBroadcast(broadcastId, QStringLiteral("live"), err)) {
        messageOut = err;
        return false;
    }
    markStarted(broadcastId, title);

    for (int i = 1; i < stale.size() && i < 6; ++i) {
        deleteBroadcast(stale[i].value("id").toString());
    }
    messageOut = QStringLiteral("Sent to YouTube — waiting for it to go live: ") + title;
    return true;
}

void YouTubeManager::pollOnce() {
    QJsonObject active;
    QString err;
    if (!getActiveBroadcast(active, err)) {
        bool isAuthErr = err.contains(QStringLiteral("No access token")) || err.contains(QStringLiteral(": 401 "));
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_status.lastError = err;
            if (isAuthErr) {
                bool prevLive = m_status.live;
                QString prevEnded = m_status.endedAt;
                m_accessToken.clear();
                m_tokenExpiresAtMs = 0;
                m_expectLive = false;
                m_fastPollUntilMs = 0;
                m_status = Status{};
                m_status.lastError = err;
                m_status.endedAt = prevLive ? utcIsoNow() : prevEnded;
            }
        }
        Q_EMIT statusChanged();
        return;
    }

    if (!active.isEmpty()) {
        QJsonObject snippet = active.value("snippet").toObject();
        QString streamId = active.value("contentDetails").toObject().value("boundStreamId").toString();
        int64_t now = monoMs();
        QJsonObject health;
        if (!streamId.isEmpty()) {
            if (streamId != m_lastHealthStreamId || (now - m_lastHealthAtMs) >= kHealthPollSec * 1000LL) {
                m_lastHealth = getStreamHealth(streamId);
                m_lastHealthStreamId = streamId;
                m_lastHealthAtMs = now;
            }
            health = m_lastHealth;
        }
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_autoRestartBackoffSec = 0.0;
            m_autoRestartRetryAtMs = 0;
            m_expectLive = false;
            m_fastPollUntilMs = 0;
            QString prevEnded = m_status.endedAt;
            m_status = Status{};
            m_status.live = true;
            m_status.checkedAt = utcIsoNow();
            m_status.broadcastId = active.value("id").toString();
            m_status.title = snippet.value("title").toString();
            m_status.streamHealth = health.value("status").toString();
            m_status.streamIssues = health.value("configurationIssues").toArray();
            m_status.startedAt = snippet.value("actualStartTime").toString();
            m_status.endedAt = prevEnded;
        }
        Q_EMIT statusChanged();
        return;
    }

    bool shouldAuto = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_expectLive && monoMs() < m_fastPollUntilMs) {
            m_status.checkedAt = utcIsoNow();
            Q_EMIT statusChanged();
            return;
        }
        bool timedOut = m_expectLive;
        m_expectLive = false;
        bool prevLive = m_status.live;
        QString endedAt = prevLive ? utcIsoNow() : m_status.endedAt;
        m_status = Status{};
        m_status.endedAt = endedAt;
        m_status.checkedAt = utcIsoNow();
        if (timedOut) {
            m_status.lastError = QStringLiteral("Broadcast did not go live within 2 minutes of restarting");
        }
        shouldAuto = m_autoRestart && monoMs() >= m_autoRestartRetryAtMs;
    }
    Q_EMIT statusChanged();

    if (shouldAuto && m_renderStream && m_renderStream->rtmpStableSec() >= kMinSendingSec) {
        qInfo(youtubemanager) << "Broadcast not live, auto-restarting...";
        QString msg;
        bool ok = restartBroadcast(msg);
        qInfo(youtubemanager) << "Auto-restart result:" << ok << msg;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (ok) {
                m_autoRestartBackoffSec = 0.0;
                m_autoRestartRetryAtMs = 0;
            } else {
                m_autoRestartBackoffSec = std::min(std::max(m_autoRestartBackoffSec * 2.0, 60.0), 300.0);
                m_autoRestartRetryAtMs = monoMs() + static_cast<int64_t>(m_autoRestartBackoffSec * 1000.0);
                m_status.lastError = msg;
            }
        }
        Q_EMIT statusChanged();
    }
}

void YouTubeManager::workerLoop() {
    while (m_running.load()) {
        if (configured()) {
            int64_t pausedUntil = 0;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                pausedUntil = m_quotaPausedUntilEpoch;
            }
            if (pausedUntil > 0 && epochSec() < pausedUntil) {
                QString resume = QDateTime::fromSecsSinceEpoch(pausedUntil).toLocalTime().toString("HH:mm");
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    m_status.lastError = QStringLiteral("YouTube API quota exhausted — paused until ") + resume;
                }
                Q_EMIT statusChanged();
            } else {
                pollOnce();
            }
        }

        int interval = kPollSec;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_pollNow = false;
            bool fast = monoMs() < m_fastPollUntilMs;
            int budget = quotaBudget();
            rollQuotaDayLocked();
            bool tight = m_quotaUsed > static_cast<int>(budget * kSlowPollQuotaFraction);
            interval = fast ? kFastPollSec : (tight ? kSlowPollSec : kPollSec);
            m_pollIntervalSec = interval;
            m_wakeCv.wait_for(lock, std::chrono::seconds(interval), [this]() {
                return !m_running.load() || m_pollNow;
            });
        }
    }
}
