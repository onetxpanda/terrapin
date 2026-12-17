#ifndef _YOUTUBE_MANAGER_H_
#define _YOUTUBE_MANAGER_H_

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class RenderStream;

class YouTubeManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool configured READ configured NOTIFY statusChanged)
    Q_PROPERTY(bool live READ live NOTIFY statusChanged)
    Q_PROPERTY(bool starting READ starting NOTIFY statusChanged)
    Q_PROPERTY(QString broadcastId READ broadcastId NOTIFY statusChanged)
    Q_PROPERTY(QString title READ title NOTIFY statusChanged)
    Q_PROPERTY(QString streamHealth READ streamHealth NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)
    Q_PROPERTY(QString startedAt READ startedAt NOTIFY statusChanged)
    Q_PROPERTY(QString endedAt READ endedAt NOTIFY statusChanged)
    Q_PROPERTY(bool autoRestart READ autoRestart WRITE setAutoRestart NOTIFY statusChanged)
    Q_PROPERTY(int quotaUsed READ quotaUsed NOTIFY statusChanged)
    Q_PROPERTY(int quotaBudget READ quotaBudget NOTIFY statusChanged)

public:
    explicit YouTubeManager(RenderStream *renderStream, QObject *parent = nullptr);
    ~YouTubeManager() override;

    void start();
    void stop();

    bool configured() const;
    bool live() const;
    bool starting() const;
    QString broadcastId() const;
    QString title() const;
    QString streamHealth() const;
    QString lastError() const;
    QString startedAt() const;
    QString endedAt() const;
    bool autoRestart() const;
    int quotaUsed() const;
    int quotaBudget() const;

    Q_INVOKABLE void setAutoRestart(bool enabled);
    Q_INVOKABLE void forcePoll();
    Q_INVOKABLE void triggerRestartAsync();

    QJsonObject statusJson() const;
    QJsonObject configJson() const;
    bool updateConfig(const QJsonObject &obj, QString &errorOut);

    bool startDeviceAuth(QJsonObject &resultOut, QString &errorOut);
    bool pollDeviceAuth(QJsonObject &resultOut, QString &errorOut);
    void revokeAuth();

    bool restartBroadcast(QString &messageOut);

Q_SIGNALS:
    void statusChanged();

private:
    Q_DISABLE_COPY(YouTubeManager)

    struct Status {
        bool live = false;
        bool starting = false;
        QString broadcastId;
        QString title;
        QString streamHealth;
        QJsonArray streamIssues;
        QString lastError;
        QString startedAt;
        QString endedAt;
        QString checkedAt;
    };

    void workerLoop();
    void pollOnce();
    bool restartBroadcastLocked(QString &messageOut);

    QString refreshAccessToken();
    QString getAccessToken();

    void rollQuotaDayLocked();
    bool spendQuota(int units, QString &errOut);
    void pauseForQuota();
    static int64_t nextPacificMidnightEpoch();
    static QDate currentPacificDate();
    static QString utcIsoNow();

    bool httpRequest(const QString &method,
                     const QString &url,
                     const QByteArray &body,
                     const QString &contentType,
                     const QString &bearerToken,
                     int &httpCode,
                     QByteArray &responseBody,
                     QString &netError);

    bool apiCall(const QString &method,
                 const QString &path,
                 const QList<QPair<QString, QString>> &params,
                 const QJsonObject &body,
                 int cost,
                 QJsonObject &out,
                 QString &errOut);

    bool getActiveBroadcast(QJsonObject &out, QString &errOut);
    QJsonObject getStreamHealth(const QString &streamId);
    bool getLiveStream(QJsonObject &out, QString &errOut);
    QList<QJsonObject> getStaleBroadcasts(const QString &streamId);
    void deleteBroadcast(const QString &broadcastId);
    bool getLastCompletedBroadcast(QJsonObject &out);
    QString createBroadcast(const QJsonObject &source, QString &errOut);
    bool bindBroadcast(const QString &broadcastId, const QString &streamId, QString &errOut);
    bool transitionBroadcast(const QString &broadcastId, const QString &toStatus, QString &errOut);
    QString waitForLifecycle(const QString &broadcastId,
                             const QStringList &wanted,
                             int timeoutSec,
                             int intervalSec,
                             QJsonObject &itemOut,
                             QString &errOut);
    void markStarted(const QString &broadcastId, const QString &title);

    RenderStream *m_renderStream = nullptr;

    mutable std::mutex m_mutex;
    std::mutex m_restartMutex;
    std::condition_variable m_wakeCv;
    std::atomic<bool> m_running{false};
    bool m_pollNow = false;
    std::thread m_worker;

    QString m_accessToken;
    int64_t m_tokenExpiresAtMs = 0;
    QString m_deviceCode;

    Status m_status;
    bool m_autoRestart = false;
    double m_autoRestartBackoffSec = 0.0;
    int64_t m_autoRestartRetryAtMs = 0;

    QDate m_quotaDay;
    int m_quotaUsed = 0;
    int64_t m_quotaPausedUntilEpoch = 0;

    int64_t m_lastHealthAtMs = 0;
    QString m_lastHealthStreamId;
    QJsonObject m_lastHealth;

    int64_t m_fastPollUntilMs = 0;
    bool m_expectLive = false;
    int m_pollIntervalSec = 60;
};

#endif // _YOUTUBE_MANAGER_H_
