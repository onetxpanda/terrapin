/*
 * This class allows us to encode and stream part of a QML scene in realtime
 * using hardware video encoding on an embedded linux device, while still
 * allowing parts of the same QML scene to be visible on-screen only.
 * 
 * For example:
 * 
 * ==================================================================
 * |  <time display>                                                |
 * |                       <background video>                       |
 * |    ______________________              ___________________     |
 * |    |                    |              |                 |     |
 * |    | Overlay element    |              | Settings popup  |     |
 * |    | with text/graphics |              |                 |     |
 * |    |____________________|              | Option A:   On  |     |
 * |                                        | Option B:   Off |     |
 * |                                        |_________________|     |
 * |                                                                |
 * |  <rendering stats>                                             |
 * ==================================================================
 * 
 * The video in the background, the time display, the rendering stats,
 * the overlay, and the settings popup are all part of the same QML scene,
 * they can even bind to each other if necessary. However, only those elements
 * that are children of the RenderScene element will be included in the video
 * stream when it is encoded. Other parts of the scene will appear on-screen
 * only.
 * 
 * Technical description:
 * 
 * This class renders a QML subtree in realtime directly into a V4L2 buffer, in a
 * memory format that the h264 video encoder hardware can accept.
 * 
 * For those familiar with Qt APIs: this is similar to ShaderEffectSource,
 * but with the output connected to the hardware h264 encoder instead of the
 * screen.
 * 
 * This code could be simpler (and probably faster) if it becomes possible to pass
 * the QQuickItem layer texture directly to the V4L2 encoder, however at the moment
 * the texture will often be in a tiled memory format and there is no obvious way to
 * tell the V4L2 encoder hardware that a buffer is in that format rather than linea.
 * 
 * It also appears to be difficult or impossible (at least without changing Qt internal
 * classes) to force the QQuickItem to render into a texture in linear memory format. Even if
 * that is possible, it may present timing issues as Qt is not expecting the hardware encoder
 * to be using the texture long after it has finished rendering to it and swapping the front and
 * back buffers.
 * 
 * As a workaround, we:
 * 
 * 1) Pre-allocate buffers in linear memory format
 * 2) Export them as dmabufs
 * 3) Create EGLImages with them
 * 4) Set them as color attachments in an FBO
 * 5) Re-render this QQuickItem into the new FBO (a 2nd rendering pass of the QQuickItem texture with a different target)
 * 6) Signal the V4L2 encoder to start processing the buffer for that texture
 * 
 * How it works:
 * 
 * This class ia a QQuickItem, which allows it to be used directly in QML and for
 * it to have child elements. The "layer.enabled" propery for this element has been
 * set to true in QML. When the Qt scene graph renders this element, it will draw it
 * into an OpenGL framebuffer object rather than directly to the screen framebuffer.
 * 
 * If we could then take that texture, export it as a DMABuf and send it to the hardware
 * h264 encoder, this would be (relatively) simple.
 * 
 * However, on a device such as the Pi4 the texture will be in an optimized tiled
 * format (on Pi 4: Broadcom UIF), rather than linear format as it appears on screen.
 * 
 * If we send that texture directly to the hardware h264 encoder, the video stream will
 * be full of blocks and lines.
 * 
 * This is because V4L2 has no knowledge of the tiled memory format the GPU
 * uses for texture memory. The h264 encoder *hardware* itself may understand that 
 * tiled memory format, however the V4L2 API currently does not provide a way to
 * pass along that information (ref: DRM modifiers).
 * 
 * As a workaround, this class uses OpenGL to take the rendered texture (in tiled
 * memory format), and render it a 2nd time into an OpenGL framebuffer object,
 * one where we have attached V4L2 buffers that were created with linear memory
 * format. From the OpenGL API the difference is not visble, but the OpenGL
 * driver does understand the difference so the GPU will be directed to do the
 * right thing when rendering.
 * 
 * There are multiple V4L2 buffers to prevent OpenGL and the h264 encoder from
 * reading and writing to the same buffer at the same time. To deal with that,
 * we use the OpenGL "multiple render targets" (MRT) feature in a fragment shader,
 * not to render to all of them at the same time but to select which V4L2 buffer
 * is currently active (the v4l2_buffer index).
 * 
 * In short, when render() is called, the frame data flows like this:
 * 
 * 1. QML element texture
 * 2. OpenGL FBO
 * 3. GL Texture[index] (GL_COLOR_ATTACHMENT0/1/2/3)
 * 4. EGLImage/dmabuf
 * 5. V4L2 buffer 
 * 
 * The end result is that (hopefully) the GPU does the work of un-tiling the frames for us, so we
 * don't have to do it with the CPU.
 * 
 * An alternative would be to convince the Qt scene graph to render into a GL texture in
 * linear format rather than to do a 2nd rendering pass into an FBO, however this appears to
 * be impossible at the OpenGL API level, and may be difficult at the Qt API level without
 * modifying the Qt libraries.
 */

#include <chrono>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

#include <time.h>

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <sys/mman.h>
#include <linux/videodev2.h>

#include <libdrm/drm_fourcc.h>

#include <QApplication>
#include <QThread>
#include <QQuickItem>
#include <QOpenGLContext>
#include <QQuickWindow>

#include <QSGTexture>
#include <QSGTextureProvider>
#include <QtQuick/qsgtexture_platform.h>

#include "renderstream.hpp"
#include "util.hpp"
#include "dmabuf_buffer.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>

