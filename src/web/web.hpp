#ifndef WEB_H
#define WEB_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <thread>

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStringList>
#include <QTimer>

class Go2RtcClient;
class MaskManager;
class RenderStream;
class Sensors;
class YouTubeManager;

namespace httplib {
class Server;
}

class Web : public QObject
{
    Q_OBJECT

public:
    explicit Web(QQuickWindow *window,
                 QQuickItem *rootItem,
                 RenderStream *renderStream = nullptr,
                 YouTubeManager *youtubeManager = nullptr,
                 QObject *parent = nullptr);
    ~Web() override;

    void stop();

public Q_SLOTS:
    void serve();

private:
    Q_DISABLE_COPY(Web)

    void startCaptureLoop();
    void requestGrab(bool force = false);
    void scheduleLiveGrab();
    void encodeLoop();
    void enqueueImage(const QImage &image);
    void dispatchPointer(const QString &action, double nx, double ny);
    void dispatchKey(const QString &keyName);
    void selectCamera(int index);
    void refreshStateCache();
    int64_t nowMs() const;

    bool runOnUiThread(std::function<void()> fn) const;
    QJsonObject buildCamerasConfigJson() const;
    QJsonObject buildSettingsJson() const;
    QJsonObject buildMaskJson(const QString &cameraKey) const;
    QJsonObject buildBreakingNewsJson() const;
    QJsonObject buildChannelOverlaysJson() const;
    QJsonObject buildDiagnosticsJson(int maxLogLines = 80) const;
    void publishDiagnosticsToHa();
    void startDiagServer();
    void loadBreakingNews();
    void saveBreakingNews() const;
    void applyBreakingNewsToQml();
    void checkBreakingNewsExpiry();
    void loadChannelOverlays();
    void saveChannelOverlays() const;
    void applyChannelOverlaysToQml();
    QString findOverlayZoneConflict(const QString &excludeKey,
                                    const QString &desiredZone,
                                    const QString &cameraKey,
                                    const QJsonObject *candidateWidgets = nullptr) const;

    QString renderHtmlPage(const QString &ingressPath, bool embed) const;
    QByteArray loadResourceBytes(const QString &qrcPath) const;

    QPointer<QQuickWindow> m_window;
    QPointer<QQuickItem> m_rootItem;
    QPointer<RenderStream> m_renderStream;
    QPointer<YouTubeManager> m_youtubeManager;
    QPointer<Go2RtcClient> m_go2rtc;
    QPointer<MaskManager> m_maskManager;
    QPointer<Sensors> m_sensors;
    QPointer<QObject> m_appSettings;
    QPointer<QObject> m_haSettings;
    QPointer<QObject> m_cameraManager;
    QPointer<QObject> m_reTerminal;
    QPointer<QTimer> m_captureTimer;
    QPointer<QTimer> m_diagPubTimer;
    QPointer<QNetworkAccessManager> m_diagNam;
    bool m_enforceIngress = false;
    bool m_headless = false;
    bool m_diagPubErrLogged = false;
    int m_port = 8080;
    int m_wsPort = 8081;
    int m_diagPort = 0;
    int64_t m_startedMs = 0;

    std::unique_ptr<httplib::Server> m_server;
    std::unique_ptr<httplib::Server> m_diagServer;
    std::thread m_diagThread;

    std::atomic<bool> m_running{true};
    std::atomic<bool> m_grabInFlight{false};
    std::atomic<int64_t> m_lastViewerMs{0};
    std::atomic<int64_t> m_lastGrabMs{0};
    std::atomic<uint64_t> m_screenSeq{0};
    std::atomic<int64_t> m_screenUpdatedMs{0};

    std::mutex m_encodeMutex;
    std::condition_variable m_encodeCv;
    QImage m_pendingImage;
    bool m_hasPendingImage = false;
    std::thread m_encodeThread;

    std::mutex m_jpegMutex;
    QByteArray m_latestJpeg;

    std::mutex m_stateMutex;
    QByteArray m_cachedStateJson;

    struct RawFrameCacheEntry {
        QByteArray jpeg;
        int64_t tsMs = 0;
    };
    std::mutex m_rawFrameMutex;
    QString m_cachedGo2rtcHost = QStringLiteral("127.0.0.1");
    int m_cachedGo2rtcApiPort = 1984;
    QHash<QString, RawFrameCacheEntry> m_rawFrameCache;

    struct BreakingNewsItem {
        QString headline;
        QString kicker;
        QString subline;
        QString style;
        QString icon;
    };

    bool m_bnEnabled = false;
    QString m_bnStyle = QStringLiteral("breaking");
    QString m_bnIcon = QStringLiteral("hibiscus");
    QString m_bnSize = QStringLiteral("normal");
    QString m_bnKicker = QStringLiteral("BREAKING NEWS");
    QString m_bnHeadline;
    QString m_bnSubline;
    QString m_bnDefaultPosition = QStringLiteral("bottom-full");
    QVariantMap m_bnCameraPositions;
    QList<BreakingNewsItem> m_bnHistory;
    int m_bnDurationMinutes = 0;
    int64_t m_bnExpiresAtEpochMs = 0;

    QJsonObject m_channelOverlays;
};

#endif // WEB_H
