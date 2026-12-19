/*
 * This class renders a particular QML element along with it's child elements,
 * but uses a V4L2 dmabuf as the render target.
 * 
 * It is the first two steps in this graph:
 *  
 * rendering->encoding->transmission
 * 
 * The last step is handled by V4L2Capture and H264StreamOutput, which
 * receive encoded h264 data from the hardware encoder and pass it along
 * to a gstreamer pipeline for transmission.
 * 
 * The code is written this way because putting the entire pipeline in GStreamer
 * would require CPU memory copying, which incurs far too much CPU use on Pi 4.
 */

#ifndef _RENDERSTREAM_H_
#define _RENDERSTREAM_H_

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>

#include <QObject>
#include <QSettings>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QQuickItem>
#include <QQmlEngine>
#if defined(_TERRAPIN_GL_DEBUG)
#include <QOpenGLDebugLogger>
#endif

#include <QElapsedTimer>

#include "gst_stream_output.hpp"
#include "ws_stream_output.hpp"
#include "v4l2_capture.hpp"
#include "video_encoder.hpp"
#include "v4l2_m2m_h264_encoder.hpp"
#include "va_h264_encoder.hpp"

class QThread;
class QQuickItem;

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

#define RENDERSTREAM_WATCHDOG_TIMEOUT_SEC 30

class RenderStream : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool rtmpEnabled READ rtmpEnabled WRITE setRtmpEnabled NOTIFY rtmpEnabledChanged)
    Q_PROPERTY(QString rtmpUrl READ rtmpUrl WRITE setRtmpUrl NOTIFY rtmpUrlChanged)
    Q_PROPERTY(QString rtmpStreamKey READ rtmpStreamKey WRITE setRtmpStreamKey NOTIFY rtmpStreamKeyChanged)
    Q_PROPERTY(int rtmpAudioMode READ rtmpAudioMode WRITE setRtmpAudioMode NOTIFY rtmpAudioModeChanged)
    Q_PROPERTY(int rtmpBitrateKbps READ rtmpBitrateKbps WRITE setRtmpBitrateKbps NOTIFY rtmpBitrateKbpsChanged)
    Q_PROPERTY(QString rtmpStatus READ rtmpStatus NOTIFY rtmpStatusChanged)
    Q_PROPERTY(QString encoderBackend READ encoderBackend NOTIFY encoderBackendChanged)
    Q_PROPERTY(int outputWidth READ outputWidth WRITE setOutputWidth NOTIFY outputWidthChanged)
    Q_PROPERTY(int outputHeight READ outputHeight WRITE setOutputHeight NOTIFY outputHeightChanged)
    Q_PROPERTY(int outputFramerate READ outputFramerate WRITE setOutputFramerate NOTIFY outputFramerateChanged)

public:
    explicit RenderStream(QQuickItem *parent = nullptr);

    ~RenderStream();

    static void declareQML() {
        qmlRegisterType<RenderStream>("RenderStream", 1, 0, "RenderStream");
    }

    Q_INVOKABLE void run();
    Q_INVOKABLE void restartRtmp();
    Q_INVOKABLE void requestKeyframe();

    bool rtmpEnabled() const;
    void setRtmpEnabled(bool enabled);

    QString rtmpUrl() const;
    void setRtmpUrl(const QString &url);

    QString rtmpStreamKey() const;
    void setRtmpStreamKey(const QString &key);

    int rtmpAudioMode() const;
    void setRtmpAudioMode(int mode);

    int rtmpBitrateKbps() const;
    void setRtmpBitrateKbps(int kbps);

    int outputWidth() const;
    void setOutputWidth(int w);

    int outputHeight() const;
    void setOutputHeight(int h);

    int outputFramerate() const;
    void setOutputFramerate(int fps);

    QString rtmpStatus() const { return m_rtmpStatus; }
    QString encoderBackend() const { return m_encoderBackend; }
    bool encoderZeroCopy() const { return m_encoder ? m_encoder->zeroCopyInput() : false; }
    bool rtmpSendingActive() const;
    double rtmpStableSec() const;
    double measuredRenderFps() const { return m_measured_render_fps.load(); }
    double measuredEncodeFps() const { return m_measured_encode_fps.load(); }
    int64_t measuredMaxFrameGapMs() const { return m_measured_max_gap_ms.load(); }
    uint64_t droppedBusyFrames() const { return m_dropped_busy_total.load(); }
    bool nativeFenceActive() const { return !m_native_fence_disabled.load(); }

