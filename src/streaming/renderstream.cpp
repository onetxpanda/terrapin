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
#include "dmabuf_buffer.hpp"

#include <GL/gl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

Q_DECLARE_LOGGING_CATEGORY(renderstream)
Q_LOGGING_CATEGORY(renderstream, "renderstream")


static const char *RtmpEnabledKey = "rtmp/enabled";
static const char *RtmpUrlKey = "rtmp/url";
static const char *RtmpStreamKeyKey = "rtmp/streamKey";
static const char *RtmpAudioModeKey = "rtmp/audioMode";
static const char *RtmpBitrateKbpsKey = "rtmp/bitrateKbps";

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
}

void RenderStream::setRtmpStatus(const QString &status) {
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

RenderStream::~RenderStream() {
    m_watchdog.stop();

    if (window()) {
        QObject::disconnect(window(), &QQuickWindow::afterRendering, this, &RenderStream::render);
    }

    if (m_v4l2_capture) {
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

    delete m_v4l2_m2m_h264_encoder;
    m_v4l2_m2m_h264_encoder = nullptr;

    if (QOpenGLContext::currentContext()) {
        for (unsigned int fb : m_cap_framebuffer) {
            if (fb != 0) {
                glDeleteFramebuffers(1, &fb);
            }
        }
        for (unsigned int tex : m_cap_tex) {
            if (tex != 0) {
                glDeleteTextures(1, &tex);
            }
        }
        if (m_vao != 0) {
            glDeleteVertexArrays(1, &m_vao);
        }
        if (m_vbo_positions != 0) {
            glDeleteBuffers(1, &m_vbo_positions);
        }
        if (m_vbo_texcoords != 0) {
            glDeleteBuffers(1, &m_vbo_texcoords);
        }
        if (m_capture_program != 0) {
            glDeleteProgram(m_capture_program);
        }
        if (m_vertex_shader != 0) {
            glDeleteShader(m_vertex_shader);
        }
        if (m_fragment_shader != 0) {
            glDeleteShader(m_fragment_shader);
        }
    }

#if defined(_TERRAPIN_GL_DEBUG)
    delete m_gl_logger;
    m_gl_logger = nullptr;
#endif
}

void RenderStream::watchdog()
{
    if (!m_streamingEnabled.load()) {
        return;
    }
    int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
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

    /* 
     * 1:1 screen pixels to rendered video pixels keeps things simple,
     * but may require reconsideration. There are ways to render at a
     * different resolution than the element size.
     */
    m_frame_width = width();
    m_frame_height = height();

    Q_ASSERT(m_frame_width > 0);
    Q_ASSERT(m_frame_height > 0);

    m_running = true;

    QObject::connect(this, &RenderStream::forceKeyframe, this, &RenderStream::handleForceKeyframe);

    QObject::connect(window(), &QQuickWindow::beforeRendering, this, &RenderStream::prepare, Qt::DirectConnection);
    QObject::connect(window(), &QQuickWindow::afterRendering, this, &RenderStream::render, Qt::DirectConnection);

    m_watchdog.setSingleShot(false);
    m_watchdog.start(1000);
    QObject::connect(&m_watchdog, &QTimer::timeout, this, &RenderStream::watchdog);

    if (rtmpEnabled()) {
        startRtmpOutput();
    } else {
        setRtmpStatus(QStringLiteral("Off"));
    }
}

void RenderStream::init_v4l2()
{
    if (m_v4l2_m2m_h264_encoder) {
        return;
    }

    m_v4l2_m2m_h264_encoder = new V4l2m2mh264(m_frame_width,
                                              m_frame_height,
                                              30,
                                              rtmpBitrateKbps() * 1000);

    m_v4l2_capture = new V4L2Capture;
    m_v4l2_capture->setH264Encoder(m_v4l2_m2m_h264_encoder->get_encoder_fd());
    m_v4l2_capture->setMMAPBuffers(m_v4l2_m2m_h264_encoder->getMMAPBuffers());

    m_v4l2_capture_thread = new QThread();
    m_v4l2_capture_thread->setObjectName(m_v4l2_capture->metaObject()->className());
    m_v4l2_capture->moveToThread(m_v4l2_capture_thread);
    QObject::connect(m_v4l2_capture_thread, &QThread::started, m_v4l2_capture, &V4L2Capture::loop);
    m_v4l2_capture_thread->start();
}

void RenderStream::startRtmpOutput()
{
    stopRtmpOutput();

    init_v4l2();

    AudioType audio = (rtmpAudioMode() == 1) ? AudioType::None : AudioType::AAC;
    GstStreamOutput *output = new GstStreamOutput(StreamDestination::RTMP, QStringLiteral("rtmp"), audio);
    QThread *thread = new QThread();
    thread->setObjectName(output->metaObject()->className());
    output->moveToThread(thread);
    QObject::connect(thread, &QThread::started, output, &StreamOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, output, &StreamOutput::h264DataReceived);
    QObject::connect(output, &GstStreamOutput::statusChanged, this, &RenderStream::setRtmpStatus, Qt::QueuedConnection);
    setRtmpStatus(QStringLiteral("Connecting"));
    m_streams["rtmp"] = std::pair(thread, output);
    m_last_render_ms.store(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
    m_streamingEnabled.store(true);
    thread->start();
}

void RenderStream::stopRtmpOutput()
{
    m_streamingEnabled.store(false);

    auto it = m_streams.find("rtmp");
    if (it != m_streams.end()) {
        QThread *thread = it->second.first;
        StreamOutput *stream = it->second.second;
        m_streams.erase(it);
        if (m_v4l2_capture && stream) {
            QObject::disconnect(m_v4l2_capture, &V4L2Capture::h264DataReady, stream, &StreamOutput::h264DataReceived);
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

void RenderStream::init_gl()
{
   // qDebug(renderstream) << "RenderStream::init_gl()";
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
    for (const QOpenGLDebugMessage &debugMessage : messages)
    {
        qDebug(renderstream) << "GL:" << debugMessage;
    }
    #endif

#warning TODO: these can probably be shared with the camera classes
    const char* rgba_vertex_shader_source = R"glsl(
        #version 300 es
        layout(location = 0) in vec4 in_position;
        layout(location = 1) in vec2 in_TexCoord;
        out vec2 vTexCoord;
        void main() {
            gl_Position = vec4(in_position.x, in_position.y, 0.0, 1.0);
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
     *       in LibcameraGLRenderNode, and fix the vertex (the shader above does not
     *       need to invert the coordinates)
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
    if (isCompiled == GL_FALSE)
    {
        GLint maxLength = 0;
        glGetShaderiv(m_vertex_shader, GL_INFO_LOG_LENGTH, &maxLength);

        // The maxLength includes the NULL character
        if (maxLength > 0)
        {
            std::vector<GLchar> errorLog(maxLength);
            glGetShaderInfoLog(m_vertex_shader, maxLength, &maxLength, errorLog.data());

            std::string estr(errorLog.begin(), errorLog.end());

            qCritical(renderstream) << estr.c_str();
        }

        glDeleteShader(m_vertex_shader);
        m_vertex_shader = 0;
        throw std::runtime_error("vertex shader compile failed");
    }

    m_fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glCheck("glCreateShader");

    glShaderSource(m_fragment_shader, 1, &rgba_fragment_shader_source, NULL);
    glCheck("glShaderSource");

    glCompileShader(m_fragment_shader);
    glCheck("glCompileShader");

    glGetShaderiv(m_fragment_shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE)
    {
        GLint maxLength = 0;
        glGetShaderiv(m_fragment_shader, GL_INFO_LOG_LENGTH, &maxLength);

        if (maxLength > 0)
        {
            std::vector<GLchar> errorLog(maxLength);
            glGetShaderInfoLog(m_fragment_shader, maxLength, &maxLength, errorLog.data());

            std::string estr(errorLog.begin(), errorLog.end());

            qCritical(renderstream) << estr.c_str();
        }

        glDeleteShader(m_fragment_shader);
        m_fragment_shader = 0;
        glDeleteShader(m_vertex_shader);
        m_vertex_shader = 0;
        throw std::runtime_error("fragment shader compile failed");
    }

    m_capture_program = glCreateProgram();
    glCheck("glCreateProgram");

    glAttachShader(m_capture_program, m_fragment_shader);
    glCheck("glAttachShader(fragment)");

    glAttachShader(m_capture_program, m_vertex_shader);
    glCheck("glAttachShader(vertex)");

    glLinkProgram(m_capture_program);
    glCheck("glLinkProgram");

    GLint isLinked = 0;
    glGetProgramiv(m_capture_program, GL_LINK_STATUS, &isLinked);
    if (isLinked == GL_FALSE)
    {
        GLint maxLength = 0;
        glGetProgramiv(m_capture_program, GL_INFO_LOG_LENGTH, &maxLength);
        if (maxLength > 0)
        {
            std::vector<GLchar> errorLog(maxLength);
            glGetProgramInfoLog(m_capture_program, maxLength, &maxLength, errorLog.data());
            qCritical(renderstream) << errorLog.data();
        }
        glDeleteProgram(m_capture_program);
        m_capture_program = 0;
        glDeleteShader(m_fragment_shader);
        m_fragment_shader = 0;
        glDeleteShader(m_vertex_shader);
        m_vertex_shader = 0;
        throw std::runtime_error("shader program link failed");
    }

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

    // positions
    glGenBuffers(1, &m_vbo_positions);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo_positions);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kSquareVertices), kSquareVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);

    // texcoords
    glGenBuffers(1, &m_vbo_texcoords);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo_texcoords);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kTexCoords), kTexCoords, GL_STATIC_DRAW);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(1);

    // unbind
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void RenderStream::prepare() 
{
    #if defined(_TERRAPIN_QT_PRIVATE)
    QQuickItemPrivate *priv = static_cast<QQuickItemPrivate*>(QObjectPrivate::get(this));
    QQuickItemLayer *layer = priv->layer();
    #endif
}

/*
 * This method is connected to QWindow::afterRendering and will use the texture
 * for this QQuickItem's layer to re-render the item again into another OpenGL
 * FrameBufferObject. In that FBO we will take buffers allocated by V4L2 in
 * linear memory layout, and attach them as color attachments. When we then
 * draw a quad using the QQuickItem texture, it will write directly into
 * the buffer we will pass to the h264 encoder hardware. We intend this to be
 * efficient and hopelly zero-copy, but it remains to be seen if this is really
 * the case given that we are forcing the GPU to render to a linear texture rather
 * than one of the tiled formats it likely prefers. There is also a glFinish() call
 * here, which will reduce performance but may not be an issue in practice if everything
 * runs around 30fps.
 */
void RenderStream::render()
{
    if (!m_streamingEnabled.load() || !m_v4l2_m2m_h264_encoder) {
        return;
    }

    m_last_render_ms.store(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());

    if (!m_init_gl)
    {
        m_init_gl = true;
        init_gl();
    }

    Q_ASSERT(m_frame_width != 0);
    Q_ASSERT(m_frame_height != 0);

    QSGTextureProvider *provider = textureProvider();
    QSGTexture *texture = provider ? provider->texture() : nullptr;
    if (!texture)
    {
        return;
    }

    int ret;

    DMABufBuffer dmabuf_buffer;
    try {
        dmabuf_buffer = m_v4l2_m2m_h264_encoder->get_render_buffer();
    } catch (const std::exception &e) {
        qCritical(renderstream) << e.what();
        window()->resetOpenGLState();
        return;
    }

    if (m_force_keyframe.exchange(false)) {
        dmabuf_buffer.force_keyframe = true;
    }

    QPlatformNativeInterface *nativeInterface = QGuiApplication::platformNativeInterface();

    EGLDisplay eglDisplay = nativeInterface->nativeResourceForIntegration("egldisplay");
    Q_ASSERT(eglDisplay);

    EGLContext eglContext = nativeInterface->nativeResourceForContext("eglcontext", QOpenGLContext::currentContext());
    Q_ASSERT(eglContext);

    if (dmabuf_buffer.index < 0)
    {
        window()->resetOpenGLState();
        return;
    }
    if (static_cast<size_t>(dmabuf_buffer.index) >= m_cap_framebuffer.size())
    {
        m_cap_framebuffer.resize(dmabuf_buffer.index + 1, 0);
        m_cap_tex.resize(dmabuf_buffer.index + 1, 0);
    }

    if (m_cap_framebuffer[dmabuf_buffer.index] == 0)
    {
        glGenFramebuffers(1, &m_cap_framebuffer[dmabuf_buffer.index]);
        glCheck("glGenFramebuffers");
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_cap_framebuffer[dmabuf_buffer.index]);
    glCheck("glBindFramebuffer");

    glActiveTexture(GL_TEXTURE0);
    glCheck("glActiveTexture");

    const GLenum discard_att[4] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT, GL_STENCIL_ATTACHMENT, GL_DEPTH_STENCIL_ATTACHMENT };

    glInvalidateFramebuffer(GL_FRAMEBUFFER, 4, discard_att);
    glCheck("glInvalidateFramebuffer");

    if (m_cap_tex[dmabuf_buffer.index] == 0)
    {
        EGLImage m_dmabuf_image = EGL_NO_IMAGE;

        EGLAttrib const attribute_list_capture[] = {
            EGL_WIDTH, m_frame_width,
            EGL_HEIGHT, m_frame_height,
            EGL_LINUX_DRM_FOURCC_EXT, DRM_FORMAT_ARGB8888,
            EGL_DMA_BUF_PLANE0_FD_EXT, dmabuf_buffer.fd,
            EGL_DMA_BUF_PLANE0_OFFSET_EXT, dmabuf_buffer.offset,
            EGL_DMA_BUF_PLANE0_PITCH_EXT, dmabuf_buffer.plane_pitch,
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

        if (m_dmabuf_image == EGL_NO_IMAGE)
        {
            qCritical(renderstream) << "eglCreateImage failed";
            try {
                m_v4l2_m2m_h264_encoder->queue_render_buffer(dmabuf_buffer);
            } catch (const std::exception &e) {
                qCritical(renderstream) << e.what();
            }
            window()->resetOpenGLState();
            return;
        }    

        glGenTextures(1, &m_cap_tex[dmabuf_buffer.index]);
        glCheck("glGenTextures(m_cap_tex)");

        glBindTexture(GL_TEXTURE_2D, m_cap_tex[dmabuf_buffer.index]);
        glCheck("glBindTexture");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glCheck("glTexParameteri(GL_TEXTURE_MAG_FILTER, GL_LINEAR)");

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glCheck("glTexParameteri(GL_TEXTURE_MIN_FILTER, GL_LINEAR)");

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
                               m_cap_tex[dmabuf_buffer.index],
                               0);
        glCheck("glFramebufferTexture2D");

        auto fbstat = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (fbstat != GL_FRAMEBUFFER_COMPLETE)
        {
            qCritical(renderstream) << "framebuffer failed to bind: " << fbstat;
            glDeleteTextures(1, &m_cap_tex[dmabuf_buffer.index]);
            m_cap_tex[dmabuf_buffer.index] = 0;
            try {
                m_v4l2_m2m_h264_encoder->queue_render_buffer(dmabuf_buffer);
            } catch (const std::exception &e) {
                qCritical(renderstream) << e.what();
            }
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

    GLint screenTextureHandle = glGetUniformLocation(m_capture_program, "screenTexture");
    glCheck("glGetUniformLocation(screenTexture)");

    if (screenTextureHandle >= 0) {
        glUniform1i(screenTextureHandle, 0);
        glCheck("glUniform1i(screenTexture)");
    }

    texture->bind();
    GLuint qTexId = texture->textureId();
    //qDebug(renderstream) << "QSG texture id:" << qTexId << " width:" << texture->textureSize().width() << " height:" << texture->textureSize().height();

    // disable until the rendered quad's vertex order is changed
    //glEnable(GL_CULL_FACE);
    //glCheck("glEnable");

    glBindVertexArray(m_vao);
    glCheck("glBindVertexArray(m_vao)");

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glCheck("glDrawArrays");

    glBindVertexArray(0);
    glCheck("glBindVertexArray(0)");

#warning TODO: this is bad practice, there should be a way to ensure the render is done before the encoder accesses this buffer
    glFinish();
    glCheck("glFinish");

    try {
        m_v4l2_m2m_h264_encoder->queue_render_buffer(dmabuf_buffer);
    } catch (const std::exception &e) {
        qCritical(renderstream) << e.what();
    }

    window()->resetOpenGLState();
}
