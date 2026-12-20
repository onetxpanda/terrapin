#include "va_h264_encoder.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#include <fcntl.h>
#include <unistd.h>
#include <time.h>

#include <gst/video/video.h>

#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(vah264enc)
Q_LOGGING_CATEGORY(vah264enc, "vah264enc")

namespace {

constexpr int kBufferCount = 5;

bool hasGstElement(const char *name) {
    GstElementFactory *f = gst_element_factory_find(name);
    if (!f) {
        return false;
    }
    gst_object_unref(f);
    return true;
}

} // namespace

QString VaH264Encoder::pickBackend(const QString &preferredBackend) {
    const QString pref = preferredBackend.trimmed().toLower();
    if (pref == QStringLiteral("va") || pref == QStringLiteral("vaapi")) {
        if (hasGstElement("vah264lpenc")) return QStringLiteral("vah264lpenc");
        if (hasGstElement("vah264enc")) return QStringLiteral("vah264enc");
        return QString();
    }
    if (pref == QStringLiteral("vah264enc")) {
        return hasGstElement("vah264enc") ? QStringLiteral("vah264enc") : QString();
    }
    if (pref == QStringLiteral("vah264lpenc")) {
        return hasGstElement("vah264lpenc") ? QStringLiteral("vah264lpenc") : QString();
    }
    if (pref == QStringLiteral("nvenc")) {
        return hasGstElement("nvh264enc") ? QStringLiteral("nvh264enc") : QString();
    }
    if (pref == QStringLiteral("software") || pref == QStringLiteral("x264")) {
        return hasGstElement("x264enc") ? QStringLiteral("x264enc") : QString();
    }
    if (hasGstElement("vah264lpenc")) {
        return QStringLiteral("vah264lpenc");
    }
    if (hasGstElement("vah264enc")) {
        return QStringLiteral("vah264enc");
    }
    if (hasGstElement("nvh264enc")) {
        return QStringLiteral("nvh264enc");
    }
    if (hasGstElement("x264enc")) {
        return QStringLiteral("x264enc");
    }
    return QString();
}

bool VaH264Encoder::isAvailable(const QString &preferredBackend) {
    return !pickBackend(preferredBackend).isEmpty();
}

VaH264Encoder::VaH264Encoder(int width, int height, int framerate, int bitrate, const QString &preferredBackend)
    : VideoEncoder(nullptr),
      m_width(width),
      m_height(height),
      m_framerate(framerate > 0 ? framerate : 30),
      m_bitrate(bitrate > 0 ? bitrate : 4000000)
{
    m_backendName = pickBackend(preferredBackend);
    if (m_backendName.isEmpty()) {
        throw std::runtime_error("No GStreamer H.264 encoder (vah264enc / nvh264enc / x264enc) available");
    }

    initGbmBuffers();
    initPipeline();
    qInfo(vah264enc) << "Initialized" << m_backendName << m_width << "x" << m_height << "@" << m_framerate
                     << "fps inputCaps=" << capsModeName(m_caps_mode);
}

const char *VaH264Encoder::capsModeName(InputCapsMode mode) {
    switch (mode) {
    case InputCapsMode::DmabufDrm: return "DMABuf(DMA_DRM/NV12)";
    case InputCapsMode::DmabufNv12: return "DMABuf(NV12)";
    case InputCapsMode::RawNv12: return "Raw(NV12)";
    }
    return "Unknown";
}

