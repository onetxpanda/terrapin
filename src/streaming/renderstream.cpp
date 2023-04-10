/*
 * This set of related classes are effectively a compatibility layer between
 * QML/OpenGL and the V4L2 m2m h264 video encoder hardware on an embedded
 * linux device.
 * 
 * Why this class exists:
 * 
 * This class allows us to use the full flexibility of QML and OpenGL to render 
 * realtime video/camera sources, overlay it with static or animated graphics,
 * text, and 3D scenes, and send the composited video frame to the hardware
 * h264 encoder for recording or streaming, while having total control over
 * which parts of the QML scene appear in the video, and keeping CPU use low
 * (less than 15%).
 * 
 * For example, it allows for elements like settings panels or on-screen
 * indicators to overlap the main QML scene, but without those elements being
 * "burned-in" to a recorded/streamed video of the scene.
 * 
 * What it does (technical description):
 * 
 * Renders a specific QML element and any child QML elements intended to be
 * overlaying it, directly into a V4L2 memory buffer in the correct
 * (linear) memory format, ready for the h264 video encoder hardware to process.
 * 
 * (For those familiar with Qt APIs: this is basically like ShaderEffectSource,
 * but with output connected to the hardware h264 encoder instead of the screen).
 * 
 * Requirements:
 * 
 * 1) Realtime rendering with full use of QML and OpenGL
 * 
 * 2) Output sent to the hardware h264 encoder without CPU copying/conversions
 * 
 * 3) Total system CPU use must remain below 10-15% when video framerate is 30fps.
 * 
 * This class currently meets those goals, though there may still be jitter
 * in the render timing here or in the cameraitem.cpp class.
 * 
 * Alternatives like full screen capture, capturing a particular rectangular
 * area of the screen, or rendering to separate DRM planes are not equivalent
 * solutions and are less flexible.
 * 
 * This class is flexible in that QML can be used normally to compose the
 * scene, and it is high performance (30fps with low CPU use), but still
 * relatively simple given the problem being addressed (zero-copy memory format
 * compatibility between hardware blocks in an embedded linux system).
 * 
 * Ideally we would skip all of this and simply send the originally rendered GL
 * texture directly to the V4L2 h264 encoder. However, according to various
 * comments around the web, while the hardware encoder itself may support the
 * Broadcom UIF tiled memory format, the V4L2 API does not provide any way to
 * communicate that to the encoder. As a result, it ends up encoding the tiles
 * rather than the raster order image.
 * 
 * How it works:
 * 
 * This class ia a QQuickItem, allowing it to be used directly in QML and for
 * it to have child elements. The "layer.enabled" propery has also been set to
 * true in qml. This causes the Qt scene graph to render this element, along with any
 * overlaying child elements, and ONLY those elements, into an OpenGL framebuffer
 * object rather than directly to the screen.
 * 
 * Qt then allows us to retrieve the OpenGL texture (ref: QQuickItem::textureProvider())
 * where this part of the scene graph was rendered, and then we provide that texture
 * to the hardware h264 encoder, without requiring the CPU to deal with copying
 * it back and forth in memory 30x per second.
 * 
 * This would be relatively simple, but on a device where the GPU uses a "tiling"
 * memory architecture, the memory storing that texture will not be in linear/raster
 * order, it will be in an optimized tiled format (on Pi 4: Broadcom UIF), so
 * if we send that texture memory directly to the hardware h264 encoder as-is,
 * the result will be unrecognizable video containing blocks and lines.
 * 
 * This is because V4L2 has no knowledge of the tiled memory format the GPU
 * uses for texture memory. The h264 encoder *hardware* itself may understand that 
 * tiled memory format (Broadcom UIF), however the V4L2 API does not (ref: DRM
 * modifiers).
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
 * The end result is that the GPU does the work of un-tiling the frames for us, so we
 * don't have to do it with the CPU.
 * 
 * An alternative would be to convince the Qt scene graph to render into a GL texture in
 * linear format in the first place rather than do a 2nd rendering pass into an FBO, however
 * this appears to be impossible at the OpenGL API level, and may be difficult at the Qt API level
 * without modifying Qt libraries.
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
#include <qpa/qplatformnativeinterface.h>
#if defined(_TERRAPIN_QT_PRIVATE)
#include <private/qquickitem_p.h>
#endif

#include "renderstream.hpp"
#include "util.hpp"

#include <GL/gl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

Q_DECLARE_LOGGING_CATEGORY(renderstream)
Q_LOGGING_CATEGORY(renderstream, "renderstream")


RenderStream::RenderStream(QQuickItem *parent): QQuickItem{parent} {
    m_elapsed_timer.start();
}

RenderStream::~RenderStream() {}

void RenderStream::watchdog() {
    if (m_elapsed_timer.elapsed() >= RENDERSTREAM_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(renderstream) << "no frame to render within watchdog timeout";
    }
}

void RenderStream::run() {
    Q_ASSERT(window());

    Q_ASSERT(window()->width() > 0);
    Q_ASSERT(window()->height() > 0);

    #if defined(_TERRAPIN_QT_PRIVATE)
    QQuickItemPrivate *priv = static_cast<QQuickItemPrivate*>(QObjectPrivate::get(this));
    QQuickItemLayer *layer = priv->layer();
    layer->setEnabled(true);
    #endif

    Q_ASSERT(isTextureProvider());

    /* 
     * 1:1 screen pixels to rendered video pixels keeps things simple.
     *
     * On a Seeed reTerminal this works out ok because the screen itself is
     * 1280x720 (it's actually a native portrait screen, so it's really
     * 720x1280 but main.qml handles the rotation in realtime using OpenGL).
     *
     * However if you were displaying on the 7" Pi touchscreen (800x480) it may
     * become an issue as the resolution would be poor compared to the camera
     * video frames. One option would be to force this element to render into
     * a texture larger than the screen and then let Qt scale it, this would
     * produce a normal video stream but the on-screen elements would not
     * be as readable.
     */
    m_frame_width = width();
    m_frame_height = height();

    Q_ASSERT(m_frame_width > 0);
    Q_ASSERT(m_frame_height > 0);

    init_v4l2();

    m_v4l2_capture = new V4L2Capture;
    m_v4l2_capture->setH264Encoder(m_v4l2_h264_encoder);

    Q_ASSERT(m_v4l2_capture_buffers.size() > 0);
    m_v4l2_capture->setMMAPBuffers(m_v4l2_capture_buffers);

    /*
     * Move V4L2Capture to it's own thread since V4L2CaptureRun has a blocking loop
     */
    m_v4l2_capture_thread = new QThread();
    m_v4l2_capture_thread->setObjectName(m_v4l2_capture->metaObject()->className());
    m_v4l2_capture->moveToThread(m_v4l2_capture_thread);
    QObject::connect(m_v4l2_capture_thread, &QThread::started, m_v4l2_capture, &V4L2Capture::loop);

    /*
     * Move WebSocket output to it's own thread
     */
    m_h264_ws_output = new H264WSOutput();
    m_h264_ws_output_thread = new QThread();
    m_h264_ws_output_thread->setObjectName(m_h264_ws_output->metaObject()->className());
    m_h264_ws_output->moveToThread(m_h264_ws_output_thread);
    QObject::connect(m_h264_ws_output_thread, &QThread::started, m_h264_ws_output, &H264WSOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_h264_ws_output, &H264WSOutput::h264DataReceived);

    /*
     * Move YouTube stream output to it's own thread
     */
    m_h264_stream_output_rtmp = new H264StreamOutput(H264StreamOutput::StreamDestination::RTMP);
    m_h264_stream_output_rtmp_thread = new QThread();
    m_h264_stream_output_rtmp_thread->setObjectName(m_h264_stream_output_rtmp->metaObject()->className());
    m_h264_stream_output_rtmp->moveToThread(m_h264_stream_output_rtmp_thread);
    QObject::connect(m_h264_stream_output_rtmp_thread, &QThread::started, m_h264_stream_output_rtmp, &H264StreamOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_h264_stream_output_rtmp, &H264StreamOutput::h264DataReceived);
    
    /*
     * Move HomeKit stream output to it's own thread
     */
    m_h264_stream_output_homekit = new H264StreamOutput(H264StreamOutput::StreamDestination::UDPRTP);
    m_h264_stream_output_homekit_thread = new QThread();
    m_h264_stream_output_homekit_thread->setObjectName(m_h264_stream_output_rtmp->metaObject()->className());
    m_h264_stream_output_homekit->moveToThread(m_h264_stream_output_homekit_thread);
    QObject::connect(m_h264_stream_output_homekit_thread, &QThread::started, m_h264_stream_output_homekit, &H264StreamOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_h264_stream_output_homekit, &H264StreamOutput::h264DataReceived);
    
    m_v4l2_capture_thread->start();
    m_h264_ws_output_thread->start();

    m_h264_stream_output_rtmp_thread->start();
    m_h264_stream_output_homekit_thread->start();

    QObject::connect(window(), &QQuickWindow::beforeRendering, this, &RenderStream::prepare, Qt::DirectConnection);
    QObject::connect(window(), &QQuickWindow::afterRendering, this, &RenderStream::render, Qt::DirectConnection);

    m_watchdog.setSingleShot(false);
    m_watchdog.start(1000);
    QObject::connect(&m_watchdog, &QTimer::timeout, this, &RenderStream::watchdog);
}

