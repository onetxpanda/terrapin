#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <mutex>
#include <string>

#include <linux/videodev2.h>

#include <QDateTime>
#include <QRegularExpression>
#include <QtLogging>

#include "util.hpp"

#include <GL/gl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>


void glCheck(const char *source) {
    #if defined(_TERRAPIN_GL_DEBUG)
    GLenum err = glGetError();

    if (err != GL_NO_ERROR) {
        std::cerr << source << std::endl;
    }

    switch (err) {
        case GL_NO_ERROR: {
            break;
        }
        case GL_INVALID_ENUM: { 
            std::cerr << "    GL_INVALID_ENUM" << std::endl;
            break;
        }
        case GL_INVALID_VALUE:  { 
            std::cerr << "    GL_INVALID_VALUE" << std::endl;
            break;
        }
        case GL_INVALID_OPERATION:  { 
            std::cerr << "    GL_INVALID_OPERATION" << std::endl;
            break;
        }
        case GL_INVALID_FRAMEBUFFER_OPERATION:  { 
            std::cerr << "    GL_INVALID_FRAMEBUFFER_OPERATION" << std::endl;
            break;
        }
        case GL_OUT_OF_MEMORY:  { 
            std::cerr << "    GL_OUT_OF_MEMORY" << std::endl;
            break;
        }
        default: {
            std::cerr << "    unknown GL error: " << err << std::endl;
            break;
        }
    }
    #endif
}

void eglCheck(const char *source) {
    #if defined(_TERRAPIN_GL_DEBUG)
    GLenum err = eglGetError();

    if (err != EGL_SUCCESS) {
        std::cerr << source << std::endl;
    }

    switch (err) {
        case EGL_SUCCESS: {
            break;
        }
        case EGL_BAD_ACCESS: { 
            std::cerr << "    EGL_BAD_ACCESS" << std::endl;
            break;
        }
        case EGL_BAD_ALLOC:  { 
            std::cerr << "    EGL_BAD_ALLOC" << std::endl;
            break;
        }
        case EGL_BAD_ATTRIBUTE:  { 
            std::cerr << "    EGL_BAD_ATTRIBUTE" << std::endl;
            break;
        }
        case EGL_BAD_CONFIG:  { 
            std::cerr << "    EGL_BAD_CONFIG" << std::endl;
            break;
        }
        case EGL_BAD_CONTEXT:  { 
            std::cerr << "    EGL_BAD_CONTEXT" << std::endl;
            break;
        }
        case EGL_BAD_CURRENT_SURFACE:  { 
            std::cerr << "    EGL_BAD_CURRENT_SURFACE" << std::endl;
            break;
        }
        case EGL_BAD_DISPLAY:  { 
            std::cerr << "    EGL_BAD_DISPLAY" << std::endl;
            break;
        }
        case EGL_BAD_MATCH:  { 
            std::cerr << "    EGL_BAD_MATCH" << std::endl;
            break;
        }
        case EGL_BAD_NATIVE_PIXMAP:  { 
            std::cerr << "    EGL_BAD_NATIVE_PIXMAP" << std::endl;
            break;
        }
        case EGL_BAD_NATIVE_WINDOW:  { 
            std::cerr << "    EGL_BAD_NATIVE_WINDOW" << std::endl;
            break;
        }
        case EGL_BAD_PARAMETER:  { 
            std::cerr << "    EGL_BAD_PARAMETER" << std::endl;
            break;
        }
        case EGL_BAD_SURFACE:  { 
            std::cerr << "    EGL_BAD_SURFACE" << std::endl;
            break;
        }
        default: {
            std::cerr << "    unknown EGL error: " << err << std::endl;
            break;
        }
    }
    #endif
}