VaH264Encoder::~VaH264Encoder() {
    m_running.store(false);

    {
        GstElement *srcRef = nullptr;
        GstElement *pipeRef = nullptr;
        {
            std::lock_guard<std::mutex> lock(m_pipe_mutex);
            if (m_appsrc) srcRef = static_cast<GstElement *>(gst_object_ref(m_appsrc));
            if (m_pipeline) pipeRef = static_cast<GstElement *>(gst_object_ref(m_pipeline));
        }
        if (srcRef) {
            gst_app_src_end_of_stream(GST_APP_SRC(srcRef));
            gst_object_unref(srcRef);
        }
        if (pipeRef) {
            gst_element_set_state(pipeRef, GST_STATE_NULL);
            gst_object_unref(pipeRef);
        }
    }
    if (m_pull_thread.joinable()) {
        m_pull_thread.join();
    }

    {
        std::lock_guard<std::mutex> lock(m_pipe_mutex);
        teardownPipelineLocked();
    }
    if (m_dmabuf_alloc) {
        gst_object_unref(m_dmabuf_alloc);
        m_dmabuf_alloc = nullptr;
    }

    std::lock_guard<std::mutex> lock(m_slot_mutex);
    for (Slot &slot : m_slots) {
        if (slot.fd >= 0) {
            close(slot.fd);
            slot.fd = -1;
        }
        if (slot.bo) {
            gbm_bo_destroy(slot.bo);
            slot.bo = nullptr;
        }
    }
    m_slots.clear();
    m_free_indices.clear();

    if (m_gbm) {
        gbm_device_destroy(m_gbm);
        m_gbm = nullptr;
    }
    if (m_drm_fd >= 0) {
        close(m_drm_fd);
        m_drm_fd = -1;
    }
}

void VaH264Encoder::initGbmBuffers() {
    const char *drmPath = std::getenv("LIBVA_DRM_DEVICE");
    if (!drmPath || !*drmPath) {
        drmPath = std::getenv("TERRAPIN_DRM_DEVICE");
    }
    if (!drmPath || !*drmPath) {
        drmPath = "/dev/dri/renderD128";
    }

    m_drm_fd = open(drmPath, O_RDWR | O_CLOEXEC);
    if (m_drm_fd < 0) {
        throw std::runtime_error(std::string("Failed to open DRM render node: ") + drmPath);
    }

    m_gbm = gbm_create_device(m_drm_fd);
    if (!m_gbm) {
        close(m_drm_fd);
        m_drm_fd = -1;
        throw std::runtime_error("gbm_create_device failed");
    }

    const uint32_t totalRows = static_cast<uint32_t>(m_height + (m_height / 2));
    m_slots.resize(kBufferCount);

    for (int i = 0; i < kBufferCount; ++i) {
        gbm_bo *bo = gbm_bo_create(m_gbm, static_cast<uint32_t>(m_width), totalRows,
                                   GBM_FORMAT_R8, GBM_BO_USE_LINEAR | GBM_BO_USE_RENDERING);
        if (!bo) {
            bo = gbm_bo_create(m_gbm, static_cast<uint32_t>(m_width), totalRows,
                               GBM_FORMAT_R8, GBM_BO_USE_LINEAR);
        }
        if (!bo) {
            throw std::runtime_error("gbm_bo_create failed for linear NV12 buffer");
        }

        int fd = gbm_bo_get_fd(bo);
        if (fd < 0) {
            gbm_bo_destroy(bo);
            throw std::runtime_error("gbm_bo_get_fd failed");
        }

        int stride = static_cast<int>(gbm_bo_get_stride(bo));
        Slot &slot = m_slots[i];
        slot.bo = bo;
        slot.fd = fd;
        slot.stride = stride;
        slot.uv_offset = stride * m_height;
        slot.sizeimage = stride * static_cast<int>(totalRows);
        m_free_indices.push_back(i);
    }
}

void VaH264Encoder::teardownPipelineLocked() {
    if (m_appsrc) {
        gst_object_unref(m_appsrc);
        m_appsrc = nullptr;
    }
    if (m_vpost) {
        gst_object_unref(m_vpost);
        m_vpost = nullptr;
    }
    if (m_enc) {
        gst_object_unref(m_enc);
        m_enc = nullptr;
    }
    if (m_appsink) {
        gst_object_unref(m_appsink);
        m_appsink = nullptr;
    }
    if (m_pipeline) {
        gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
    }
}

