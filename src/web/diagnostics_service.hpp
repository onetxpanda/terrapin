#ifndef DIAGNOSTICS_SERVICE_HPP
#define DIAGNOSTICS_SERVICE_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

class Go2RtcClient;
class MaskManager;
class RenderStream;
class Sensors;

namespace httplib {
class Server;
}

class DiagnosticsService : public QObject
{
    Q_OBJECT

public:
    struct Sources {
        QQuickWindow *window = nullptr;
        RenderStream *renderStream = nullptr;
        Go2RtcClient *go2rtc = nullptr;
        MaskManager *maskManager = nullptr;
        Sensors *sensors = nullptr;
        bool headless = false;
        int64_t startedMs = 0;
        int64_t nowMs = 0;
        uint64_t screenSeq = 0;
        int64_t screenUpdatedMs = 0;
    };

    using UiThreadRunner = std::function<bool(std::function<void()>)>;
    using DiagBuilder = std::function<QJsonObject(int)>;

    explicit DiagnosticsService(QObject *parent = nullptr);
    ~DiagnosticsService() override;

    static QJsonObject buildSnapshot(const Sources &src, int maxLogLines = 80);

    // Must be called on UI thread (window's thread).
    void startHaPublisher(QQuickWindow *window, DiagBuilder buildDiag);

    // Starts optional read-only LAN HTTP server (/api/health, /api/diagnostics).
    void startHttpServer(int port, UiThreadRunner runOnUiThread, DiagBuilder buildDiag);

    void stop();

private:
    void publishToHa();

    QPointer<QQuickWindow> m_window;
    QPointer<QTimer> m_pubTimer;
    QPointer<QNetworkAccessManager> m_nam;
    DiagBuilder m_haDiagBuilder;
    bool m_pubErrLogged = false;

    std::atomic<bool> m_running{true};
    std::unique_ptr<httplib::Server> m_server;
    std::thread m_thread;
};

#endif // DIAGNOSTICS_SERVICE_HPP
