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
#include <vector>

#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>

#include <QObject>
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
#include "v4l2_m2m_h264_encoder.hpp"

class QThread;
class QQuickItem;

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

#define RENDERSTREAM_WATCHDOG_TIMEOUT_SEC 30

class RenderStream : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

public:
    explicit RenderStream(QQuickItem *parent = nullptr);

    ~RenderStream();

    static void declareQML() {
        qmlRegisterType<RenderStream>("RenderStream", 1, 0, "RenderStream");
    }

    Q_INVOKABLE void run();

Q_SIGNALS:
    void forceKeyframe();

public Q_SLOTS:
    void render();
    void prepare();

private Q_SLOTS:
    void watchdog();
    void handleForceKeyframe();

private:
    Q_DISABLE_COPY(RenderStream)

    void init_gl();
    void init_v4l2();

    std::atomic<int64_t> m_last_render_ms{0};
    QTimer m_watchdog;
    QThread *m_v4l2_capture_thread = nullptr;

    V4L2Capture *m_v4l2_capture = nullptr;
    V4l2m2mh264 *m_v4l2_m2m_h264_encoder = nullptr;

    std::map<std::string, std::pair<QThread *, StreamOutput*>> m_streams;

    int m_frame_width = 0;
    int m_frame_height = 0;

    /*
     * GL handling
     */
    #if defined(_TERRAPIN_GL_DEBUG)
    QOpenGLDebugLogger *m_gl_logger = nullptr;
    #endif

    PFNGLDISCARDFRAMEBUFFEREXTPROC m_glDiscardFramebufferEXT;

    PFNEGLCREATEIMAGEPROC m_eglCreateImage;
    PFNEGLDESTROYIMAGEPROC m_eglDestroyImage;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC m_glEGLImageTargetTexture2DOES;

    unsigned int m_vertex_shader = 0;
    unsigned int m_fragment_shader = 0;
    unsigned int m_capture_program = 0;

    std::vector<unsigned int> m_cap_tex;
    std::vector<unsigned int> m_cap_framebuffer;

    GLuint m_vao = 0;
    GLuint m_vbo_positions = 0;
    GLuint m_vbo_texcoords = 0;

    bool m_init_gl = false;

    std::atomic<bool> m_force_keyframe{false};
};

#endif //_RENDERSTREAM_H_