Q_DECLARE_LOGGING_CATEGORY(renderstream)
Q_LOGGING_CATEGORY(renderstream, "renderstream")


static const char *RtmpEnabledKey = "rtmp/enabled";
static const char *RtmpUrlKey = "rtmp/url";
static const char *RtmpStreamKeyKey = "rtmp/streamKey";
static const char *RtmpAudioModeKey = "rtmp/audioMode";
static const char *RtmpBitrateKbpsKey = "rtmp/bitrateKbps";
static const char *OutputWidthKey = "rtmp/outputWidth";
static const char *OutputHeightKey = "rtmp/outputHeight";
static const char *OutputFramerateKey = "rtmp/outputFramerate";

RenderStream::RenderStream(QQuickItem *parent): QQuickItem{parent}
{
    m_last_render_ms.store(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
    migrateLegacyRtmpSettings();
}

void RenderStream::migrateLegacyRtmpSettings()
{
    if (!m_settings.contains(RtmpUrlKey) && m_settings.contains(QStringLiteral("youtube/url"))) {
        QString legacy = m_settings.value(QStringLiteral("youtube/url")).toString().trimmed();
        int slash = legacy.lastIndexOf('/');
        if (slash > 7 && slash < legacy.length() - 1) {
            m_settings.setValue(RtmpUrlKey, legacy.left(slash));
            m_settings.setValue(RtmpStreamKeyKey, legacy.mid(slash + 1));
        } else if (!legacy.isEmpty()) {
            m_settings.setValue(RtmpUrlKey, legacy);
        }
    }
}

bool RenderStream::rtmpEnabled() const {
    return m_settings.value(RtmpEnabledKey, false).toBool();
}

void RenderStream::setRtmpEnabled(bool enabled) {
    if (rtmpEnabled() == enabled) {
        return;
    }
    m_settings.setValue(RtmpEnabledKey, enabled);
    Q_EMIT rtmpEnabledChanged();

    if (!m_running) {
        return;
    }
    if (enabled) {
        startRtmpOutput();
    } else {
        stopRtmpOutput();
    }
}

QString RenderStream::rtmpUrl() const {
    return m_settings.value(RtmpUrlKey, QStringLiteral("rtmp://a.rtmp.youtube.com/live2")).toString();
}

void RenderStream::setRtmpUrl(const QString &url) {
    QString trimmed = url.trimmed();
    if (rtmpUrl() == trimmed) {
        return;
    }
    m_settings.setValue(RtmpUrlKey, trimmed);
    Q_EMIT rtmpUrlChanged();
    if (m_running && rtmpEnabled()) {
        restartRtmp();
    }
}

QString RenderStream::rtmpStreamKey() const {
    return m_settings.value(RtmpStreamKeyKey, QString()).toString();
}

void RenderStream::setRtmpStreamKey(const QString &key) {
    QString trimmed = key.trimmed();
    if (rtmpStreamKey() == trimmed) {
        return;
    }
    m_settings.setValue(RtmpStreamKeyKey, trimmed);
    Q_EMIT rtmpStreamKeyChanged();
    if (m_running && rtmpEnabled()) {
        restartRtmp();
    }
}

int RenderStream::rtmpAudioMode() const {
    return m_settings.value(RtmpAudioModeKey, 0).toInt();
}

void RenderStream::setRtmpAudioMode(int mode) {
    if (rtmpAudioMode() == mode) {
        return;
    }
    m_settings.setValue(RtmpAudioModeKey, mode);
    Q_EMIT rtmpAudioModeChanged();
    if (m_running && rtmpEnabled()) {
        restartRtmp();
    }
}

int RenderStream::rtmpBitrateKbps() const {
    return m_settings.value(RtmpBitrateKbpsKey, 4000).toInt();
}

void RenderStream::setRtmpBitrateKbps(int kbps) {
    if (kbps < 500) kbps = 500;
    if (kbps > 20000) kbps = 20000;
    if (rtmpBitrateKbps() == kbps) {
        return;
    }
    m_settings.setValue(RtmpBitrateKbpsKey, kbps);
    Q_EMIT rtmpBitrateKbpsChanged();
    if (m_encoder) {
        try {
            m_encoder->set_bitrate(kbps * 1000);
        } catch (const std::exception &e) {
            qWarning(renderstream) << "Failed to update encoder bitrate:" << e.what();
        }
    }
}

int RenderStream::outputWidth() const {
    return m_settings.value(OutputWidthKey, 0).toInt();
}

void RenderStream::setOutputWidth(int w) {
    if (w < 0) w = 0;
    if (outputWidth() == w) return;
    m_settings.setValue(OutputWidthKey, w);
    Q_EMIT outputWidthChanged();
}

int RenderStream::outputHeight() const {
    return m_settings.value(OutputHeightKey, 0).toInt();
}

void RenderStream::setOutputHeight(int h) {
    if (h < 0) h = 0;
    if (outputHeight() == h) return;
    m_settings.setValue(OutputHeightKey, h);
    Q_EMIT outputHeightChanged();
}

int RenderStream::outputFramerate() const {
    int fps = m_settings.value(OutputFramerateKey, 30).toInt();
    return (fps >= 10 && fps <= 60) ? fps : 30;
}

void RenderStream::setOutputFramerate(int fps) {
    if (fps < 10) fps = 10;
    if (fps > 60) fps = 60;
    if (outputFramerate() == fps) return;
    m_settings.setValue(OutputFramerateKey, fps);
    m_target_fps = fps;
    Q_EMIT outputFramerateChanged();
}

void RenderStream::requestKeyframe() {
    m_force_keyframe.store(true);
}

bool RenderStream::rtmpSendingActive() const {
    if (m_rtmpStatus != QStringLiteral("Live")) {
        return false;
    }
    int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    int64_t last = m_last_h264_ms.load();
    return last > 0 && (now_ms - last) < 3500;
}

double RenderStream::rtmpStableSec() const {
    if (!rtmpSendingActive()) {
        return 0.0;
    }
    int64_t since = m_rtmp_live_since_ms.load();
    if (since <= 0) {
        return 0.0;
    }
    int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    return std::max(0.0, static_cast<double>(now_ms - since) / 1000.0);
}

void RenderStream::setRtmpStatus(const QString &status) {
    if (status == QStringLiteral("Live")) {
        if (m_rtmp_live_since_ms.load() <= 0) {
            m_rtmp_live_since_ms.store(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        }
    } else {
        m_rtmp_live_since_ms.store(0);
    }
    if (m_rtmpStatus == status) {
        return;
    }
    m_rtmpStatus = status;
    Q_EMIT rtmpStatusChanged();
}

void RenderStream::restartRtmp() {
    if (!m_running) {
        return;
    }
    stopRtmpOutput();
    if (rtmpEnabled()) {
        startRtmpOutput();
    }
}

void RenderStream::stopSubmitThread() {
    m_submit_running.store(false);
    m_submit_cv.notify_all();
    if (m_submit_thread.joinable()) {
        m_submit_thread.join();
    }
    std::lock_guard<std::mutex> lock(m_submit_mutex);
    while (!m_submit_queue.empty()) {
        PendingFrame pending = m_submit_queue.front();
        m_submit_queue.pop_front();
        if (pending.fence_fd >= 0) {
            close(pending.fence_fd);
        }
        m_inflight_fences.fetch_sub(1);
        if (m_encoder) {
            m_encoder->return_unused_buffer(pending.buf.index);
        }
    }
    m_inflight_fences.store(0);
}

void RenderStream::cleanup_gl() {
    if (!QOpenGLContext::currentContext()) {
        return;
    }

    for (GLuint fb : m_y_fbo) {
        if (fb != 0) glDeleteFramebuffers(1, &fb);
    }
    m_y_fbo.clear();
    for (GLuint tex : m_y_tex) {
        if (tex != 0) glDeleteTextures(1, &tex);
    }
    m_y_tex.clear();
    for (GLuint fb : m_uv_fbo) {
        if (fb != 0) glDeleteFramebuffers(1, &fb);
    }
    m_uv_fbo.clear();
    for (GLuint tex : m_uv_tex) {
        if (tex != 0) glDeleteTextures(1, &tex);
    }
    m_uv_tex.clear();

    if (m_linear_sampler != 0) {
        glDeleteSamplers(1, &m_linear_sampler);
        m_linear_sampler = 0;
    }
    if (m_vao != 0) {
        glDeleteVertexArrays(1, &m_vao);
        m_vao = 0;
    }
    if (m_vbo_positions != 0) {
        glDeleteBuffers(1, &m_vbo_positions);
        m_vbo_positions = 0;
    }
    if (m_vbo_texcoords != 0) {
        glDeleteBuffers(1, &m_vbo_texcoords);
        m_vbo_texcoords = 0;
    }
    if (m_y_program != 0) {
        glDeleteProgram(m_y_program);
        m_y_program = 0;
    }
    if (m_uv_program != 0) {
        glDeleteProgram(m_uv_program);
        m_uv_program = 0;
    }

#if defined(_TERRAPIN_GL_DEBUG)
    delete m_gl_logger;
    m_gl_logger = nullptr;
#endif
    m_init_gl = false;
}

RenderStream::~RenderStream() {
    m_encoding.store(false);
    m_frame_pacer.stop();
    m_watchdog.stop();

    if (window()) {
        QObject::disconnect(window(), &QQuickWindow::beforeRendering, this, &RenderStream::prepare);
        QObject::disconnect(window(), &QQuickWindow::afterRendering, this, &RenderStream::render);
        QObject::disconnect(window(), &QQuickWindow::sceneGraphInvalidated, this, &RenderStream::cleanup_gl);
    }

    stopSubmitThread();

    if (m_v4l2_capture) {
        m_v4l2_capture->setActive(false);
        Q_EMIT m_v4l2_capture->stop();
    }
    if (m_v4l2_capture_thread) {
        if (m_v4l2_capture_thread->isRunning()) {
            m_v4l2_capture_thread->quit();
            m_v4l2_capture_thread->wait();
        }
        delete m_v4l2_capture;
        m_v4l2_capture = nullptr;
        delete m_v4l2_capture_thread;
        m_v4l2_capture_thread = nullptr;
    } else {
        delete m_v4l2_capture;
        m_v4l2_capture = nullptr;
    }

    for (auto &kv : m_streams) {
        QThread *thread = kv.second.first;
        StreamOutput *stream = kv.second.second;
        if (thread) {
            if (thread->isRunning()) {
                thread->quit();
                thread->wait();
            }
            delete stream;
            delete thread;
        } else {
            delete stream;
        }
    }
    m_streams.clear();

    delete m_encoder;
    m_encoder = nullptr;

    cleanup_gl();
}

void RenderStream::watchdog()
{
    if (!m_encoding.load()) {
        return;
    }
    int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (m_prev_stats_ms > 0) {
        const double dtSec = static_cast<double>(now_ms - m_prev_stats_ms) / 1000.0;
        if (dtSec >= 0.5) {
            const uint64_t rCur = m_render_frame_count.load();
            const uint64_t eCur = m_encode_frame_count.load();
            m_measured_render_fps.store(static_cast<double>(rCur - m_prev_render_count) / dtSec);
            m_measured_encode_fps.store(static_cast<double>(eCur - m_prev_encode_count) / dtSec);
            m_measured_max_gap_ms.store(m_window_max_gap_ms.exchange(0));
            m_prev_render_count = rCur;
            m_prev_encode_count = eCur;
            m_prev_stats_ms = now_ms;
        }
    } else {
        m_prev_stats_ms = now_ms;
        m_prev_render_count = m_render_frame_count.load();
        m_prev_encode_count = m_encode_frame_count.load();
    }
    if (now_ms - m_last_render_ms.load() >= RENDERSTREAM_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(renderstream) << "no frame to render within watchdog timeout";
    }
}

void RenderStream::handleForceKeyframe() {
    m_force_keyframe.store(true);
}

void RenderStream::run()
{
    //qDebug(renderstream) << "RenderStream::run()";

    Q_ASSERT(window());
    Q_ASSERT(window()->width() > 0);
    Q_ASSERT(window()->height() > 0);

    // This is an attempt to automatically enable the texture/layer without
    // requiring it to be set in QML. It isn't strictly necessary, and it
    // requires private APIs, so it is behind a flag.
    #if defined(_TERRAPIN_QT_PRIVATE)
    QQuickItemPrivate *priv = static_cast<QQuickItemPrivate*>(QObjectPrivate::get(this));
    QQuickItemLayer *layer = priv->layer();
    layer->setEnabled(true);
    #endif

    Q_ASSERT(isTextureProvider());

    int cfgW = outputWidth();
    int cfgH = outputHeight();
    int envW = qEnvironmentVariableIntValue("TERRAPIN_WIDTH");
    int envH = qEnvironmentVariableIntValue("TERRAPIN_HEIGHT");
    m_frame_width = (cfgW > 0) ? cfgW : ((envW > 0) ? envW : static_cast<int>(width()));
    m_frame_height = (cfgH > 0) ? cfgH : ((envH > 0) ? envH : static_cast<int>(height()));
    m_frame_width &= ~1;
    m_frame_height &= ~1;
    m_target_fps = outputFramerate();

    Q_ASSERT(m_frame_width > 0);
    Q_ASSERT(m_frame_height > 0);

    m_running = true;

    init_encoder();
    startWsOutput();
    m_last_render_ms.store(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
    m_encoding.store(true);

    QObject::connect(this, &RenderStream::forceKeyframe, this, &RenderStream::handleForceKeyframe);

    QObject::connect(window(), &QQuickWindow::beforeRendering, this, &RenderStream::prepare, Qt::DirectConnection);
    QObject::connect(window(), &QQuickWindow::afterRendering, this, &RenderStream::render, Qt::DirectConnection);
    QObject::connect(window(), &QQuickWindow::sceneGraphInvalidated, this, &RenderStream::cleanup_gl, Qt::DirectConnection);

    m_watchdog.setSingleShot(false);
    m_watchdog.start(1000);
    QObject::connect(&m_watchdog, &QTimer::timeout, this, &RenderStream::watchdog);

    // Drift-free fixed-cadence output clock: polls every 8ms and triggers a scene repaint
    // precisely when the next target_fps deadline arrives, preventing PiP/UI repaints from
    // creating uneven frame gaps or stealing encode slots from the main camera.
    m_frame_pacer.setSingleShot(false);
    m_frame_pacer.setTimerType(Qt::PreciseTimer);
    QObject::connect(&m_frame_pacer, &QTimer::timeout, this, [this]() {
        if (!m_encoding.load() || !window() || !window()->isExposed()) {
            return;
        }
        if (m_inflight_fences.load() >= 2) {
            return;
        }
        const int64_t now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const int64_t next_ns = m_next_frame_ns.load(std::memory_order_relaxed);
        if (next_ns == 0 || (now_ns + 4000000LL) >= next_ns) {
            window()->update();
        }
    });
    m_frame_pacer.start(4);

    if (rtmpEnabled()) {
        startRtmpOutput();
    } else {
        setRtmpStatus(QStringLiteral("Off"));
    }
}

void RenderStream::init_encoder()
{
    if (m_encoder) {
        return;
    }

    const QString pref = qEnvironmentVariable("TERRAPIN_ENCODER", QStringLiteral("auto")).trimmed().toLower();
    const int bitrate = rtmpBitrateKbps() * 1000;

    bool useV4l2 = false;
    if (pref == QStringLiteral("v4l2")) {
        useV4l2 = true;
    } else if (pref == QStringLiteral("auto") || pref.isEmpty()) {
        useV4l2 = V4l2m2mh264::isAvailable();
    }

    if (useV4l2) {
        auto *v4l2 = new V4l2m2mh264(m_frame_width, m_frame_height, m_target_fps, bitrate);
        m_encoder = v4l2;

        m_v4l2_capture = new V4L2Capture;
        m_v4l2_capture->setH264Encoder(v4l2->get_encoder_fd());
        m_v4l2_capture->setMMAPBuffers(v4l2->getMMAPBuffers());
        m_v4l2_capture->setActive(true);

        QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_encoder, &VideoEncoder::h264DataReady);

        m_v4l2_capture_thread = new QThread();
        m_v4l2_capture_thread->setObjectName(m_v4l2_capture->metaObject()->className());
        m_v4l2_capture->moveToThread(m_v4l2_capture_thread);
        QObject::connect(m_v4l2_capture_thread, &QThread::started, m_v4l2_capture, &V4L2Capture::loop);
        m_v4l2_capture_thread->start();
    } else {
        m_encoder = new VaH264Encoder(m_frame_width, m_frame_height, m_target_fps, bitrate, pref);
    }

    m_encoderBackend = m_encoder->backendName();
    Q_EMIT encoderBackendChanged();
    qInfo(renderstream) << "Active encoder backend:" << m_encoderBackend
                        << m_frame_width << "x" << m_frame_height << "@" << m_target_fps << "fps";

    QObject::connect(m_encoder, &VideoEncoder::h264DataReady, this, [this](QByteArray, struct timeval) {
        m_last_h264_ms.store(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
        m_encode_frame_count.fetch_add(1, std::memory_order_relaxed);
    }, Qt::DirectConnection);

    if (!m_submit_running.exchange(true)) {
        m_submit_thread = std::thread(&RenderStream::submitLoop, this);
    }
}

void RenderStream::startWsOutput()
{
    if (m_streams.find("ws") != m_streams.end() || !m_encoder) {
        return;
    }
    auto *wsOut = new WSStreamOutput(StreamDestination::WS);
    auto *thread = new QThread();
    thread->setObjectName(wsOut->metaObject()->className());
    wsOut->moveToThread(thread);
    QObject::connect(thread, &QThread::started, wsOut, &StreamOutput::run);
    QObject::connect(m_encoder, &VideoEncoder::h264DataReady, wsOut, &StreamOutput::h264DataReceived);
    QObject::connect(wsOut, &WSStreamOutput::keyframeRequested, this, &RenderStream::requestKeyframe, Qt::DirectConnection);
    m_streams["ws"] = std::pair(thread, wsOut);
    thread->start();
}

void RenderStream::submitLoop()
{
    int consecutiveFenceFailures = 0;

    while (true) {
        PendingFrame pending;
        {
            std::unique_lock<std::mutex> lock(m_submit_mutex);
            m_submit_cv.wait(lock, [this]() {
                return !m_submit_running.load() || !m_submit_queue.empty();
            });
            if (!m_submit_running.load() && m_submit_queue.empty()) {
                return;
            }
            pending = m_submit_queue.front();
            m_submit_queue.pop_front();
        }

        if (pending.fence_fd >= 0) {
            struct pollfd pfd = { pending.fence_fd, POLLIN, 0 };
            int pret = 0;
            const auto waitStart = std::chrono::steady_clock::now();
            constexpr int kSliceMs = 100;
            constexpr int kMaxWaitMs = 1000;
            int waitedMs = 0;
            while (m_submit_running.load() && waitedMs < kMaxWaitMs) {
                pret = poll(&pfd, 1, kSliceMs);
                if (pret == -1 && errno == EINTR) {
                    continue;
                }
                if (pret != 0) {
                    break;
                }
                waitedMs = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - waitStart).count());
            }
            const int savedErrno = errno;
            close(pending.fence_fd);
            m_inflight_fences.fetch_sub(1);

            const bool fenceOk = (pret > 0) && ((pfd.revents & (POLLERR | POLLNVAL)) == 0);
            if (!fenceOk) {
                ++consecutiveFenceFailures;
                qWarning(renderstream) << "Native fence wait failed/timed out:"
                                       << "pret=" << pret << "revents=" << pfd.revents
                                       << "errno=" << savedErrno << "waitedMs=" << waitedMs
                                       << "consecutive=" << consecutiveFenceFailures;
                if (consecutiveFenceFailures >= 5 && !m_native_fence_disabled.exchange(true)) {
                    qWarning(renderstream) << "Disabling EGL native fence sync after"
                                           << consecutiveFenceFailures
                                           << "consecutive failures; falling back to glFinish()";
                }
                if (m_encoder) {
                    m_encoder->return_unused_buffer(pending.buf.index);
                }
                continue;
            }
            consecutiveFenceFailures = 0;
        } else {
            m_inflight_fences.fetch_sub(1);
        }

        if (!m_submit_running.load() || !m_encoding.load() || !m_encoder) {
            if (m_encoder) {
                m_encoder->return_unused_buffer(pending.buf.index);
            }
            continue;
        }

        try {
            m_encoder->queue_render_buffer(pending.buf);
        } catch (const std::exception &e) {
            qCritical(renderstream) << e.what();
        }
    }
}

void RenderStream::startRtmpOutput()
{
    stopRtmpOutput();

    init_encoder();

    AudioType audio = (rtmpAudioMode() == 1) ? AudioType::None : AudioType::AAC;
    GstStreamOutput *output = new GstStreamOutput(StreamDestination::RTMP, QStringLiteral("rtmp"), audio);
    QThread *thread = new QThread();
    thread->setObjectName(output->metaObject()->className());
    output->moveToThread(thread);
    QObject::connect(thread, &QThread::started, output, &StreamOutput::run);
    QObject::connect(m_encoder, &VideoEncoder::h264DataReady, output, &StreamOutput::h264DataReceived);
    QObject::connect(output, &GstStreamOutput::statusChanged, this, &RenderStream::setRtmpStatus, Qt::QueuedConnection);
    QObject::connect(output, &GstStreamOutput::keyframeRequested, this, &RenderStream::requestKeyframe, Qt::DirectConnection);
    setRtmpStatus(QStringLiteral("Connecting"));
    m_streams["rtmp"] = std::pair(thread, output);
    m_force_keyframe.store(true);
    thread->start();
}

void RenderStream::stopRtmpOutput()
{
    auto it = m_streams.find("rtmp");
    if (it != m_streams.end()) {
        QThread *thread = it->second.first;
        StreamOutput *stream = it->second.second;
        m_streams.erase(it);
        if (m_encoder && stream) {
            QObject::disconnect(m_encoder, &VideoEncoder::h264DataReady, stream, &StreamOutput::h264DataReceived);
        }
        if (thread) {
            if (thread->isRunning()) {
                QMetaObject::invokeMethod(stream, "stop", Qt::QueuedConnection);
                thread->quit();
                thread->wait();
            }
            delete stream;
            delete thread;
        } else {
            delete stream;
        }
    }

    setRtmpStatus(QStringLiteral("Off"));
}

static GLuint compileShader(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    glCheck("glCreateShader");
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint isCompiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE) {
        GLint maxLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &maxLength);
        if (maxLength > 0) {
            std::vector<GLchar> errorLog(maxLength);
            glGetShaderInfoLog(shader, maxLength, &maxLength, errorLog.data());
            qCritical(renderstream) << errorLog.data();
        }
        glDeleteShader(shader);
        throw std::runtime_error("shader compile failed");
    }
    return shader;
}

