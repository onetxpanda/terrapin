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

#include "h264_stream_output.hpp"
#include "h264_ws_output.hpp"
#include "v4l2_capture.hpp"

class QThread;
class QQuickItem;

#include <EGL/egl.h>
#include <EGL/eglext.h>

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

public Q_SLOTS:
    void render();
    void prepare();

private Q_SLOTS:
    void watchdog();

private:
    Q_DISABLE_COPY(RenderStream)

    QElapsedTimer m_elapsed_timer;

    QTimer m_watchdog;

    void init_gl();

    int find_v4l2_m2m_device(enum v4l2_buf_type type, uint32_t fourcc);
    
    void init_v4l2();
    void init_v4l2_output_format();
    void init_v4l2_capture_format();
    void init_v4l2_framerate();
    void init_v4l2_h264_ctrls();
    void init_v4l2_output_buffers();
    void init_v4l2_capture_buffers();

    QThread *m_v4l2_capture_thread = nullptr;
    V4L2Capture *m_v4l2_capture;

    QThread *m_h264_ws_output_thread = nullptr;
    QThread *m_h264_stream_output_rtmp_thread = nullptr;
    QThread *m_h264_stream_output_homekit_thread = nullptr;

    H264StreamOutput *m_h264_stream_output_rtmp;
    H264StreamOutput *m_h264_stream_output_homekit;
    H264WSOutput *m_h264_ws_output;

    int m_frame_width = 0;
    int m_frame_height = 0;
    int m_v4l2_h264_encoder = -1;

    /*
     * 4 buffers here because that's the limit for GL color attachments an FBO
     * can support on the Raspberry Pi 4 V3D driver. We're using MRT to write
     * to different textures in the fragment shader so the limit matters. It's
     * likely not necessary to use MRT but it works well and the buffer limit
     * isn't an issue in practice.
     */
    uint8_t m_v4l2_output_buffer_count = 10;
    uint8_t m_v4l2_capture_buffer_count = 10;

    std::vector<V4L2Capture::MMAPBuffer> m_v4l2_capture_buffers;

    int32_t m_plane_pitch = 0;

    int m_dmabuf[10] = { 0 };
    void *m_offsets[10] = { nullptr };

    uint64_t m_sequence = 0;

    /*
     * GL handling
     */
    #if defined(_TERRAPIN_GL_DEBUG)
    QOpenGLDebugLogger *m_gl_logger;
    #endif


    PFNGLDISCARDFRAMEBUFFEREXTPROC m_glDiscardFramebufferEXT;

    PFNEGLCREATEIMAGEPROC m_eglCreateImage;
    PFNEGLDESTROYIMAGEPROC m_eglDestroyImage;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC m_glEGLImageTargetTexture2DOES;


    unsigned int m_vertex_shader = 0;
    unsigned int m_fragment_shader = 0;
    unsigned int m_capture_program = 0;

    unsigned int m_cap_tex[10] = { 0 };
    unsigned int m_cap_framebuffer[10] = { 0 };

    bool m_init_gl = false;
};

#endif //_RENDERSTREAM_H_
