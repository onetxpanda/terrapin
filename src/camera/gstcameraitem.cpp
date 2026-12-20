#include "gstcameraitem.hpp"

#include <chrono>
#include <cmath>
#include <thread>

#include <QMetaObject>
#include <QQuickWindow>
#include <QRunnable>
#include <QTimer>

Q_DECLARE_LOGGING_CATEGORY(gstcameraitem)
Q_LOGGING_CATEGORY(gstcameraitem, "gstcameraitem")

namespace {

qint64 steadyNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

static constexpr qint64 kFrameStallTimeoutMs = 12000;

class StartPipelineJob : public QRunnable {
public:
    StartPipelineJob(GstElement *pipeline, std::shared_ptr<std::atomic<bool>> alive, QPointer<GSTCameraItem> player)
        : m_alive(std::move(alive)), m_player(std::move(player))
    {
        m_pipeline = pipeline ? static_cast<GstElement *>(gst_object_ref(pipeline)) : nullptr;
    }

    ~StartPipelineJob() override {
        if (m_pipeline) {
            gst_object_unref(m_pipeline);
        }
    }

    void run() override {
        if (m_alive && m_alive->load() && m_pipeline) {
            qInfo(gstcameraitem) << "StartPipelineJob setting GST_STATE_PLAYING";
            GstStateChangeReturn ret = gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
            qInfo(gstcameraitem) << "StartPipelineJob set_state returned" << ret;
            if (ret == GST_STATE_CHANGE_FAILURE && m_player) {
                QPointer<GSTCameraItem> player = m_player;
                auto alive = m_alive;
                QMetaObject::invokeMethod(player, [player, alive]() {
                    if (!player || !alive || !alive->load()) {
                        return;
                    }
                    Q_EMIT player->streamError(QStringLiteral("gst_element_set_state(PLAYING) failed"));
                }, Qt::QueuedConnection);
            }
        }
    }

private:
    GstElement *m_pipeline = nullptr;
    std::shared_ptr<std::atomic<bool>> m_alive;
    QPointer<GSTCameraItem> m_player;
};

}

GSTCameraItem::GSTCameraItem(QQuickItem *parent)
    : QQuickItem{parent}
{
    m_frameWatchdog = new QTimer(this);
    m_frameWatchdog->setInterval(1000);
    m_frameWatchdog->setSingleShot(false);
    connect(m_frameWatchdog, &QTimer::timeout, this, &GSTCameraItem::checkFrameStall);
}

GSTCameraItem::~GSTCameraItem() {
    stopInternal();
}

void GSTCameraItem::itemChange(ItemChange change, const ItemChangeData &value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemSceneChange && value.window && m_active && !m_pipeline) {
        startInternal();
    }
}

void GSTCameraItem::setVideoItem(QQuickItem *item) {
    if (m_videoItem == item) {
        return;
    }
    m_videoItem = item;
    Q_EMIT videoItemChanged();
    if (m_active && m_videoItem && !m_pipelineDescription.isEmpty() && !m_pipeline) {
        startInternal();
    }
}

void GSTCameraItem::setPipelineDescription(const QString &desc) {
    if (m_pipelineDescription == desc) {
        return;
    }
    m_pipelineDescription = desc;
    Q_EMIT pipelineDescriptionChanged();
    if (m_active) {
        stopInternal();
        if (!m_pipelineDescription.isEmpty()) {
            startInternal();
        }
    }
}

void GSTCameraItem::setActive(bool active) {
    if (m_active == active) {
        return;
    }
    m_active = active;
    Q_EMIT activeChanged();
    if (m_active) {
        startInternal();
    } else {
        stopInternal();
    }
}

void GSTCameraItem::setPlaying(bool playing) {
    if (m_playing == playing) {
        return;
    }
    m_playing = playing;
    Q_EMIT playingChanged();
}