/*
 * Find, open, and return a matching m2m device if available on the system.
 *
 * V4L2 port names are reversed from the conventional usage, for historical reasons.
 *
 * To find an m2m h264 encoder:
 *     type:   V4L2_BUF_TYPE_VIDEO_CAPTURE
 *     fourcc: V4L2_PIX_FMT_H264
 * 
 * For an m2m h264 decoder:
 *     type:   V4L2_BUF_TYPE_VIDEO_OUTPUT
 *     fourcc: V4L2_PIX_FMT_H264
 * 
 */
int RenderStream::find_v4l2_m2m_device(enum v4l2_buf_type type, uint32_t fourcc) {
    int ret;

    std::string path = "/sys/class/video4linux/";

    for (const auto & entry : std::filesystem::directory_iterator(path)) {
        auto device_file = std::filesystem::path("/dev") / entry.path().filename();
                
        int fd = open(device_file.c_str(), O_RDWR);
        if (!fd) {
            continue;
        }

        struct v4l2_capability cap = {};

        ret = ioctl(fd, VIDIOC_QUERYCAP, &cap);
        if (ret == -1) {
            close(fd);
            continue;
        }

        if (!((cap.capabilities & (V4L2_CAP_VIDEO_M2M_MPLANE)) && 
              (cap.capabilities & (V4L2_CAP_STREAMING))) ) {
            close(fd);
            continue;
        }

        for (int i = 0;; ++i) {
            struct v4l2_fmtdesc format_desc;
            
            memset(&format_desc, 0, sizeof(format_desc));

            format_desc.type = type;
            format_desc.index = i;
            
            ret = ioctl(fd, VIDIOC_ENUM_FMT, &format_desc);
            if (ret == -1) {
                break;
            }

            if (format_desc.pixelformat == fourcc) {
                return fd;
            }
        }
    }

    return -1;
}