void print_v4l2_buffer(v4l2_buffer *buf, const char *location) {
    #if defined(QT_DEBUG)
    if (!buf) {
        return;
    }
    std::cerr << "print_v4l2_buffer(v4l2_buffer *buf): " << location << std::endl;

    std::cerr << "{ index: " << buf->index << std::endl;
    std::cerr << "  type: " << buf->type << std::endl;
    std::cerr << "  length: " << buf->length << std::endl;
    std::cerr << "  bytesused: " << buf->bytesused << std::endl;
    std::cerr << "  field: " << buf->field << std::endl;

    static std::map<uint, std::string> _v4l2_flag_map = {
        {V4L2_BUF_FLAG_MAPPED, "V4L2_BUF_FLAG_MAPPED"},
        {V4L2_BUF_FLAG_QUEUED, "V4L2_BUF_FLAG_QUEUED"},
        {V4L2_BUF_FLAG_DONE, "V4L2_BUF_FLAG_DONE"},
        {V4L2_BUF_FLAG_KEYFRAME, "V4L2_BUF_FLAG_KEYFRAME"},
        {V4L2_BUF_FLAG_PFRAME, "V4L2_BUF_FLAG_PFRAME"},
        {V4L2_BUF_FLAG_BFRAME, "V4L2_BUF_FLAG_BFRAME"},
        {V4L2_BUF_FLAG_ERROR, "V4L2_BUF_FLAG_ERROR"},
        {V4L2_BUF_FLAG_IN_REQUEST, "V4L2_BUF_FLAG_IN_REQUEST"},
        {V4L2_BUF_FLAG_TIMECODE, "V4L2_BUF_FLAG_TIMECODE"},
        {V4L2_BUF_FLAG_M2M_HOLD_CAPTURE_BUF, "V4L2_BUF_FLAG_M2M_HOLD_CAPTURE_BUF"},
        {V4L2_BUF_FLAG_PREPARED, "V4L2_BUF_FLAG_PREPARED"},
        {V4L2_BUF_FLAG_NO_CACHE_INVALIDATE, "V4L2_BUF_FLAG_NO_CACHE_INVALIDATE"},
        {V4L2_BUF_FLAG_NO_CACHE_CLEAN, "V4L2_BUF_FLAG_NO_CACHE_CLEAN"},
        {V4L2_BUF_FLAG_TIMESTAMP_MASK, "V4L2_BUF_FLAG_TIMESTAMP_MASK"},
        {V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC, "V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC"},
        {V4L2_BUF_FLAG_TIMESTAMP_COPY, "V4L2_BUF_FLAG_TIMESTAMP_COPY"},
        {V4L2_BUF_FLAG_TSTAMP_SRC_MASK, "V4L2_BUF_FLAG_TSTAMP_SRC_MASK"},
        {V4L2_BUF_FLAG_TSTAMP_SRC_SOE, "V4L2_BUF_FLAG_TSTAMP_SRC_SOE"},
        {V4L2_BUF_FLAG_LAST, "V4L2_BUF_FLAG_LAST"},
        {V4L2_BUF_FLAG_REQUEST_FD, "V4L2_BUF_FLAG_REQUEST_FD"}
    };

    std::cerr << "  flags: ";
    for (const auto& [_key, _value] : _v4l2_flag_map) {
        if (_key != 0 && (buf->flags & _key) == _key) {
            std::cerr << " | ";
            std::cerr << _value;
        }
    }
    std::cerr << std::endl;

    std::cerr << "  sequence: " << buf->sequence << std::endl;
    std::cerr << "  memory: " << buf->memory << std::endl;

    if (V4L2_TYPE_IS_MULTIPLANAR(buf->type) && buf->m.planes != nullptr) {
        for (uint i = 0; i < buf->length; i++) {
            std::cerr << "    plane[" << i << "]: {" << std::endl;

            std::cerr << "        bytesused:" << buf->m.planes[i].bytesused << std::endl;
            std::cerr << "        length:" << buf->m.planes[i].length << std::endl;
            std::cerr << "        data_offset:" << buf->m.planes[i].data_offset << std::endl;
            if (buf->memory == V4L2_MEMORY_MMAP) {
                std::cerr << "        m.mem_offset:" << buf->m.planes[i].m.mem_offset << std::endl;
            } else if (buf->memory == V4L2_MEMORY_DMABUF) {
                std::cerr << "        m.fd:" << buf->m.planes[i].m.fd << std::endl;
            } else if (buf->memory == V4L2_MEMORY_USERPTR) {
                std::cerr << "        m.userptr:" << buf->m.planes[i].m.userptr << std::endl;
            }
            std::cerr << "    }"  << std::endl;
        }
    }  
    std::cerr << "}" << std::endl;
    std::cerr << std::endl;
    #endif
}