bool VaH264Encoder::buildPipelineFor(const QString &backend, InputCapsMode mode) {
    const int kbps = std::max(500, m_bitrate / 1000);
    const int gopFrames = std::max(1, m_framerate * 2); // 2-second GOP (YouTube Live recommended)
    QString encChain;
    if (backend == QStringLiteral("vah264enc") || backend == QStringLiteral("vah264lpenc")) {
        QString postproc = hasGstElement("vapostproc") ? QStringLiteral("vapostproc name=vpost ! ") : QString();
        encChain = QStringLiteral("%1%2 name=enc bitrate=%3 key-int-max=%4 rate-control=cbr b-frames=0 target-usage=4")
            .arg(postproc, backend).arg(kbps).arg(gopFrames);
    } else if (backend == QStringLiteral("nvh264enc")) {
        encChain = QStringLiteral("nvh264enc name=enc bitrate=%1 gop-size=%2 preset=p5 repeat-sequence-header=true")
            .arg(kbps).arg(gopFrames);
    } else {
        encChain = QStringLiteral("x264enc name=enc tune=zerolatency speed-preset=veryfast bitrate=%1 key-int-max=%2 bframes=0")
            .arg(kbps).arg(gopFrames);
    }

    QString inputCaps;
    switch (mode) {
    case InputCapsMode::DmabufDrm:
        inputCaps = QStringLiteral(
            "video/x-raw(memory:DMABuf),format=DMA_DRM,drm-format=NV12,width=%1,height=%2,framerate=%3/1,colorimetry=bt709"
        ).arg(m_width).arg(m_height).arg(m_framerate);
        break;
    case InputCapsMode::DmabufNv12:
        inputCaps = QStringLiteral(
            "video/x-raw(memory:DMABuf),format=NV12,width=%1,height=%2,framerate=%3/1,colorimetry=bt709"
        ).arg(m_width).arg(m_height).arg(m_framerate);
        break;
    case InputCapsMode::RawNv12:
        inputCaps = QStringLiteral(
            "video/x-raw,format=NV12,width=%1,height=%2,framerate=%3/1,colorimetry=bt709"
        ).arg(m_width).arg(m_height).arg(m_framerate);
        break;
    }

    const QString desc = QStringLiteral(
        "appsrc name=src is-live=true format=time do-timestamp=false block=false max-buffers=4 ! "
        "%1 ! "
        "%2 ! "
        "video/x-h264,profile=high ! "
        "h264parse config-interval=-1 ! "
        "video/x-h264,stream-format=byte-stream,alignment=au ! "
        "appsink name=sink sync=false emit-signals=false max-buffers=4 drop=true"
    ).arg(inputCaps, encChain);

    GError *err = nullptr;
    GstElement *pipe = gst_parse_launch(desc.toUtf8().constData(), &err);
    if (err || !pipe) {
        QString msg = err ? QString::fromUtf8(err->message) : QStringLiteral("unknown parse error");
        qWarning(vah264enc) << "Failed to parse encoder pipeline for" << backend << capsModeName(mode) << ":" << msg;
        if (err) g_error_free(err);
        if (pipe) gst_object_unref(pipe);
        return false;
    }

    GstElement *src = gst_bin_get_by_name(GST_BIN(pipe), "src");
    GstElement *vpost = gst_bin_get_by_name(GST_BIN(pipe), "vpost");
    GstElement *enc = gst_bin_get_by_name(GST_BIN(pipe), "enc");
    GstElement *sink = gst_bin_get_by_name(GST_BIN(pipe), "sink");
    if (!src || !enc || !sink) {
        if (src) gst_object_unref(src);
        if (vpost) gst_object_unref(vpost);
        if (enc) gst_object_unref(enc);
        if (sink) gst_object_unref(sink);
        gst_object_unref(pipe);
        return false;
    }

    if (gst_element_set_state(pipe, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        qWarning(vah264enc) << "Failed to start encoder pipeline for" << backend << capsModeName(mode);
        gst_element_set_state(pipe, GST_STATE_NULL);
        gst_object_unref(src);
        if (vpost) gst_object_unref(vpost);
        gst_object_unref(enc);
        gst_object_unref(sink);
        gst_object_unref(pipe);
        return false;
    }

    std::lock_guard<std::mutex> lock(m_pipe_mutex);
    m_backendName = backend;
    m_caps_mode = mode;
    m_dmabuf_caps.store(mode != InputCapsMode::RawNv12);
    m_pipeline = pipe;
    m_appsrc = src;
    m_vpost = vpost;
    m_enc = enc;
    m_appsink = sink;
    return true;
}

void VaH264Encoder::initPipeline() {
    m_dmabuf_alloc = gst_dmabuf_allocator_new();
    if (!m_dmabuf_alloc) {
        throw std::runtime_error("gst_dmabuf_allocator_new failed");
    }

    auto tryBackend = [&](const QString &backend) -> bool {
        const bool isVa = (backend == QStringLiteral("vah264enc") || backend == QStringLiteral("vah264lpenc"));
        if (isVa) {
            if (buildPipelineFor(backend, InputCapsMode::DmabufDrm)) return true;
            if (buildPipelineFor(backend, InputCapsMode::DmabufNv12)) return true;
        }
        return buildPipelineFor(backend, InputCapsMode::RawNv12);
    };

    if (!tryBackend(m_backendName)) {
        bool recovered = false;
        if (m_backendName == QStringLiteral("vah264lpenc") && hasGstElement("vah264enc")) {
            qWarning(vah264enc) << "Falling back from vah264lpenc to vah264enc";
            recovered = tryBackend(QStringLiteral("vah264enc"));
        }
        if (!recovered) {
            throw std::runtime_error("VaH264Encoder failed to start pipeline");
        }
    }

    m_running.store(true);
    m_pull_thread = std::thread(&VaH264Encoder::pullLoop, this);
}

bool VaH264Encoder::rebuildWithFallbackMode() {
    InputCapsMode nextMode = InputCapsMode::RawNv12;
    QString backend;
    GstElement *oldPipe = nullptr;
    GstElement *oldSrc = nullptr;
    GstElement *oldVpost = nullptr;
    GstElement *oldEnc = nullptr;
    GstElement *oldSink = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_pipe_mutex);
        if (m_caps_mode == InputCapsMode::RawNv12) {
            return false;
        }
        nextMode = (m_caps_mode == InputCapsMode::DmabufDrm)
            ? InputCapsMode::DmabufNv12
            : InputCapsMode::RawNv12;
        backend = m_backendName;
        oldPipe = m_pipeline; m_pipeline = nullptr;
        oldSrc = m_appsrc; m_appsrc = nullptr;
        oldVpost = m_vpost; m_vpost = nullptr;
        oldEnc = m_enc; m_enc = nullptr;
        oldSink = m_appsink; m_appsink = nullptr;
    }

    if (oldSrc) gst_app_src_end_of_stream(GST_APP_SRC(oldSrc));
    if (oldPipe) gst_element_set_state(oldPipe, GST_STATE_NULL);
    if (oldSrc) gst_object_unref(oldSrc);
    if (oldVpost) gst_object_unref(oldVpost);
    if (oldEnc) gst_object_unref(oldEnc);
    if (oldSink) gst_object_unref(oldSink);
    if (oldPipe) gst_object_unref(oldPipe);

    m_fallback_requested.store(false);
    qWarning(vah264enc) << "Retrying encoder" << backend << "with inputCaps=" << capsModeName(nextMode);
    if (buildPipelineFor(backend, nextMode)) {
        return true;
    }
    if (nextMode != InputCapsMode::RawNv12) {
        qWarning(vah264enc) << "Falling back encoder" << backend << "to Raw(NV12)";
        return buildPipelineFor(backend, InputCapsMode::RawNv12);
    }
    return false;
}