void RenderStream::init_v4l2() {
    int ret;

    m_v4l2_h264_encoder = find_v4l2_m2m_device(V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, V4L2_PIX_FMT_H264);
    if (!m_v4l2_h264_encoder) {
        throw std::runtime_error("RenderStream::init_v4l2(): h264 m2m encoder not found");
    }

    init_v4l2_output_format();
    init_v4l2_capture_format();
    init_v4l2_framerate();
    init_v4l2_h264_ctrls();
    init_v4l2_output_buffers();
    init_v4l2_capture_buffers();

    int type;

    /*
     * Enable both ports on the encoder device
     */
    type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_STREAMON, &type);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2(): start output stream failed");
    }

    type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_STREAMON, &type);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2(): start capture stream failed");
    }
}

/* 
 * Set up V4L2 capture format (the output side of the encoder, according to historical V4L2 naming convention)
 *
 */
void RenderStream::init_v4l2_capture_format() {
    int ret;

    struct v4l2_format capture_format;
    memset(&capture_format, 0, sizeof(struct v4l2_format));

    capture_format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_G_FMT, &capture_format);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2_capture_format(): failed to get format");
    }

    struct v4l2_pix_format_mplane *mp_capture = &capture_format.fmt.pix_mp;
    mp_capture->width = m_frame_width;
    mp_capture->height = m_frame_height;
    mp_capture->num_planes = 1;
    mp_capture->field = V4L2_FIELD_ANY;
    mp_capture->colorspace = V4L2_COLORSPACE_DEFAULT;
    /*
     * Provide a fairly large capture (h264 encoded output) buffer to account for
     * variable bitrate with large (1080p) frame sizes
     */
    mp_capture->plane_fmt[0].sizeimage = (1024 + 512) << 10;
    mp_capture->pixelformat = V4L2_PIX_FMT_H264;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_FMT, &capture_format);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2_capture_format(): failed to set format");
    }
}