void print_v4l2_capabilities(struct v4l2_capability cap) {
    //#if defined(QT_DEBUG)
    std::cerr << "print_v4l2_capabilities(struct v4l2_capability cap):" << std::endl;

    static std::map<uint, std::string> _v4l2_capability_map = {
        {V4L2_CAP_VIDEO_CAPTURE, "V4L2_CAP_VIDEO_CAPTURE"},
        {V4L2_CAP_VIDEO_OUTPUT, "V4L2_CAP_VIDEO_OUTPUT"},
        {V4L2_CAP_VIDEO_OVERLAY, "V4L2_CAP_VIDEO_OVERLAY"},
        {V4L2_CAP_VBI_CAPTURE, "V4L2_CAP_VBI_CAPTURE"},
        {V4L2_CAP_VBI_OUTPUT, "V4L2_CAP_VBI_OUTPUT"},
        {V4L2_CAP_SLICED_VBI_CAPTURE, "V4L2_CAP_SLICED_VBI_CAPTURE"},
        {V4L2_CAP_SLICED_VBI_OUTPUT, "V4L2_CAP_SLICED_VBI_OUTPUT"},
        {V4L2_CAP_RDS_CAPTURE, "V4L2_CAP_RDS_CAPTURE"},
        {V4L2_CAP_VIDEO_OUTPUT_OVERLAY, "V4L2_CAP_VIDEO_OUTPUT_OVERLAY"},
        {V4L2_CAP_HW_FREQ_SEEK, "V4L2_CAP_HW_FREQ_SEEK"},
        {V4L2_CAP_RDS_OUTPUT, "V4L2_CAP_RDS_OUTPUT"},
        {V4L2_CAP_VIDEO_CAPTURE_MPLANE, "V4L2_CAP_VIDEO_CAPTURE_MPLANE"},
        {V4L2_CAP_VIDEO_OUTPUT_MPLANE, "V4L2_CAP_VIDEO_OUTPUT_MPLANE"},
        {V4L2_CAP_VIDEO_M2M_MPLANE, "V4L2_CAP_VIDEO_M2M_MPLANE"},
        {V4L2_CAP_VIDEO_M2M, "V4L2_CAP_VIDEO_M2M"},
        {V4L2_CAP_TUNER, "V4L2_CAP_TUNER"},
        {V4L2_CAP_AUDIO, "V4L2_CAP_AUDIO"},
        {V4L2_CAP_RADIO, "V4L2_CAP_RADIO"},
        {V4L2_CAP_MODULATOR, "V4L2_CAP_MODULATOR"},
        {V4L2_CAP_SDR_CAPTURE, "V4L2_CAP_SDR_CAPTURE"},
        {V4L2_CAP_EXT_PIX_FORMAT, "V4L2_CAP_EXT_PIX_FORMAT"},
        {V4L2_CAP_SDR_OUTPUT, "V4L2_CAP_SDR_OUTPUT"},

        {V4L2_CAP_META_CAPTURE, "V4L2_CAP_META_CAPTURE"},
        {V4L2_CAP_READWRITE, "V4L2_CAP_READWRITE"},
        {V4L2_CAP_STREAMING, "V4L2_CAP_STREAMING"},
        {V4L2_CAP_META_OUTPUT, "V4L2_CAP_META_OUTPUT"},
        {V4L2_CAP_TOUCH, "V4L2_CAP_TOUCH"},
        {V4L2_CAP_IO_MC, "V4L2_CAP_IO_MC"},
        {V4L2_CAP_DEVICE_CAPS, "V4L2_CAP_DEVICE_CAPS"}
    };

    std::cerr << "  capabilities: ";
    for (const auto& [_key, _value] : _v4l2_capability_map) {
        if ((cap.capabilities & _key) == _key) {
            std::cerr << " | ";
            std::cerr << _value;
        }
    }
    std::cerr << std::endl;

    std::cerr << "}" << std::endl;
    std::cerr << std::endl;
    //#endif
}