void VaH264Encoder::logNegotiatedCaps() {
    GstElement *vpostRef = nullptr;
    GstElement *encRef = nullptr;
    InputCapsMode mode = InputCapsMode::RawNv12;
    {
        std::lock_guard<std::mutex> lock(m_pipe_mutex);
        if (m_vpost) vpostRef = static_cast<GstElement *>(gst_object_ref(m_vpost));
        if (m_enc) encRef = static_cast<GstElement *>(gst_object_ref(m_enc));
        mode = m_caps_mode;
    }
    auto padCapsStr = [](GstElement *elem, const char *padName) -> QString {
        if (!elem) return QStringLiteral("(none)");
        GstPad *pad = gst_element_get_static_pad(elem, padName);
        if (!pad) return QStringLiteral("(no pad)");
        GstCaps *caps = gst_pad_get_current_caps(pad);
        QString out = QStringLiteral("(none)");
        if (caps) {
            gchar *s = gst_caps_to_string(caps);
            if (s) {
                out = QString::fromUtf8(s);
                g_free(s);
            }
            gst_caps_unref(caps);
        }
        gst_object_unref(pad);
        return out;
    };
    const QString vpostSink = padCapsStr(vpostRef, "sink");
    const QString encSink = padCapsStr(encRef, "sink");
    if (vpostRef) gst_object_unref(vpostRef);
    if (encRef) gst_object_unref(encRef);
    qInfo(vah264enc) << "Encoder negotiated caps mode=" << capsModeName(mode)
                     << "vpostSink=" << vpostSink
                     << "encSink=" << encSink;
}

