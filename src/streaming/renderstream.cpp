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


RenderStream::RenderStream(QQuickItem *parent): QQuickItem{parent}
{
    m_elapsed_timer.start();
}

RenderStream::~RenderStream() {}

void RenderStream::watchdog()
{
    if (m_elapsed_timer.elapsed() >= RENDERSTREAM_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(renderstream) << "no frame to render within watchdog timeout";
    }
}

void RenderStream::run()
{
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

    init_v4l2();

    QObject::connect(window(), &QQuickWindow::beforeRendering, this, &RenderStream::prepare, Qt::DirectConnection);
    QObject::connect(window(), &QQuickWindow::afterRendering, this, &RenderStream::render, Qt::DirectConnection);

    m_watchdog.setSingleShot(false);
    m_watchdog.start(1000);
    QObject::connect(&m_watchdog, &QTimer::timeout, this, &RenderStream::watchdog);
}

void RenderStream::init_v4l2()
{
    m_v4l2_m2m_h264_encoder = new V4l2m2mh264(m_frame_width,
                                              m_frame_height,
                                              30,
                                              4000000);

    m_v4l2_capture = new V4L2Capture;
    m_v4l2_capture->setH264Encoder(m_v4l2_m2m_h264_encoder->get_encoder_fd());
    m_v4l2_capture->setMMAPBuffers(m_v4l2_m2m_h264_encoder->getMMAPBuffers());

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
    WSStreamOutput *m_ws_stream_output = new WSStreamOutput(StreamDestination::WS);
    QThread *m_ws_stream_output_thread = new QThread();
    m_ws_stream_output_thread->setObjectName(m_ws_stream_output->metaObject()->className());
    m_ws_stream_output->moveToThread(m_ws_stream_output_thread);
    QObject::connect(m_ws_stream_output_thread, &QThread::started, m_ws_stream_output, &StreamOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_ws_stream_output, &StreamOutput::h264DataReceived);
    m_ws_stream_output_thread->start();
    m_streams[StreamDestination::WS] = std::pair(m_ws_stream_output_thread, m_ws_stream_output);

    /*
     * Move YouTube stream output to it's own thread
     */
    GstStreamOutput *m_gst_stream_output_rtmp = new GstStreamOutput(StreamDestination::RTMP);
    QThread *m_gst_stream_output_rtmp_thread = new QThread();
    m_gst_stream_output_rtmp_thread->setObjectName(m_gst_stream_output_rtmp->metaObject()->className());
    m_gst_stream_output_rtmp->moveToThread(m_gst_stream_output_rtmp_thread);
    QObject::connect(m_gst_stream_output_rtmp_thread, &QThread::started, m_gst_stream_output_rtmp, &StreamOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_gst_stream_output_rtmp, &StreamOutput::h264DataReceived);
    m_gst_stream_output_rtmp_thread->start();
    m_streams[StreamDestination::RTMP] = std::pair(m_gst_stream_output_rtmp_thread, m_gst_stream_output_rtmp);

    /*
     * Move HomeKit stream output to it's own thread
     */
    GstStreamOutput *m_gst_stream_output_homekit = new GstStreamOutput(StreamDestination::UDPRTP);
    QThread *m_gst_stream_output_homekit_thread = new QThread();
    m_gst_stream_output_homekit_thread->setObjectName(m_gst_stream_output_homekit->metaObject()->className());
    m_gst_stream_output_homekit_thread->moveToThread(m_gst_stream_output_homekit_thread);
    QObject::connect(m_gst_stream_output_homekit_thread, &QThread::started, m_gst_stream_output_homekit, &StreamOutput::run);
    QObject::connect(m_v4l2_capture, &V4L2Capture::h264DataReady, m_gst_stream_output_homekit, &StreamOutput::h264DataReceived);
    m_gst_stream_output_homekit_thread->start();
    m_streams[StreamDestination::UDPRTP] = std::pair(m_gst_stream_output_homekit_thread, m_gst_stream_output_homekit);

    m_v4l2_capture_thread->start();
}

void RenderStream::init_gl()
{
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
        std::vector<GLchar> errorLog(maxLength);
        glGetShaderInfoLog(m_vertex_shader, maxLength, &maxLength, &errorLog[0]);

        std::string estr(errorLog.begin(), errorLog.end());

        qCritical(renderstream) << estr.c_str();

        glDeleteShader(m_vertex_shader);
        throw std::runtime_error("vertex shader compile failed");;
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

        std::vector<GLchar> errorLog(maxLength);
        glGetShaderInfoLog(m_fragment_shader, maxLength, &maxLength, &errorLog[0]);

        std::string estr(errorLog.begin(), errorLog.end());

        qCritical(renderstream) << estr.c_str();

        glDeleteShader(m_fragment_shader);
        throw std::runtime_error("fragment shader compile failed");;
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
    Q_ASSERT(m_v4l2_m2m_h264_encoder != nullptr);

    m_elapsed_timer.start();

    if (!m_init_gl)
    {
        m_init_gl = true;
        init_gl();
    }

    Q_ASSERT(m_frame_width != 0);
    Q_ASSERT(m_frame_height != 0);

    int ret;

    DMABufBuffer dmabuf_buffer = m_v4l2_m2m_h264_encoder->get_render_buffer();

    QPlatformNativeInterface *nativeInterface = QGuiApplication::platformNativeInterface();

    EGLDisplay eglDisplay = nativeInterface->nativeResourceForIntegration("egldisplay");
    Q_ASSERT(eglDisplay);

    EGLContext eglContext = nativeInterface->nativeResourceForContext("eglcontext", QOpenGLContext::currentContext());
    Q_ASSERT(eglContext);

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
            window()->resetOpenGLState();
            return;
        }    

        glGenTextures(1, &m_cap_tex[dmabuf_buffer.index]);
        glCheck("glGenTextures(m_cap_tex)");

        glBindTexture(GL_TEXTURE_2D, m_cap_tex[dmabuf_buffer.index]);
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
                               m_cap_tex[dmabuf_buffer.index],
                               0);
        glCheck("glFramebufferTexture2D");

        auto fbstat = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (fbstat != GL_FRAMEBUFFER_COMPLETE)
        {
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

#warning TODO: this is bad practice, there should be a way to ensure the render is done before the encoder accesses this buffer
    glFinish();
    glCheck("glFinish");

    m_v4l2_m2m_h264_encoder->queue_render_buffer(dmabuf_buffer);

    window()->resetOpenGLState();
}