/*
 * Set up V4L2 output format (the input side of the encoder, according to historical V4L2 naming convention)
 *
 */
void RenderStream::init_v4l2_output_format() {
    int ret;
    
    struct v4l2_format output_format;
    memset(&output_format, 0, sizeof(struct v4l2_format));
    output_format.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_G_FMT, &output_format);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2_output_format(): failed to get format");
    }

    struct v4l2_pix_format_mplane *mp_output = &output_format.fmt.pix_mp;
    mp_output->width = m_frame_width;
    mp_output->height = m_frame_height;
    mp_output->pixelformat = V4L2_PIX_FMT_RGBA32;
    mp_output->num_planes = 1;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_FMT, &output_format);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2_output_format(): failed to set format");
    }

    m_plane_pitch = mp_output->plane_fmt[0].bytesperline;
}

/*
 * Configure the framerate on v4l2 output port
 */
void RenderStream::init_v4l2_framerate() {
    int ret;

    struct v4l2_streamparm stream;
    memset(&stream, 0, sizeof(struct v4l2_streamparm));
    stream.parm.output.timeperframe.numerator = 1;
    stream.parm.output.timeperframe.denominator = 30;

    stream.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_PARM, &stream);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2_framerate(): failed to set stream params");
    }
}

/*
 * Configure h264 encoder settings
 */
void RenderStream::init_v4l2_h264_ctrls() {
    int ret;

    static std::map<uint, int> h264_encoder_map = {
        {V4L2_CID_MPEG_VIDEO_REPEAT_SEQ_HEADER, 1},
        {V4L2_CID_MPEG_VIDEO_HEADER_MODE, V4L2_MPEG_VIDEO_HEADER_MODE_JOINED_WITH_1ST_FRAME},
        {V4L2_CID_MPEG_VIDEO_H264_PROFILE, V4L2_MPEG_VIDEO_H264_PROFILE_HIGH},
        {V4L2_CID_MPEG_VIDEO_H264_LEVEL, V4L2_MPEG_VIDEO_H264_LEVEL_4_2},
        {V4L2_CID_MPEG_VIDEO_BITRATE, 4000000},
        {V4L2_CID_MPEG_VIDEO_H264_I_PERIOD, 30},
        {V4L2_CID_MPEG_VIDEO_H264_MIN_QP, 16},
        {V4L2_CID_MPEG_VIDEO_H264_MAX_QP, 32}
    };

    for (auto const& [key, val] : h264_encoder_map) {
        struct v4l2_control ctl = {}; 
        ctl.id = key;
        ctl.value = val;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_CTRL, &ctl);

        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_h264_ctrls(): failed to set v4l2 ctl");
        }

        struct v4l2_control g_ctl = {};
        g_ctl.id = key;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_G_CTRL, &g_ctl);

        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_h264_ctrls(): failed to get v4l2 ctl");
        }

        if (g_ctl.value != val) {
            qDebug(renderstream) << "RenderStream::init_v4l2_h264_ctrls(): ctl did not match after setting <" << key << ">: " << val;
        }
    }
}

/* 
 * Ask the V4L2 driver to allocate buffers for the "capture" (h264) side of the
 * encoder.
 */