void VaH264Encoder::onBufferReleased(gpointer data) {
    auto *cookie = static_cast<ReleaseCookie *>(data);
    if (!cookie) {
        return;
    }
    if (cookie->self) {
        cookie->self->return_unused_buffer(cookie->index);
    }
    delete cookie;
}

bool VaH264Encoder::try_get_render_buffer(DMABufBuffer &buffer) {
    std::lock_guard<std::mutex> lock(m_slot_mutex);
    if (m_free_indices.empty()) {
        return false;
    }

    int idx = m_free_indices.front();
    m_free_indices.pop_front();
    if (idx < 0 || static_cast<size_t>(idx) >= m_slots.size() || m_slots[idx].fd < 0) {
        return false;
    }

    const Slot &slot = m_slots[idx];
    buffer = DMABufBuffer{};
    buffer.index = idx;
    buffer.fd = slot.fd;
    buffer.plane_pitch = slot.stride;
    buffer.uv_offset = slot.uv_offset;
    buffer.sizeimage = slot.sizeimage;
    buffer.offset = 0;
    buffer.force_keyframe = false;
    return true;
}

void VaH264Encoder::return_unused_buffer(int index) {
    if (index < 0) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_slot_mutex);
    if (static_cast<size_t>(index) < m_slots.size()) {
        m_free_indices.push_back(index);
    }
}

void VaH264Encoder::queue_render_buffer(DMABufBuffer &buffer) {
    GstElement *appsrcRef = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_pipe_mutex);
        if (m_running.load() && m_appsrc && buffer.index >= 0) {
            appsrcRef = static_cast<GstElement *>(gst_object_ref(m_appsrc));
        }
    }
    if (!appsrcRef) {
        return_unused_buffer(buffer.index);
        return;
    }

    if (buffer.force_keyframe) {
        GstEvent *ev = gst_video_event_new_downstream_force_key_unit(
            GST_CLOCK_TIME_NONE, GST_CLOCK_TIME_NONE, GST_CLOCK_TIME_NONE, TRUE, 0);
        GstPad *srcpad = gst_element_get_static_pad(appsrcRef, "src");
        if (srcpad) {
            gst_pad_push_event(srcpad, ev);
            gst_object_unref(srcpad);
        } else {
            gst_event_unref(ev);
        }
    }

    GstMemory *mem = gst_dmabuf_allocator_alloc_with_flags(
        m_dmabuf_alloc, buffer.fd, static_cast<gsize>(buffer.sizeimage), GST_FD_MEMORY_FLAG_DONT_CLOSE);
    if (!mem) {
        gst_object_unref(appsrcRef);
        return_unused_buffer(buffer.index);
        throw std::runtime_error("gst_dmabuf_allocator_alloc_with_flags failed");
    }

    GstBuffer *gstbuf = gst_buffer_new();
    gst_buffer_append_memory(gstbuf, mem);

    gsize offsets[2] = { 0, static_cast<gsize>(buffer.uv_offset) };
    gint strides[2] = { buffer.plane_pitch, buffer.plane_pitch };
    gst_buffer_add_video_meta_full(
        gstbuf, GST_VIDEO_FRAME_FLAG_NONE, GST_VIDEO_FORMAT_NV12,
        static_cast<guint>(m_width), static_cast<guint>(m_height),
        2, offsets, strides);

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    GstClockTime pts = static_cast<GstClockTime>(ts.tv_sec) * GST_SECOND + static_cast<GstClockTime>(ts.tv_nsec);
    GST_BUFFER_PTS(gstbuf) = pts;
    GST_BUFFER_DURATION(gstbuf) = GST_SECOND / static_cast<GstClockTime>(m_framerate);

    static const GQuark releaseQuark = g_quark_from_static_string("terrapin-va-slot-release");
    auto *cookie = new ReleaseCookie{this, buffer.index};
    gst_mini_object_set_qdata(GST_MINI_OBJECT(gstbuf), releaseQuark, cookie, &VaH264Encoder::onBufferReleased);

    GstFlowReturn flow = gst_app_src_push_buffer(GST_APP_SRC(appsrcRef), gstbuf);
    gst_object_unref(appsrcRef);
    if (flow != GST_FLOW_OK) {
        qWarning(vah264enc) << "appsrc push returned" << flow;
        if (m_dmabuf_caps.load() && !m_first_encoded.load()) {
            m_fallback_requested.store(true);
        }
    }
}