static GLuint linkProgram(GLuint vertexShader, const char *fragmentSource)
{
    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    glDeleteShader(fragmentShader);

    GLint isLinked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &isLinked);
    if (isLinked == GL_FALSE) {
        GLint maxLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &maxLength);
        if (maxLength > 0) {
            std::vector<GLchar> errorLog(maxLength);
            glGetProgramInfoLog(program, maxLength, &maxLength, errorLog.data());
            qCritical(renderstream) << errorLog.data();
        }
        glDeleteProgram(program);
        throw std::runtime_error("shader program link failed");
    }

    glUseProgram(program);
    GLint loc = glGetUniformLocation(program, "screenTexture");
    if (loc >= 0) {
        glUniform1i(loc, 0);
    }
    glUseProgram(0);
    return program;
}

void RenderStream::init_gl()
{
    m_eglCreateImage = reinterpret_cast<PFNEGLCREATEIMAGEPROC>(eglGetProcAddress("eglCreateImage"));
    Q_ASSERT(m_eglCreateImage);

    m_eglDestroyImage = reinterpret_cast<PFNEGLDESTROYIMAGEPROC>(eglGetProcAddress("eglDestroyImage"));
    Q_ASSERT(m_eglDestroyImage);

    m_glEGLImageTargetTexture2DOES = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    Q_ASSERT(m_glEGLImageTargetTexture2DOES);

    EGLDisplay eglDisplay = eglGetCurrentDisplay();
    const char *eglExts = (eglDisplay != EGL_NO_DISPLAY) ? eglQueryString(eglDisplay, EGL_EXTENSIONS) : nullptr;
    if (eglExts && strstr(eglExts, "EGL_ANDROID_native_fence_sync") != nullptr) {
        m_eglCreateSyncKHR = reinterpret_cast<PFNEGLCREATESYNCKHRPROC>(eglGetProcAddress("eglCreateSyncKHR"));
        m_eglDestroySyncKHR = reinterpret_cast<PFNEGLDESTROYSYNCKHRPROC>(eglGetProcAddress("eglDestroySyncKHR"));
        m_eglDupNativeFenceFDANDROID = reinterpret_cast<PFNEGLDUPNATIVEFENCEFDANDROIDPROC>(eglGetProcAddress("eglDupNativeFenceFDANDROID"));
    }

#if defined(_TERRAPIN_GL_DEBUG)
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    Q_ASSERT(ctx && ctx->hasExtension(QByteArrayLiteral("GL_KHR_debug")));

    m_gl_logger = new QOpenGLDebugLogger(nullptr);
    m_gl_logger->initialize();

    QObject::connect(m_gl_logger, &QOpenGLDebugLogger::messageLogged, [](const QOpenGLDebugMessage &debugMessage) {
        qDebug(renderstream) << "GL:" << debugMessage;
    });

    m_gl_logger->startLogging();

    const QList<QOpenGLDebugMessage> messages = m_gl_logger->loggedMessages();
    for (const QOpenGLDebugMessage &debugMessage : messages) {
        qDebug(renderstream) << "GL:" << debugMessage;
    }
#endif

    const char *vertex_shader_source = R"glsl(
        #version 300 es
        layout(location = 0) in vec2 in_position;
        layout(location = 1) in vec2 in_TexCoord;
        out vec2 vTexCoord;
        void main() {
            gl_Position = vec4(in_position, 0.0, 1.0);
            vTexCoord = in_TexCoord;
        }
    )glsl";

    const char *y_fragment_shader_source = R"glsl(
        #version 300 es
        precision mediump float;
        uniform sampler2D screenTexture;
        in vec2 vTexCoord;
        out float outY;
        void main() {
            vec3 rgb = texture(screenTexture, vTexCoord).rgb;
            outY = dot(rgb, vec3(0.182586, 0.614231, 0.062007)) + 0.062745;
        }
    )glsl";

    const char *uv_fragment_shader_source = R"glsl(
        #version 300 es
        precision mediump float;
        uniform sampler2D screenTexture;
        in vec2 vTexCoord;
        out vec2 outUV;
        void main() {
            vec3 rgb = texture(screenTexture, vTexCoord).rgb;
            outUV = vec2(
                dot(rgb, vec3(-0.100644, -0.338572,  0.439216)) + 0.501961,
                dot(rgb, vec3( 0.439216, -0.398942, -0.040274)) + 0.501961
            );
        }
    )glsl";

    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertex_shader_source);
    try {
        m_y_program = linkProgram(vertexShader, y_fragment_shader_source);
        m_uv_program = linkProgram(vertexShader, uv_fragment_shader_source);
    } catch (...) {
        glDeleteShader(vertexShader);
        if (m_y_program != 0) {
            glDeleteProgram(m_y_program);
            m_y_program = 0;
        }
        throw;
    }
    glDeleteShader(vertexShader);

    glGenSamplers(1, &m_linear_sampler);
    glSamplerParameteri(m_linear_sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(m_linear_sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(m_linear_sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(m_linear_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    static const GLfloat kSquareVertices[] = {
        -1.0f, -1.0f,
        1.0f, -1.0f,
        -1.0f, 1.0f,
        1.0f, 1.0f};

    static const GLfloat kTexCoords[] = {
        0.0f, 0.0f,
        1.0f, 0.0f,
        0.0f, 1.0f,
        1.0f, 1.0f};

    glGenVertexArrays(1, &m_vao);
    glBindVertexArray(m_vao);

    glGenBuffers(1, &m_vbo_positions);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo_positions);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kSquareVertices), kSquareVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);

    glGenBuffers(1, &m_vbo_texcoords);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo_texcoords);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kTexCoords), kTexCoords, GL_STATIC_DRAW);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void RenderStream::prepare()
{
}