QDir getRuntimeDir() {
    return QDir("/var/lib/terrapin");
}

namespace {

std::mutex g_logMutex;
std::deque<QString> g_logRing;
constexpr size_t kMaxLogRingLines = 120;
QtMessageHandler g_prevLogHandler = nullptr;

QString sanitizeLogLine(QString msg) {
    static const QRegularExpression rtmpKeyRe(QStringLiteral("(rtmps?://[^\\s'\"]+/live2/)[^\\s'\"]+"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression bearerRe(QStringLiteral("(Bearer\\s+)[A-Za-z0-9._\\-]+"),
                                             QRegularExpression::CaseInsensitiveOption);
    msg.replace(rtmpKeyRe, QStringLiteral("\\1[REDACTED]"));
    msg.replace(bearerRe, QStringLiteral("\\1[REDACTED]"));
    msg.replace('\n', ' ');
    msg.replace('\r', ' ');
    if (msg.size() > 260) {
        msg = msg.left(257) + QStringLiteral("...");
    }
    return msg;
}

void diagnosticLogHandler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    const QString cat = (ctx.category && *ctx.category && strcmp(ctx.category, "default") != 0)
        ? QString::fromLatin1(ctx.category)
        : QStringLiteral("app");
    const QString line = QStringLiteral("%1 [%2] %3").arg(ts, cat, sanitizeLogLine(msg));
    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        g_logRing.push_back(line);
        while (g_logRing.size() > kMaxLogRingLines) {
            g_logRing.pop_front();
        }
    }
    if (g_prevLogHandler) {
        g_prevLogHandler(type, ctx, msg);
    } else {
        fprintf(stderr, "%s\n", line.toLocal8Bit().constData());
        fflush(stderr);
    }
}

} // namespace

void installDiagnosticLogHandler() {
    g_prevLogHandler = qInstallMessageHandler(&diagnosticLogHandler);
}

QStringList getRecentLogLines(int maxLines) {
    QStringList out;
    if (maxLines <= 0) {
        return out;
    }
    std::lock_guard<std::mutex> lock(g_logMutex);
    const size_t n = g_logRing.size();
    const size_t take = std::min<size_t>(static_cast<size_t>(maxLines), n);
    out.reserve(static_cast<int>(take));
    for (size_t i = n - take; i < n; ++i) {
        out.append(g_logRing[i]);
    }
    return out;
}

namespace {
std::atomic<int> g_headlessMode{-1};
} // namespace

void setHeadlessMode(bool headless) {
    g_headlessMode.store(headless ? 1 : 0, std::memory_order_relaxed);
}

bool isHeadlessMode() {
    int v = g_headlessMode.load(std::memory_order_relaxed);
    if (v >= 0) {
        return v != 0;
    }
    return qEnvironmentVariableIntValue("TERRAPIN_HEADLESS") != 0 ||
           !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
}

bool isRaspberryPi() {
#if defined(__arm__) || defined(__aarch64__)
    static const bool detected = []() {
        std::ifstream f("/proc/device-tree/compatible", std::ios::binary);
        if (!f.is_open()) {
            return false;
        }
        std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        return content.find("raspberrypi") != std::string::npos ||
               content.find("brcm,") != std::string::npos;
    }();
    return detected;
#else
    return false;
#endif
}