void GSTCameraItem::setVideoSize(int width, int height) {
    if (m_videoWidth == width && m_videoHeight == height) {
        return;
    }
    m_videoWidth = width;
    m_videoHeight = height;
    Q_EMIT videoSizeChanged();
}

void GSTCameraItem::updateVideoSizeFromSink() {
    if (!m_qmlglsink) {
        return;
    }
    GstPad *pad = gst_element_get_static_pad(m_qmlglsink, "sink");
    if (!pad) {
        return;
    }
    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (caps) {
        gchar *capsStr = gst_caps_to_string(caps);
        qInfo(gstcameraitem) << "Pipeline PLAYING; qml6glsink caps:" << (capsStr ? capsStr : "");
        g_free(capsStr);
        if (gst_caps_get_size(caps) > 0) {
            const GstStructure *st = gst_caps_get_structure(caps, 0);
            int w = 0;
            int h = 0;
            if (gst_structure_get_int(st, "width", &w) && gst_structure_get_int(st, "height", &h) && w > 0 && h > 0) {
                setVideoSize(w, h);
            }
        }
        gst_caps_unref(caps);
    }
    gst_object_unref(pad);
    if (m_pipeline) {
        GstElement *glup = gst_bin_get_by_name(GST_BIN(m_pipeline), "glup");
        if (glup) {
            GstPad *gpad = gst_element_get_static_pad(glup, "sink");
            if (gpad) {
                GstCaps *gcaps = gst_pad_get_current_caps(gpad);
                if (gcaps) {
                    gchar *gs = gst_caps_to_string(gcaps);
                    qInfo(gstcameraitem) << "glupload sink caps:" << (gs ? gs : "");
                    g_free(gs);
                    gst_caps_unref(gcaps);
                }
                gst_object_unref(gpad);
            }
            gst_object_unref(glup);
        }
    }
}

void GSTCameraItem::onSinkPadCapsChanged(GObject *padObj, GParamSpec *pspec, gpointer data) {
    Q_UNUSED(pspec);
    auto *ctx = static_cast<BusContext *>(data);
    if (!ctx || !ctx->alive || !ctx->alive->load()) {
        return;
    }
    GstCaps *caps = gst_pad_get_current_caps(GST_PAD(padObj));
    if (!caps) {
        return;
    }
    int w = 0;
    int h = 0;
    if (gst_caps_get_size(caps) > 0) {
        const GstStructure *st = gst_caps_get_structure(caps, 0);
        gst_structure_get_int(st, "width", &w);
        gst_structure_get_int(st, "height", &h);
    }
    gst_caps_unref(caps);

    if (w > 0 && h > 0 && ctx->player) {
        QPointer<GSTCameraItem> player = ctx->player;
        auto alive = ctx->alive;
        QMetaObject::invokeMethod(player, [player, alive, w, h]() {
            if (!player || !alive->load()) {
                return;
            }
            player->setVideoSize(w, h);
        }, Qt::QueuedConnection);
    }
}

GstPadProbeReturn GSTCameraItem::onSinkBufferProbe(GstPad *pad, GstPadProbeInfo *info, gpointer data) {
    Q_UNUSED(pad);
    Q_UNUSED(info);
    auto *ctx = static_cast<FrameProbeContext *>(data);
    if (ctx && ctx->alive && ctx->alive->load(std::memory_order_relaxed)) {
        if (ctx->lastFrameMs) {
            ctx->lastFrameMs->store(steadyNowMs(), std::memory_order_relaxed);
        }
        if (ctx->frameCount) {
            ctx->frameCount->fetch_add(1, std::memory_order_relaxed);
        }
    }
    return GST_PAD_PROBE_OK;
}