bool RenderStream::ensureSlotFbos(EGLDisplay eglDisplay, const DMABufBuffer &buf)
{
    size_t idx = static_cast<size_t>(buf.index);
    if (idx >= m_y_fbo.size()) {
        m_y_fbo.resize(idx + 1, 0);
        m_y_tex.resize(idx + 1, 0);
        m_uv_fbo.resize(idx + 1, 0);
        m_uv_tex.resize(idx + 1, 0);
    }

    auto createPlaneFbo = [&](GLuint &fbo, GLuint &tex, int width, int height, uint32_t fourcc, int offset) -> bool {
        if (fbo != 0 && tex != 0) {
            return true;
        }
        EGLAttrib const attribs[] = {
            EGL_WIDTH, width,
            EGL_HEIGHT, height,
            EGL_LINUX_DRM_FOURCC_EXT, static_cast<EGLAttrib>(fourcc),
            EGL_DMA_BUF_PLANE0_FD_EXT, buf.fd,
            EGL_DMA_BUF_PLANE0_OFFSET_EXT, offset,
            EGL_DMA_BUF_PLANE0_PITCH_EXT, buf.plane_pitch,
            EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, static_cast<EGLAttrib>(DRM_FORMAT_MOD_LINEAR & 0xFFFFFFFFULL),
            EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, static_cast<EGLAttrib>(DRM_FORMAT_MOD_LINEAR >> 32),
            EGL_NONE
        };

        EGLImage image = m_eglCreateImage(eglDisplay, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, nullptr, attribs);
        eglCheck("eglCreateImage");
        if (image == EGL_NO_IMAGE) {
            qCritical(renderstream) << "eglCreateImage failed for fourcc" << Qt::hex << fourcc;
            return false;
        }

        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        m_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, static_cast<GLeglImageOES>(image));
        glCheck("glEGLImageTargetTexture2DOES");
        m_eglDestroyImage(eglDisplay, image);
        eglCheck("eglDestroyImage");

        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        glCheck("glFramebufferTexture2D");

        GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            qCritical(renderstream) << "NV12 FBO incomplete:" << Qt::hex << status;
            glDeleteFramebuffers(1, &fbo);
            glDeleteTextures(1, &tex);
            fbo = 0;
            tex = 0;
            return false;
        }
        return true;
    };

    if (!createPlaneFbo(m_y_fbo[idx], m_y_tex[idx], m_frame_width, m_frame_height, DRM_FORMAT_R8, 0)) {
        return false;
    }
    if (!createPlaneFbo(m_uv_fbo[idx], m_uv_tex[idx], m_frame_width / 2, m_frame_height / 2, DRM_FORMAT_GR88, buf.uv_offset)) {
        return false;
    }
    return true;
}