void RenderStream::init_v4l2_capture_buffers() {
    int ret;

    struct v4l2_requestbuffers capture_buf = {};
    capture_buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    capture_buf.memory = V4L2_MEMORY_MMAP;
    capture_buf.count = m_v4l2_capture_buffer_count;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_REQBUFS, &capture_buf);
    if (ret == -1) {
        throw std::system_error(errno, 
                                std::generic_category(), 
                                "RenderStream::init_v4l2_capture_buffers(): buffer request failed");
    }

    /* 
     * We asked for a specific number of "capture" buffers, but the driver may require more
     * or provide less.
     */
    m_v4l2_capture_buffer_count = capture_buf.count;

    /* 
     * MMAP the "capture" buffers allocated by the v4l2 driver, then queue all of them
     * in the driver for use.
     */
    for (uint32_t i = 0; i < m_v4l2_capture_buffer_count; i++) {
        /* 
         * The only thing the rest of the system actually needs is the buffer index,
         * the address where the mmap'd buffer starts in memory, and the length of the
         * buffer.
         */
        V4L2Capture::MMAPBuffer mmap_buf;
        struct v4l2_buffer buf;
        struct v4l2_plane planes[VIDEO_MAX_PLANES] = {};

        memset(&buf, 0, sizeof(buf));
            
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        buf.length = VIDEO_MAX_PLANES;
        buf.m.planes = planes;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QUERYBUF, &buf);
        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_capture_buffers(): query failed");
        }

        mmap_buf.length = buf.m.planes[0].length;
        mmap_buf.start = mmap(NULL,
                               mmap_buf.length,
                               PROT_READ | PROT_WRITE,
                               MAP_SHARED,
                               m_v4l2_h264_encoder,
                               buf.m.planes[0].m.mem_offset);

        if (mmap_buf.start == MAP_FAILED) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_capture_buffers(): MMAP failed");
        }
        
        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &buf);
        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_capture_buffers(): queue failed");
        }

        m_v4l2_capture_buffers.push_back(mmap_buf);
    }
}

/* 
 * Ask the V4L2 driver to allocate buffers for the "output" (raw) side of the
 * encoder.
 */
void RenderStream::init_v4l2_output_buffers() {
    int ret;

    struct v4l2_requestbuffers output_buf = {};
    output_buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    output_buf.memory = V4L2_MEMORY_MMAP;
    output_buf.count = m_v4l2_output_buffer_count;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_REQBUFS, &output_buf);
    if (ret == -1) {
        throw std::system_error(errno,
                                std::generic_category(),
                                "RenderStream::init_v4l2_output_buffers(): buffer request failed");
    }

    /* 
     * We asked for a specific number of "output" buffers, but the driver may require more
     * or provide less.
     */
    m_v4l2_output_buffer_count = output_buf.count;

    /* 
     * DMABuf export the "output" buffers allocated by the v4l2 driver.
     * 
     * It is also possible to import dmabufs from another driver, including OpenGL,
     * however that generally leads to the memory being in a tiled format and it is
     * not clear how to ensure that works correctly in V4L2, as there is no way to 
     * tell V4L2 that the dmabuf is in a tiled format.
     */
    for (uint32_t i = 0; i < m_v4l2_output_buffer_count; i++) {
        struct v4l2_buffer buf;
        struct v4l2_plane planes[VIDEO_MAX_PLANES] = {};

        memset(&buf, 0, sizeof(buf));

        buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;

        /* 
         * For dmabuf export we request mmap buffers first and then export them afterward.
         *
         * There is another memory type, V4L2_MEMORY_DMABUF, but it is for dmabuf import
         * and intended to be used with the VIDIOC_QBUF ioctl
         */
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        buf.length = VIDEO_MAX_PLANES;
        buf.m.planes = planes;
        buf.field = V4L2_FIELD_NONE;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QUERYBUF, &buf);
        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_output_buffers(): query failed");
        }

        m_offsets[buf.index] = mmap(NULL,
                                     buf.m.planes[0].length,
                                     PROT_READ | PROT_WRITE,
                                     MAP_SHARED,
                                     m_v4l2_h264_encoder,
                                     buf.m.planes[0].m.mem_offset);

        if (m_offsets[buf.index] == MAP_FAILED) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_output_buffers(): mmap failed");
        }

        struct v4l2_exportbuffer expbuf = {};
        memset(&expbuf, 0, sizeof(expbuf));

        expbuf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        expbuf.index = buf.index;
        expbuf.plane = 0;
        expbuf.flags = O_CLOEXEC | O_RDWR;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_EXPBUF, &expbuf);
        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_output_buffers(): dmabuf export failed");
        }

        buf.m.planes[0].m.fd = expbuf.fd;
        m_dmabuf[buf.index] = expbuf.fd;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &buf);
        if (ret == -1) {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "RenderStream::init_v4l2_output_buffers(): queue failed");
        }
    }
}