GstPadProbeReturn GSTCameraItem::onCountBufferProbe(GstPad *pad, GstPadProbeInfo *info, gpointer data) {
    Q_UNUSED(pad);
    Q_UNUSED(info);
    auto *ctx = static_cast<FrameProbeContext *>(data);
    if (ctx && ctx->alive && ctx->alive->load(std::memory_order_relaxed) && ctx->frameCount) {
        ctx->frameCount->fetch_add(1, std::memory_order_relaxed);
    }
    return GST_PAD_PROBE_OK;
}

void GSTCameraItem::checkFrameStall() {
    if (!m_active || !m_pipeline || m_startMs <= 0) {
        return;
    }
    const qint64 now = steadyNowMs();
    const qint64 lastFrame = m_lastFrameMs ? m_lastFrameMs->load(std::memory_order_relaxed) : 0;
    const uint64_t totalFrames = m_frameCount ? m_frameCount->load(std::memory_order_relaxed) : 0;
    const uint64_t totalDecIn = m_decInCount ? m_decInCount->load(std::memory_order_relaxed) : 0;
    const uint64_t totalDecOut = m_decOutCount ? m_decOutCount->load(std::memory_order_relaxed) : 0;
    if (m_prevFpsMs > 0) {
        const double dtSec = static_cast<double>(now - m_prevFpsMs) / 1000.0;
        if (dtSec >= 0.5) {
            const double fps = static_cast<double>(totalFrames - m_prevFrameCount) / dtSec;
            const double inFps = static_cast<double>(totalDecIn - m_prevDecInCount) / dtSec;
            const double outFps = static_cast<double>(totalDecOut - m_prevDecOutCount) / dtSec;
            m_prevFrameCount = totalFrames;
            m_prevDecInCount = totalDecIn;
            m_prevDecOutCount = totalDecOut;
            m_prevFpsMs = now;
            if (std::abs(fps - m_measuredFps) >= 0.05 ||
                std::abs(inFps - m_decInFps) >= 0.05 ||
                std::abs(outFps - m_decOutFps) >= 0.05) {
                m_measuredFps = fps;
                m_decInFps = inFps;
                m_decOutFps = outFps;
                Q_EMIT measuredFpsChanged();
            }
        }
    } else {
        m_prevFpsMs = now;
        m_prevFrameCount = totalFrames;
        m_prevDecInCount = totalDecIn;
        m_prevDecOutCount = totalDecOut;
    }
    const qint64 refMs = (lastFrame > 0) ? lastFrame : m_startMs;
    const qint64 elapsed = now - refMs;
    if (elapsed >= kFrameStallTimeoutMs) {
        qWarning(gstcameraitem) << "Video stream stalled (no decoded frames for" << elapsed
                                << "ms; hadFrame=" << (lastFrame > 0)
                                << "totalFrames=" << totalFrames << "); restarting pipeline";
        stopInternal();
        Q_EMIT streamError(QStringLiteral("Video stream stalled (no frames for %1 ms)").arg(elapsed));
    }
}

void GSTCameraItem::start() {
    m_active = true;
    Q_EMIT activeChanged();
    stopInternal();
    startInternal();
}

void GSTCameraItem::stop() {
    if (m_active) {
        m_active = false;
        Q_EMIT activeChanged();
    }
    stopInternal();
}