void VaH264Encoder::set_bitrate(int bitrate) {
    m_bitrate = bitrate;
    GstElement *encRef = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_pipe_mutex);
        if (m_enc) {
            encRef = static_cast<GstElement *>(gst_object_ref(m_enc));
        }
    }
    if (!encRef) {
        return;
    }
    guint kbps = static_cast<guint>(std::max(500, bitrate / 1000));
    g_object_set(G_OBJECT(encRef), "bitrate", kbps, nullptr);
    gst_object_unref(encRef);
}

void VaH264Encoder::pullLoop() {
    while (m_running.load()) {
        GstElement *sinkRef = nullptr;
        GstElement *pipeRef = nullptr;
        {
            std::lock_guard<std::mutex> lock(m_pipe_mutex);
            if (m_appsink) sinkRef = static_cast<GstElement *>(gst_object_ref(m_appsink));
            if (m_pipeline) pipeRef = static_cast<GstElement *>(gst_object_ref(m_pipeline));
        }
        if (!sinkRef || !pipeRef) {
            if (sinkRef) gst_object_unref(sinkRef);
            if (pipeRef) gst_object_unref(pipeRef);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        GstSample *sample = gst_app_sink_try_pull_sample(GST_APP_SINK(sinkRef), 100 * GST_MSECOND);
        if (!sample) {
            bool sawError = m_fallback_requested.load();
            GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeRef));
            if (bus) {
                while (GstMessage *msg = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR)) {
                    GError *err = nullptr;
                    gchar *dbg = nullptr;
                    gst_message_parse_error(msg, &err, &dbg);
                    qWarning(vah264enc) << "Encoder pipeline error:"
                                        << (err ? err->message : "unknown")
                                        << (dbg ? dbg : "");
                    if (err) g_error_free(err);
                    if (dbg) g_free(dbg);
                    gst_message_unref(msg);
                    sawError = true;
                }
                gst_object_unref(bus);
            }
            if (!sawError && gst_app_sink_is_eos(GST_APP_SINK(sinkRef)) && m_running.load()) {
                sawError = true;
            }
            gst_object_unref(sinkRef);
            gst_object_unref(pipeRef);
            if (sawError && m_running.load() && !m_first_encoded.load() && m_dmabuf_caps.load()) {
                rebuildWithFallbackMode();
            }
            continue;
        }

        gst_object_unref(sinkRef);
        gst_object_unref(pipeRef);

        GstBuffer *buf = gst_sample_get_buffer(sample);
        if (buf) {
            GstMapInfo map;
            if (gst_buffer_map(buf, &map, GST_MAP_READ)) {
                QByteArray data(reinterpret_cast<const char *>(map.data), static_cast<qsizetype>(map.size));
                gst_buffer_unmap(buf, &map);

                if (!m_first_encoded.exchange(true)) {
                    qInfo(vah264enc) << "First H.264 frame encoded via" << m_backendName
                                     << "bytes=" << data.size()
                                     << "zeroCopy=" << m_dmabuf_caps.load();
                    logNegotiatedCaps();
                }

                struct timeval tv = {};
                if (GST_BUFFER_PTS_IS_VALID(buf)) {
                    uint64_t us = GST_BUFFER_PTS(buf) / 1000ULL;
                    tv.tv_sec = static_cast<time_t>(us / 1000000ULL);
                    tv.tv_usec = static_cast<suseconds_t>(us % 1000000ULL);
                } else {
                    struct timespec ts;
                    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
                    tv.tv_sec = ts.tv_sec;
                    tv.tv_usec = ts.tv_nsec / 1000;
                }

                Q_EMIT h264DataReady(data, tv);
            }
        }
        gst_sample_unref(sample);
    }
}