Q_SIGNALS:
    void forceKeyframe();
    void rtmpEnabledChanged();
    void rtmpUrlChanged();
    void rtmpStreamKeyChanged();
    void rtmpAudioModeChanged();
    void rtmpBitrateKbpsChanged();
    void rtmpStatusChanged();
    void encoderBackendChanged();
    void outputWidthChanged();
    void outputHeightChanged();
    void outputFramerateChanged();

public Q_SLOTS:
    void render();
    void prepare();
    void cleanup_gl();

private Q_SLOTS:
    void watchdog();
    void handleForceKeyframe();

private:
    Q_DISABLE_COPY(RenderStream)

    struct PendingFrame {
        DMABufBuffer buf;
        int fence_fd = -1;
    };

    void init_gl();
    void init_encoder();
    void startWsOutput();
    bool ensureSlotFbos(EGLDisplay eglDisplay, const DMABufBuffer &buf);
    void submitLoop();
    void stopSubmitThread();
    void migrateLegacyRtmpSettings();
    void startRtmpOutput();
    void stopRtmpOutput();
    void setRtmpStatus(const QString &status);

    QSettings m_settings;
    bool m_running = false;
    std::atomic<bool> m_encoding{false};
    QString m_rtmpStatus = QStringLiteral("Off");
    QString m_encoderBackend;

    std::atomic<int64_t> m_last_render_ms{0};
    std::atomic<int64_t> m_last_submit_steady_ms{0};
    std::atomic<int64_t> m_next_frame_ns{0};
    std::atomic<int64_t> m_last_h264_ms{0};
    std::atomic<int64_t> m_rtmp_live_since_ms{0};
    std::atomic<uint64_t> m_render_frame_count{0};
    std::atomic<uint64_t> m_encode_frame_count{0};
    std::atomic<uint64_t> m_dropped_busy_total{0};
    std::atomic<double> m_measured_render_fps{0.0};
    std::atomic<double> m_measured_encode_fps{0.0};
    std::atomic<int64_t> m_window_max_gap_ms{0};
    std::atomic<int64_t> m_measured_max_gap_ms{0};
    uint64_t m_prev_render_count = 0;
    uint64_t m_prev_encode_count = 0;
    int64_t m_prev_stats_ms = 0;
    int64_t m_last_submit_ms = 0;
    int m_target_fps = 30;
    QTimer m_watchdog;
    QTimer m_frame_pacer;
    QThread *m_v4l2_capture_thread = nullptr;

    V4L2Capture *m_v4l2_capture = nullptr;
    VideoEncoder *m_encoder = nullptr;

    std::mutex m_submit_mutex;
    std::condition_variable m_submit_cv;
    std::deque<PendingFrame> m_submit_queue;
    std::atomic<bool> m_submit_running{false};
    std::atomic<int> m_inflight_fences{0};
    std::atomic<bool> m_native_fence_disabled{false};
    std::thread m_submit_thread;

    std::map<std::string, std::pair<QThread *, StreamOutput*>> m_streams;

    int m_frame_width = 0;
    int m_frame_height = 0;

    #if defined(_TERRAPIN_GL_DEBUG)
    QOpenGLDebugLogger *m_gl_logger = nullptr;
    #endif

    PFNEGLCREATEIMAGEPROC m_eglCreateImage = nullptr;
    PFNEGLDESTROYIMAGEPROC m_eglDestroyImage = nullptr;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC m_glEGLImageTargetTexture2DOES = nullptr;
    PFNEGLCREATESYNCKHRPROC m_eglCreateSyncKHR = nullptr;
    PFNEGLDESTROYSYNCKHRPROC m_eglDestroySyncKHR = nullptr;
    PFNEGLDUPNATIVEFENCEFDANDROIDPROC m_eglDupNativeFenceFDANDROID = nullptr;

    GLuint m_y_program = 0;
    GLuint m_uv_program = 0;
    GLuint m_linear_sampler = 0;

    std::vector<GLuint> m_y_tex;
    std::vector<GLuint> m_y_fbo;
    std::vector<GLuint> m_uv_tex;
    std::vector<GLuint> m_uv_fbo;

    GLuint m_vao = 0;
    GLuint m_vbo_positions = 0;
    GLuint m_vbo_texcoords = 0;

    bool m_init_gl = false;

    std::atomic<bool> m_force_keyframe{false};
};

#endif //_RENDERSTREAM_H_