GstBusSyncReply GSTCameraItem::busSyncHandler(GstBus *bus, GstMessage *msg, gpointer data) {
    Q_UNUSED(bus);
    auto *ctx = static_cast<BusContext *>(data);
    if (!ctx || !ctx->alive || !ctx->alive->load()) {
        gst_message_unref(msg);
        return GST_BUS_DROP;
    }

    const GstMessageType type = GST_MESSAGE_TYPE(msg);
    if (type == GST_MESSAGE_ERROR) {
        GError *err = nullptr;
        gchar *debug = nullptr;
        gst_message_parse_error(msg, &err, &debug);
        const char *srcName = (msg->src && GST_OBJECT_NAME(msg->src)) ? GST_OBJECT_NAME(msg->src) : "gstreamer";
        QString errMsg = QStringLiteral("%1: %2").arg(QString::fromUtf8(srcName), err ? QString::fromUtf8(err->message) : QStringLiteral("unknown error"));
        if (err) {
            g_error_free(err);
        }
        if (debug) {
            g_free(debug);
        }

        QPointer<GSTCameraItem> player = ctx->player;
        auto alive = ctx->alive;
        if (player) {
            QMetaObject::invokeMethod(player, [player, alive, errMsg]() {
                if (!player || !alive->load()) {
                    return;
                }
                qWarning(gstcameraitem) << errMsg;
                player->setPlaying(false);
                Q_EMIT player->streamError(errMsg);
            }, Qt::QueuedConnection);
        }
    } else if (type == GST_MESSAGE_WARNING) {
        GError *err = nullptr;
        gchar *debug = nullptr;
        gst_message_parse_warning(msg, &err, &debug);
        const char *srcName = (msg->src && GST_OBJECT_NAME(msg->src)) ? GST_OBJECT_NAME(msg->src) : "gstreamer";
        qWarning(gstcameraitem) << "GStreamer warning from" << srcName << ":"
                                << (err ? err->message : "unknown")
                                << (debug ? debug : "");
        if (err) {
            g_error_free(err);
        }
        if (debug) {
            g_free(debug);
        }
    } else if (type == GST_MESSAGE_EOS) {
        QPointer<GSTCameraItem> player = ctx->player;
        auto alive = ctx->alive;
        if (player) {
            QMetaObject::invokeMethod(player, [player, alive]() {
                if (!player || !alive->load()) {
                    return;
                }
                player->setPlaying(false);
                Q_EMIT player->streamEos();
            }, Qt::QueuedConnection);
        }
    } else if (type == GST_MESSAGE_STATE_CHANGED) {
        QPointer<GSTCameraItem> player = ctx->player;
        auto alive = ctx->alive;
        if (player && GST_IS_PIPELINE(msg->src)) {
            GstState oldState, newState, pending;
            gst_message_parse_state_changed(msg, &oldState, &newState, &pending);
            bool nowPlaying = (newState == GST_STATE_PLAYING);
            bool enteredPlaying = nowPlaying && (oldState != GST_STATE_PLAYING);
            QMetaObject::invokeMethod(player, [player, alive, nowPlaying, enteredPlaying]() {
                if (!player || !alive->load()) {
                    return;
                }
                if (enteredPlaying && player->m_qmlglsink) {
                    player->updateVideoSizeFromSink();
                }
                player->setPlaying(nowPlaying);
            }, Qt::QueuedConnection);
        }
    }

    gst_message_unref(msg);
    return GST_BUS_DROP;
}