void RenderStream::init_gl() {
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    
    m_glDiscardFramebufferEXT = reinterpret_cast<PFNGLDISCARDFRAMEBUFFEREXTPROC>(eglGetProcAddress("glDiscardFramebufferEXT"));
    g_assert(m_glDiscardFramebufferEXT);

    m_eglCreateImage = reinterpret_cast<PFNEGLCREATEIMAGEPROC>(eglGetProcAddress("eglCreateImage"));
    g_assert(m_eglCreateImage);

    m_eglDestroyImage = reinterpret_cast<PFNEGLDESTROYIMAGEPROC>(eglGetProcAddress("eglDestroyImage"));
    g_assert(m_eglDestroyImage);

    m_glEGLImageTargetTexture2DOES = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    Q_ASSERT(m_glEGLImageTargetTexture2DOES);

    #if defined(_TERRAPIN_GL_DEBUG)
    Q_ASSERT(ctx->hasExtension(QByteArrayLiteral("GL_KHR_debug")));

    m_gl_logger = new QOpenGLDebugLogger(nullptr);
    m_gl_logger->initialize();

    QObject::connect(m_gl_logger, &QOpenGLDebugLogger::messageLogged, [](const QOpenGLDebugMessage &debugMessage) {
        qDebug(renderstream) << "GL:" << debugMessage;
    });

    m_gl_logger->startLogging();

    // clear the internal message log, any new messages logged since startLogging()
    // was called will arrive via the messageLogged() signal instead.
    const QList<QOpenGLDebugMessage> messages = m_gl_logger->loggedMessages();
    for (const QOpenGLDebugMessage &debugMessage : messages) {
        qDebug(renderstream) << "GL:" << debugMessage;
    }
    #endif

    const char* rgba_vertex_shader_source = R"glsl(
        #version 300 es
        layout(location = 0) in vec4 in_position;
        layout(location = 1) in vec2 in_TexCoord;
        out vec2 vTexCoord;
        void main() {
            gl_Position = vec4(-in_position.x, -in_position.y, 0.0, 1.0);
            vTexCoord = in_TexCoord;
        }
    )glsl";

    const char* rgba_fragment_shader_source = R"glsl(
        #version 300 es
        precision mediump float;
        uniform sampler2D screenTexture;
        in vec2 vTexCoord;
        out vec4 color;
        void main() {
        color = texture(screenTexture, vTexCoord);
        }
    )glsl";

    /* 
     * todo: convert this to use QOpenGLShaderProgram like the camera side does
     *       in LibcameraGLRenderNode
     */
    m_vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glCheck("glCreateShader");
    Q_ASSERT(m_vertex_shader);

    glShaderSource(m_vertex_shader, 1, &rgba_vertex_shader_source, NULL);
    glCheck("glShaderSource");
    Q_ASSERT(m_vertex_shader);

    glCompileShader(m_vertex_shader);
    glCheck("glCompileShader");
    Q_ASSERT(m_vertex_shader);

    GLint isCompiled = 0;
    glGetShaderiv(m_vertex_shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE) {
        GLint maxLength = 0;
        glGetShaderiv(m_vertex_shader, GL_INFO_LOG_LENGTH, &maxLength);

        // The maxLength includes the NULL character
        std::vector<GLchar> errorLog(maxLength);
        glGetShaderInfoLog(m_vertex_shader, maxLength, &maxLength, &errorLog[0]);

        std::string estr(errorLog.begin(), errorLog.end());

        qCritical(renderstream) << estr.c_str();

        glDeleteShader(m_vertex_shader);
        throw std::runtime_error("RenderStream::init_gl(): vertex shader compile failed");;
    }

    m_fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glCheck("glCreateShader");

    glShaderSource(m_fragment_shader, 1, &rgba_fragment_shader_source, NULL);
    glCheck("glShaderSource");

    glCompileShader(m_fragment_shader);
    glCheck("glCompileShader");

    glGetShaderiv(m_fragment_shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE) {
        GLint maxLength = 0;
        glGetShaderiv(m_fragment_shader, GL_INFO_LOG_LENGTH, &maxLength);

        std::vector<GLchar> errorLog(maxLength);
        glGetShaderInfoLog(m_fragment_shader, maxLength, &maxLength, &errorLog[0]);

        std::string estr(errorLog.begin(), errorLog.end());

        qCritical(renderstream) << estr.c_str();

        glDeleteShader(m_fragment_shader);
        throw std::runtime_error("RenderStream::init_gl(): fragment shader compile failed");;
    }

    m_capture_program = glCreateProgram();
    glCheck("glCreateProgram");

    glAttachShader(m_capture_program, m_fragment_shader);
    glCheck("glAttachShader(fragment)");

    glAttachShader(m_capture_program, m_vertex_shader);
    glCheck("glAttachShader(vertex)");

    glLinkProgram(m_capture_program);
    glCheck("glLinkProgram");
}

