#ifndef _GST_CAMERA_ITEM_H_
#define _GST_CAMERA_ITEM_H_

#include <atomic>
#include <memory>

#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QString>

#include <gst/gst.h>

class GSTCameraItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QQuickItem *videoItem READ videoItem WRITE setVideoItem NOTIFY videoItemChanged)
    Q_PROPERTY(QString pipelineDescription READ pipelineDescription WRITE setPipelineDescription NOTIFY pipelineDescriptionChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)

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

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

Q_SIGNALS:
    void videoItemChanged();
    void pipelineDescriptionChanged();
    void activeChanged();
    void playingChanged();
    void streamError(const QString &message);
    void streamEos();

protected:
    void itemChange(ItemChange change, const ItemChangeData &value) override;

private:
    Q_DISABLE_COPY(GSTCameraItem)

    void setPlaying(bool playing);
    void startInternal();
    void stopInternal();

    static GstBusSyncReply busSyncHandler(GstBus *bus, GstMessage *msg, gpointer data);

    struct BusContext {
        QPointer<GSTCameraItem> player;
        std::shared_ptr<std::atomic<bool>> alive;
    };

    QPointer<QQuickItem> m_videoItem;
    QString m_pipelineDescription;
    bool m_active = false;
    bool m_playing = false;

    GstElement *m_pipeline = nullptr;
    GstElement *m_qmlglsink = nullptr;
    std::shared_ptr<std::atomic<bool>> m_alive;
    BusContext *m_busCtx = nullptr;
};

#endif