void GSTCameraItem::startInternal() {
    if (m_pipeline || m_pipelineDescription.isEmpty() || !m_videoItem || !window()) {
        return;
    }

    GError *error = nullptr;
    GstElement *pipeline = gst_parse_launch(m_pipelineDescription.toUtf8().constData(), &error);
    if (error || !pipeline) {
        QString errMsg = error ? QString::fromUtf8(error->message) : QStringLiteral("gst_parse_launch failed");
        qCritical(gstcameraitem) << "Failed to parse pipeline:" << errMsg << "desc:" << m_pipelineDescription;
        if (error) {
            g_error_free(error);
        }
        if (pipeline) {
            gst_object_unref(pipeline);
        }
        Q_EMIT streamError(errMsg);
        return;
    }

    GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline), "qml6glsink");
    if (!sink) {
        qCritical(gstcameraitem) << "Pipeline missing qml6glsink element";
        gst_object_unref(pipeline);
        Q_EMIT streamError(QStringLiteral("Pipeline missing qml6glsink element"));
        return;
    }

    g_object_set(sink, "widget", m_videoItem.data(), "force-aspect-ratio", TRUE, NULL);

    m_pipeline = pipeline;
    m_qmlglsink = sink;
    m_alive = std::make_shared<std::atomic<bool>>(true);
    m_lastFrameMs = std::make_shared<std::atomic<qint64>>(0);
    m_frameCount = std::make_shared<std::atomic<uint64_t>>(0);
    m_decInCount = std::make_shared<std::atomic<uint64_t>>(0);
    m_decOutCount = std::make_shared<std::atomic<uint64_t>>(0);
    m_startMs = steadyNowMs();
    m_busCtx = new BusContext{QPointer<GSTCameraItem>(this), m_alive};
    m_capsCtx = new BusContext{QPointer<GSTCameraItem>(this), m_alive};

    m_sinkPad = gst_element_get_static_pad(m_qmlglsink, "sink");
    if (m_sinkPad) {
        m_capsSignalId = g_signal_connect_data(
            m_sinkPad, "notify::caps",
            G_CALLBACK(&GSTCameraItem::onSinkPadCapsChanged),
            m_capsCtx,
            [](gpointer p, GClosure *) { delete static_cast<BusContext *>(p); },
            static_cast<GConnectFlags>(0));
        auto *probeCtx = new FrameProbeContext{m_alive, m_lastFrameMs, m_frameCount};
        m_bufferProbeId = gst_pad_add_probe(
            m_sinkPad, GST_PAD_PROBE_TYPE_BUFFER,
            &GSTCameraItem::onSinkBufferProbe,
            probeCtx,
            [](gpointer p) { delete static_cast<FrameProbeContext *>(p); });
    } else {
        delete m_capsCtx;
        m_capsCtx = nullptr;
    }

    if (GstElement *vdec = gst_bin_get_by_name(GST_BIN(m_pipeline), "vdec")) {
        m_decInPad = gst_element_get_static_pad(vdec, "sink");
        if (m_decInPad) {
            auto *inCtx = new FrameProbeContext{m_alive, nullptr, m_decInCount};
            m_decInProbeId = gst_pad_add_probe(
                m_decInPad, GST_PAD_PROBE_TYPE_BUFFER,
                &GSTCameraItem::onCountBufferProbe,
                inCtx,
                [](gpointer p) { delete static_cast<FrameProbeContext *>(p); });
        }
        GstElement *vpost = gst_bin_get_by_name(GST_BIN(m_pipeline), "vpost");
        m_decOutPad = gst_element_get_static_pad(vpost ? vpost : vdec, "src");
        if (m_decOutPad) {
            auto *outCtx = new FrameProbeContext{m_alive, nullptr, m_decOutCount};
            m_decOutProbeId = gst_pad_add_probe(
                m_decOutPad, GST_PAD_PROBE_TYPE_BUFFER,
                &GSTCameraItem::onCountBufferProbe,
                outCtx,
                [](gpointer p) { delete static_cast<FrameProbeContext *>(p); });
        }
        if (vpost) gst_object_unref(vpost);
        gst_object_unref(vdec);
    }

    if (m_frameWatchdog) {
        m_frameWatchdog->start();
    }

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(m_pipeline));
    if (bus) {
        gst_bus_set_sync_handler(bus, &GSTCameraItem::busSyncHandler, m_busCtx, [](gpointer p) {
            delete static_cast<BusContext *>(p);
        });
        gst_object_unref(bus);
    }

    qInfo(gstcameraitem) << "Scheduling pipeline start:" << m_pipelineDescription;
    GstElement *pipeRef = static_cast<GstElement *>(gst_object_ref(m_pipeline));
    schedulePipelineStart(pipeRef, m_alive, 0);
}