void RenderStream::prepare() {
    #if defined(_TERRAPIN_QT_PRIVATE)
    QQuickItemPrivate *priv = static_cast<QQuickItemPrivate*>(QObjectPrivate::get(this));
    QQuickItemLayer *layer = priv->layer();
    #endif
}

void RenderStream::render() {
    m_elapsed_timer.start();

    if (!m_init_gl) {
        m_init_gl = true;
        init_gl();
    }

    Q_ASSERT(m_frame_width != 0);
    Q_ASSERT(m_frame_height != 0);

    int ret;

    v4l2_buffer buf;
    v4l2_plane planes[VIDEO_MAX_PLANES] = {};
    memset(&buf, 0, sizeof(buf));

    buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.field = V4L2_FIELD_NONE;
    buf.length = 1;
    buf.m.planes = planes;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_DQBUF, &buf);
    if (ret < 0) {
        throw std::runtime_error("RenderStream::render(): dequeue failed");
    }

    buf.m.planes[0].bytesused = m_frame_width * m_frame_height * 4;

    QPlatformNativeInterface *nativeInterface = QGuiApplication::platformNativeInterface();

    EGLDisplay eglDisplay = nativeInterface->nativeResourceForIntegration("egldisplay");
    Q_ASSERT(eglDisplay);

    EGLContext eglContext = nativeInterface->nativeResourceForContext("eglcontext", QOpenGLContext::currentContext());
    Q_ASSERT(eglContext);

    if (m_cap_framebuffer[buf.index] == 0) {
        glGenFramebuffers(1, &m_cap_framebuffer[buf.index]);
        glCheck("glGenFramebuffers");
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_cap_framebuffer[buf.index]);
    glCheck("glBindFramebuffer");

    glActiveTexture(GL_TEXTURE0);
    glCheck("glActiveTexture");

    const GLenum discard_att[4] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT, GL_STENCIL_ATTACHMENT, GL_DEPTH_STENCIL_ATTACHMENT };

    glInvalidateFramebuffer(GL_FRAMEBUFFER, 4, discard_att);
    glCheck("glInvalidateFramebuffer");

    if (m_cap_tex[buf.index] == 0) {
        EGLImage m_dmabuf_image = EGL_NO_IMAGE;

        Q_ASSERT(m_dmabuf[buf.index]);

        EGLAttrib const attribute_list_capture[] = {
            EGL_WIDTH, m_frame_width,
            EGL_HEIGHT, m_frame_height,
            EGL_LINUX_DRM_FOURCC_EXT, DRM_FORMAT_ARGB8888,
            EGL_DMA_BUF_PLANE0_FD_EXT, m_dmabuf[buf.index],
            EGL_DMA_BUF_PLANE0_OFFSET_EXT, (int)0,
            EGL_DMA_BUF_PLANE0_PITCH_EXT, (int)m_plane_pitch,
            EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, DRM_FORMAT_MOD_LINEAR & 0xFFFFFFFF,
            EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, DRM_FORMAT_MOD_LINEAR >> 32,
            EGL_NONE
        };

        m_dmabuf_image = m_eglCreateImage(eglDisplay,
                                          EGL_NO_CONTEXT,
                                          EGL_LINUX_DMA_BUF_EXT,
                                          (EGLClientBuffer)nullptr,
                                          attribute_list_capture);    
        eglCheck("eglCreateImage");

        if (m_dmabuf_image == EGL_NO_IMAGE) {
            qCritical(renderstream) << "eglCreateImage failed";
            window()->resetOpenGLState();
            return;
        }    

        glGenTextures(1, &m_cap_tex[buf.index]);
        glCheck("glGenTextures(m_cap_tex)");

        glBindTexture(GL_TEXTURE_2D, m_cap_tex[buf.index]);
        glCheck("glBindTexture");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glCheck("glTexParameteri(GL_TEXTURE_MAG_FILTER, GL_NEAREST)");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glCheck("glTexParameteri(GL_TEXTURE_MIN_FILTER, GL_NEAREST)");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glCheck("glTexParameteri(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE)");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glCheck("glTexParameteri(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE)");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_R_OES, GL_CLAMP_TO_EDGE);
        glCheck("glTexParameteri(GL_TEXTURE_WRAP_R_OES, GL_CLAMP_TO_EDGE)");

        m_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, (GLeglImageOES)m_dmabuf_image);
        glCheck("glEGLImageTargetTexture2DOES");

        m_eglDestroyImage(eglDisplay, (GLeglImageOES)m_dmabuf_image); 
        eglCheck("eglDestroyImage");

        /* 
         * Attach the texture to the gl framebuffer as a color attachment,
         * tied to V4L2 buffer indexes.
         */
        glFramebufferTexture2D(GL_FRAMEBUFFER,
                               GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D,
                               m_cap_tex[buf.index],
                               0);
        glCheck("glFramebufferTexture2D");

        auto fbstat = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (fbstat != GL_FRAMEBUFFER_COMPLETE) {
            qCritical(renderstream) << "framebuffer failed to bind: " << fbstat;
            window()->resetOpenGLState();
            return;
        }
    }

    glViewport(0, 0, m_frame_width, m_frame_height);
    glCheck("glViewport");

    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    
    glClearColor(0.0, 0.0, 0.0, 0.0);
    glCheck("glClearColor");

    glClear(GL_COLOR_BUFFER_BIT);
    glCheck("glClear");
    
    glUseProgram(m_capture_program);
    glCheck("glUseProgram");

    GLfloat vVertices[] = {
            -1.0, -1.0, 0.0, 0.0,
             1.0, -1.0, 0.0, 0.0,
            -1.0,  1.0, 0.0, 0.0,
             1.0,  1.0, 0.0, 0.0
    };

    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, vVertices);
    glCheck("glVertexAttribPointer");

    glEnableVertexAttribArray(0);
    glCheck("glEnableVertexAttribArray");

    GLfloat vTexCoords[] = {
            1.0f, 1.0f,
            0.0f, 1.0f,
            1.0f, 0.0f,
            0.0f, 0.0f,
    };

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, vTexCoords);
    glCheck("glVertexAttribPointer");

    glEnableVertexAttribArray(1);
    glCheck("glEnableVertexAttribArray");

    GLuint screenTextureHandle = glGetUniformLocation(m_capture_program, "screenTexture");
    glCheck("glGetUniformLocation(screenTexture)");

    glUniform1i(screenTextureHandle, 0);
    glCheck("glUniform1i(screenTexture)");

    QSGTexture *texture = textureProvider()->texture();
    texture->bind();

    // disable until the rendered quad's vertex order is changed
    //glEnable(GL_CULL_FACE);
    //glCheck("glEnable");

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glCheck("glDrawArrays");

    glInvalidateFramebuffer(GL_FRAMEBUFFER, 4, discard_att);
    glCheck("glInvalidateFramebuffer");

    glFinish();
    glCheck("glFinish");

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    auto now = (uint64_t)(ts.tv_nsec / 1000) + (uint64_t)ts.tv_sec * 1000000;

    struct timeval tv;
    tv.tv_sec = now / 1000000;
    tv.tv_usec = now % 1000000;

    buf.timestamp = tv;
    buf.sequence = m_sequence;
    m_sequence++;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &buf);
    if (ret == -1) {
        throw std::runtime_error("RenderStream::render(): queue failed");
    }

    window()->resetOpenGLState();
}
