#ifndef WEB_H
#define WEB_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

namespace httplib {
class Server;
}

class Web : public QObject
{
    Q_OBJECT

public:
    explicit Web(QQuickWindow *window, QQuickItem *rootItem, QObject *parent = nullptr);
    ~Web() override;

    void stop();

public Q_SLOTS:
    void serve();

private:
    Q_DISABLE_COPY(Web)

    void startCaptureLoop();
    void requestGrab();
    void encodeLoop();
    void enqueueImage(const QImage &image);
    void dispatchPointer(const QString &action, double nx, double ny);
    void dispatchKey(const QString &keyName);
    void selectCamera(int index);
    void refreshStateCache();
    int64_t nowMs() const;

    QPointer<QQuickWindow> m_window;
    QPointer<QQuickItem> m_rootItem;
    QPointer<QTimer> m_captureTimer;

    std::unique_ptr<httplib::Server> m_server;

    std::atomic<bool> m_running{true};
    std::atomic<bool> m_grabInFlight{false};
    std::atomic<int64_t> m_lastViewerMs{0};
    std::atomic<int64_t> m_lastGrabMs{0};

    std::mutex m_encodeMutex;
    std::condition_variable m_encodeCv;
    QImage m_pendingImage;
    bool m_hasPendingImage = false;
    std::thread m_encodeThread;

    std::mutex m_jpegMutex;
    QByteArray m_latestJpeg;

    std::mutex m_stateMutex;
    QByteArray m_cachedStateJson;
};

#endif // WEB_H