void GSTCameraItem::schedulePipelineStart(GstElement *pipeRef, std::shared_ptr<std::atomic<bool>> alive, int attempt) {
    QPointer<GSTCameraItem> self(this);
    QTimer::singleShot(250, this, [self, alive, pipeRef, attempt]() {
        if (!self || !alive || !alive->load()) {
            gst_object_unref(pipeRef);
            return;
        }
        QQuickWindow *win = self->window();
        if (!win) {
            gst_object_unref(pipeRef);
            return;
        }
        if (!win->isExposed() && attempt < 20) {
            self->schedulePipelineStart(pipeRef, alive, attempt + 1);
            return;
        }
        win->scheduleRenderJob(new StartPipelineJob(pipeRef, alive, self), QQuickWindow::BeforeRenderingStage);
        win->update();
        gst_object_unref(pipeRef);
    });
}

void GSTCameraItem::stopInternal() {
    if (m_frameWatchdog) {
        m_frameWatchdog->stop();
    }
    m_startMs = 0;
    m_prevFpsMs = 0;
    m_prevFrameCount = 0;
    m_prevDecInCount = 0;
    m_prevDecOutCount = 0;
    if (m_measuredFps != 0.0 || m_decInFps != 0.0 || m_decOutFps != 0.0) {
        m_measuredFps = 0.0;
        m_decInFps = 0.0;
        m_decOutFps = 0.0;
        Q_EMIT measuredFpsChanged();
    }
    setPlaying(false);
    setVideoSize(0, 0);

    if (m_alive) {
        m_alive->store(false);
        m_alive.reset();
    }
    m_lastFrameMs.reset();
    m_frameCount.reset();
    m_decInCount.reset();
    m_decOutCount.reset();

    m_busCtx = nullptr;
    m_capsCtx = nullptr;

    // Detach all pad/probe/signal handles locally without acquiring GStreamer pad
    // stream locks on the Qt main thread (m_alive=false already disables every
    // callback immediately). The teardown thread cleans them up after NULL.
    GstPad *decInPad = m_decInPad;
    gulong decInProbeId = m_decInProbeId;
    m_decInPad = nullptr;
    m_decInProbeId = 0;

    GstPad *decOutPad = m_decOutPad;
    gulong decOutProbeId = m_decOutProbeId;
    m_decOutPad = nullptr;
    m_decOutProbeId = 0;

    GstPad *sinkPad = m_sinkPad;
    gulong bufferProbeId = m_bufferProbeId;
    gulong capsSignalId = m_capsSignalId;
    m_sinkPad = nullptr;
    m_bufferProbeId = 0;
    m_capsSignalId = 0;

    GstElement *sink = m_qmlglsink;
    m_qmlglsink = nullptr;
    if (sink) {
        g_object_set(sink, "widget", NULL, NULL);
        gst_object_unref(sink);
    }

    GstElement *pipeline = m_pipeline;
    m_pipeline = nullptr;
    if (pipeline) {
        GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
        if (bus) {
            gst_bus_set_sync_handler(bus, NULL, NULL, NULL);
            gst_object_unref(bus);
        }

        std::thread([pipeline, decInPad, decInProbeId, decOutPad, decOutProbeId, sinkPad, bufferProbeId, capsSignalId]() {
            gst_element_set_state(pipeline, GST_STATE_NULL);
            if (decInPad) {
                if (decInProbeId != 0) gst_pad_remove_probe(decInPad, decInProbeId);
                gst_object_unref(decInPad);
            }
            if (decOutPad) {
                if (decOutProbeId != 0) gst_pad_remove_probe(decOutPad, decOutProbeId);
                gst_object_unref(decOutPad);
            }
            if (sinkPad) {
                if (bufferProbeId != 0) gst_pad_remove_probe(sinkPad, bufferProbeId);
                if (capsSignalId != 0) g_signal_handler_disconnect(sinkPad, capsSignalId);
                gst_object_unref(sinkPad);
            }
            gst_object_unref(pipeline);
        }).detach();
    } else {
        if (decInPad) gst_object_unref(decInPad);
        if (decOutPad) gst_object_unref(decOutPad);
        if (sinkPad) gst_object_unref(sinkPad);
    }
}
