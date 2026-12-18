#ifndef _GST_CAMERA_ITEM_H_
#define _GST_CAMERA_ITEM_H_

#include <atomic>
#include <cstdint>
#include <memory>

#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QString>
#include <QTimer>

#include <gst/gst.h>

class GSTCameraItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QQuickItem *videoItem READ videoItem WRITE setVideoItem NOTIFY videoItemChanged)
    Q_PROPERTY(QString pipelineDescription READ pipelineDescription WRITE setPipelineDescription NOTIFY pipelineDescriptionChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY videoSizeChanged)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY videoSizeChanged)
    Q_PROPERTY(double measuredFps READ measuredFps NOTIFY measuredFpsChanged)
    Q_PROPERTY(double decInFps READ decInFps NOTIFY measuredFpsChanged)
    Q_PROPERTY(double decOutFps READ decOutFps NOTIFY measuredFpsChanged)

public:
    explicit GSTCameraItem(QQuickItem *parent = nullptr);
    ~GSTCameraItem() override;

    static void declareQML() {
        qmlRegisterType<GSTCameraItem>("GSTCameraItem", 1, 0, "GSTCameraItem");
    }

    QQuickItem *videoItem() const { return m_videoItem; }
    void setVideoItem(QQuickItem *item);

    QString pipelineDescription() const { return m_pipelineDescription; }
    void setPipelineDescription(const QString &desc);

    bool active() const { return m_active; }
    void setActive(bool active);

    bool playing() const { return m_playing; }
    int videoWidth() const { return m_videoWidth; }
    int videoHeight() const { return m_videoHeight; }
    double measuredFps() const { return m_measuredFps; }
    double decInFps() const { return m_decInFps; }
    double decOutFps() const { return m_decOutFps; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

Q_SIGNALS:
    void videoItemChanged();
    void pipelineDescriptionChanged();
    void activeChanged();
    void playingChanged();
    void videoSizeChanged();
    void measuredFpsChanged();
    void streamError(const QString &message);
    void streamEos();

protected:
    void itemChange(ItemChange change, const ItemChangeData &value) override;

private:
    Q_DISABLE_COPY(GSTCameraItem)

    void setPlaying(bool playing);
    void setVideoSize(int width, int height);
    void updateVideoSizeFromSink();
    void schedulePipelineStart(GstElement *pipeRef, std::shared_ptr<std::atomic<bool>> alive, int attempt);
    void checkFrameStall();
    void startInternal();
    void stopInternal();

    static GstBusSyncReply busSyncHandler(GstBus *bus, GstMessage *msg, gpointer data);
    static void onSinkPadCapsChanged(GObject *padObj, GParamSpec *pspec, gpointer data);
    static GstPadProbeReturn onSinkBufferProbe(GstPad *pad, GstPadProbeInfo *info, gpointer data);
    static GstPadProbeReturn onCountBufferProbe(GstPad *pad, GstPadProbeInfo *info, gpointer data);

    struct BusContext {
        QPointer<GSTCameraItem> player;
        std::shared_ptr<std::atomic<bool>> alive;
    };

    struct FrameProbeContext {
        std::shared_ptr<std::atomic<bool>> alive;
        std::shared_ptr<std::atomic<qint64>> lastFrameMs;
        std::shared_ptr<std::atomic<uint64_t>> frameCount;
    };

    QPointer<QQuickItem> m_videoItem;
    QString m_pipelineDescription;
    bool m_active = false;
    bool m_playing = false;
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    double m_measuredFps = 0.0;
    double m_decInFps = 0.0;
    double m_decOutFps = 0.0;
    uint64_t m_prevFrameCount = 0;
    uint64_t m_prevDecInCount = 0;
    uint64_t m_prevDecOutCount = 0;
    qint64 m_prevFpsMs = 0;

    GstElement *m_pipeline = nullptr;
    GstElement *m_qmlglsink = nullptr;
    GstPad *m_sinkPad = nullptr;
    GstPad *m_decInPad = nullptr;
    GstPad *m_decOutPad = nullptr;
    gulong m_capsSignalId = 0;
    gulong m_bufferProbeId = 0;
    gulong m_decInProbeId = 0;
    gulong m_decOutProbeId = 0;
    std::shared_ptr<std::atomic<bool>> m_alive;
    std::shared_ptr<std::atomic<qint64>> m_lastFrameMs;
    std::shared_ptr<std::atomic<uint64_t>> m_frameCount;
    std::shared_ptr<std::atomic<uint64_t>> m_decInCount;
    std::shared_ptr<std::atomic<uint64_t>> m_decOutCount;
    qint64 m_startMs = 0;
    QTimer *m_frameWatchdog = nullptr;
    BusContext *m_busCtx = nullptr;
    BusContext *m_capsCtx = nullptr;
};

#endif