void RenderStream::render()
{
    if (!m_encoding.load() || !m_encoder) {
        return;
    }

    const int64_t now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const int64_t now_ms = now_ns / 1000000LL;
    m_last_render_ms.store(now_ms);

    // Fixed-cadence output clock: ignore intermediate QML/PiP repaints until the next
    // frame deadline (with 7ms early snap window so Qt's 16.67ms repaint tick never
    // misses a 33.33ms deadline and jumps to 50ms).
    const int64_t period_ns = 1000000000LL / std::max(10, m_target_fps);
    const int64_t next_ns = m_next_frame_ns.load(std::memory_order_relaxed);
    if (next_ns > 0 && (now_ns + 7000000LL) < next_ns) {
        return;
    }

    // Backpressure: allow up to 2 in-flight GPU NV12 render passes (double-buffered pipelining
    // across our 5 GBM slots) while preventing command-ring saturation & fence timeout spirals.
    if (!m_native_fence_disabled.load() && m_inflight_fences.load() >= 2) {
        m_dropped_busy_total.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    Q_ASSERT(m_frame_width != 0);
    Q_ASSERT(m_frame_height != 0);

    QSGTextureProvider *provider = textureProvider();
    QSGTexture *texture = provider ? provider->texture() : nullptr;
    if (!texture) {
        return;
    }

    auto *glTex = texture->nativeInterface<QNativeInterface::QSGOpenGLTexture>();
    if (!glTex) {
        return;
    }

    DMABufBuffer dmabuf_buffer;
    if (!m_encoder->try_get_render_buffer(dmabuf_buffer)) {
        m_dropped_busy_total.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    if (m_force_keyframe.exchange(false)) {
        dmabuf_buffer.force_keyframe = true;
    }

    EGLDisplay eglDisplay = eglGetCurrentDisplay();
    if (eglDisplay == EGL_NO_DISPLAY || dmabuf_buffer.index < 0) {
        m_encoder->return_unused_buffer(dmabuf_buffer.index);
        return;
    }

    window()->beginExternalCommands();
    struct ExternalCommandsGuard {
        QQuickWindow *win;
        ~ExternalCommandsGuard() { if (win) win->endExternalCommands(); }
    } extGuard{window()};

    if (!m_init_gl) {
        qInfo(renderstream) << "First render() initializing GL for" << m_frame_width << "x" << m_frame_height;
        m_init_gl = true;
        init_gl();
        qInfo(renderstream) << "init_gl() done; nativeFence="
                            << (m_eglCreateSyncKHR && m_eglDupNativeFenceFDANDROID && m_eglDestroySyncKHR);
    }

    if (!ensureSlotFbos(eglDisplay, dmabuf_buffer)) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        m_encoder->return_unused_buffer(dmabuf_buffer.index);
        return;
    }

    size_t idx = static_cast<size_t>(dmabuf_buffer.index);
    GLuint qTexId = glTex->nativeTexture();
    const GLenum colorAtt = GL_COLOR_ATTACHMENT0;

    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, qTexId);
    glBindSampler(0, m_linear_sampler);
    glBindVertexArray(m_vao);

    glBindFramebuffer(GL_FRAMEBUFFER, m_y_fbo[idx]);
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &colorAtt);
    glViewport(0, 0, m_frame_width, m_frame_height);
    glUseProgram(m_y_program);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glBindFramebuffer(GL_FRAMEBUFFER, m_uv_fbo[idx]);
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &colorAtt);
    glViewport(0, 0, m_frame_width / 2, m_frame_height / 2);
    glUseProgram(m_uv_program);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glBindSampler(0, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    const bool logFirst = (m_last_submit_ms == 0);
    if (m_last_submit_ms > 0) {
        const int64_t gap = now_ms - m_last_submit_ms;
        int64_t curMax = m_window_max_gap_ms.load(std::memory_order_relaxed);
        while (gap > curMax && !m_window_max_gap_ms.compare_exchange_weak(curMax, gap)) {}
    }
    m_last_submit_ms = now_ms;
    m_last_submit_steady_ms.store(now_ms, std::memory_order_relaxed);
    int64_t updated_next_ns = (next_ns > 0) ? (next_ns + period_ns) : (now_ns + period_ns);
    if (updated_next_ns < now_ns - period_ns) {
        updated_next_ns = now_ns + period_ns;
    }
    m_next_frame_ns.store(updated_next_ns, std::memory_order_relaxed);
    m_render_frame_count.fetch_add(1, std::memory_order_relaxed);

    if (!m_native_fence_disabled.load() &&
        m_eglCreateSyncKHR && m_eglDupNativeFenceFDANDROID && m_eglDestroySyncKHR &&
        m_submit_running.load()) {
        EGLSyncKHR sync = m_eglCreateSyncKHR(eglDisplay, EGL_SYNC_NATIVE_FENCE_ANDROID, nullptr);
        glFlush();
        int fence_fd = (sync != EGL_NO_SYNC_KHR) ? m_eglDupNativeFenceFDANDROID(eglDisplay, sync) : -1;
        if (sync != EGL_NO_SYNC_KHR) {
            m_eglDestroySyncKHR(eglDisplay, sync);
        }
        if (fence_fd >= 0) {
            m_inflight_fences.fetch_add(1);
            {
                std::lock_guard<std::mutex> lock(m_submit_mutex);
                m_submit_queue.push_back(PendingFrame{dmabuf_buffer, fence_fd});
            }
            m_submit_cv.notify_one();
            if (logFirst) {
                qInfo(renderstream) << "First frame queued to encoder via native fence";
            }
            return;
        }
    }

    glFinish();
    try {
        m_encoder->queue_render_buffer(dmabuf_buffer);
        if (logFirst) {
            qInfo(renderstream) << "First frame queued to encoder via glFinish";
        }
    } catch (const std::exception &e) {
        qCritical(renderstream) << e.what();
    }
}
