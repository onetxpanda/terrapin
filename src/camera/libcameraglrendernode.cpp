#include <QApplication>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>

#include <qpa/qplatformnativeinterface.h>

#include <libdrm/drm_fourcc.h>

#include "libcameraglrendernode.hpp"
#include "cameraitem.hpp"
#include "util.hpp"

#include <GL/gl.h>

Q_DECLARE_LOGGING_CATEGORY(cameraglrendernode)
Q_LOGGING_CATEGORY(cameraglrendernode, "cameraglrendernode")

void LibcameraGLRenderNode::init() {
    m_eglCreateImageKHR = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(eglGetProcAddress("eglCreateImageKHR"));
    m_eglDestroyImageKHR = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR"));
    m_glEGLImageTargetTexture2DOES = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    if (!m_eglCreateImageKHR || !m_eglDestroyImageKHR || !m_glEGLImageTargetTexture2DOES) {
        qCritical(cameraglrendernode) << "failed to resolve EGL image extension functions";
        return;
    }

    m_program = new QOpenGLShaderProgram;

    /*
     * todo: matrix is being ignored here, but it may not matter
     * due to the way the code is currently being used
     */
    static const char *vertexShaderSource =
        "attribute vec4 in_position;\n"
        "attribute vec2 in_TexCoord;\n"
        "uniform mat4 qt_Matrix;\n"
        "varying vec2 vTextureCoord;\n"
        "void main() {\n"
        "   gl_Position = qt_Matrix * vec4(in_position.xy, 0.0, 1.0);\n"
        "   vTextureCoord = in_TexCoord;\n"
        "}\n";


    static const char *fragmentShaderSource =
        "#extension GL_OES_EGL_image_external : require\n"
        "precision highp float;\n"
        "varying vec2 vTextureCoord;\n"
        "uniform highp float qt_Opacity;\n"
        "uniform samplerExternalOES sTexture;\n"
        "void main() {\n"
        "   gl_FragColor = texture2D(sTexture, vTextureCoord) * qt_Opacity;\n"
        "}\n";

    m_program->addCacheableShaderFromSourceCode(QOpenGLShader::Vertex, vertexShaderSource);
    m_program->addCacheableShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShaderSource);
    m_program->bindAttributeLocation("in_position", 0);
    m_program->bindAttributeLocation("in_TexCoord", 1);

    if (!m_program->link()) {
        qCritical() << "shader failed to link: " << m_program->log();
        delete m_program;
        m_program = nullptr;
        return;
    }

    m_matrixUniform = m_program->uniformLocation("qt_Matrix");
    m_opacityUniform = m_program->uniformLocation("qt_Opacity");
    m_samplerUniform = m_program->uniformLocation("sTexture");

    const int VERTEX_SIZE = 8 * sizeof(GLfloat);

    m_vbo = new QOpenGLBuffer;
    m_vbo->create();
    m_vbo->bind();

    if (m_rotate) {
        GLfloat vTexCoord[8] = {
            1.0f, 1.0f,
            1.0f, 0.0f,
            0.0f, 1.0f,
            0.0f, 0.0f,
        }; 
        m_vbo->allocate(VERTEX_SIZE + sizeof(vTexCoord));
        m_vbo->write(VERTEX_SIZE, vTexCoord, sizeof(vTexCoord));
    }
    else {
        GLfloat vTexCoord[8] = {
            0.0f, 0.0f,
            0.0f, 1.0f,
            1.0f, 0.0f,
            1.0f, 1.0f,
        }; 
        m_vbo->allocate(VERTEX_SIZE + sizeof(vTexCoord));
        m_vbo->write(VERTEX_SIZE, vTexCoord, sizeof(vTexCoord));
    }

    m_vbo->release();
}

void LibcameraGLRenderNode::newBuffer(const CameraBuffer &buffer) {
    CameraBuffer &entry = m_buffers[buffer.fd];
    unsigned int existing_texture = entry.texture;
    entry = buffer;
    entry.texture = existing_texture;
    m_buffer = &entry;
}

void LibcameraGLRenderNode::render(const RenderState *state) {    
    QOpenGLFunctions *f = QOpenGLContext::currentContext()->functions();

    if (!m_stale_textures.empty()) {
        f->glDeleteTextures(m_stale_textures.size(), m_stale_textures.data());
        m_stale_textures.clear();
    }

    if (!m_program) {
        init();
        if (!m_program) {
            return;
        }
    }

    if (!m_buffer) {
        return;
    }

    m_program->bind();

    auto qt_Matrix = *state->projectionMatrix() * *matrix();
    auto qt_Opacity = float(inheritedOpacity());

    m_program->setUniformValue(m_matrixUniform, qt_Matrix);
    m_program->setUniformValue(m_opacityUniform, qt_Opacity);
    m_program->setUniformValue(m_samplerUniform, 0);

    m_vbo->bind();

    QPointF p0(0, 0);
    QPointF p1(0, m_height);
    QPointF p2(m_width, 0);
    QPointF p3(m_width, m_height);

    GLfloat vertices[8] = {
        GLfloat(p0.x()), GLfloat(p0.y()),
        GLfloat(p1.x()), GLfloat(p1.y()),
        GLfloat(p2.x()), GLfloat(p2.y()),
        GLfloat(p3.x()), GLfloat(p3.y()),
    };

    m_vbo->write(0, vertices, sizeof(vertices));

    f->glActiveTexture(GL_TEXTURE0);
    glCheck("glActiveTexture");

    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 2);
    m_program->setAttributeBuffer(1, GL_FLOAT, sizeof(vertices), 2);
    m_program->enableAttributeArray(0);
    m_program->enableAttributeArray(1);

    f->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    f->glEnable(GL_DEPTH_TEST);

    if (state->scissorEnabled()) {
        f->glEnable(GL_SCISSOR_TEST);
        // already bottom-up
        const QRect r = state->scissorRect();
        f->glScissor(r.x(), r.y(), r.width(), r.height());
    }

    if (state->stencilEnabled()) {
        f->glEnable(GL_STENCIL_TEST);
        f->glStencilFunc(GL_EQUAL, state->stencilValue(), 0xFF);
        f->glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    }

    if (m_buffer->texture == 0) {
        std::vector<EGLint> v_attribs;

#warning TODO: deduplicate this
        if (m_buffer->fourcc == DRM_FORMAT_YUV420) {
            v_attribs = {
                EGL_WIDTH, static_cast<EGLint>(m_buffer->width),
                EGL_HEIGHT, static_cast<EGLint>(m_buffer->height),
                EGL_LINUX_DRM_FOURCC_EXT, m_buffer->fourcc,
                EGL_DMA_BUF_PLANE0_FD_EXT, m_buffer->fd,
                EGL_DMA_BUF_PLANE0_OFFSET_EXT, m_buffer->offset,
                EGL_DMA_BUF_PLANE0_PITCH_EXT, static_cast<EGLint>(m_buffer->stride),
                EGL_DMA_BUF_PLANE1_FD_EXT, m_buffer->fd,
                EGL_DMA_BUF_PLANE1_OFFSET_EXT, static_cast<EGLint>(m_buffer->offset + m_buffer->stride * m_buffer->height),
                EGL_DMA_BUF_PLANE1_PITCH_EXT, static_cast<EGLint>(m_buffer->stride / 2),
                EGL_DMA_BUF_PLANE2_FD_EXT, m_buffer->fd,
                EGL_DMA_BUF_PLANE2_OFFSET_EXT, static_cast<EGLint>(m_buffer->offset + m_buffer->stride * m_buffer->height + (m_buffer->stride / 2) * (m_buffer->height / 2)),
                EGL_DMA_BUF_PLANE2_PITCH_EXT, static_cast<EGLint>(m_buffer->stride / 2),
                EGL_YUV_COLOR_SPACE_HINT_EXT, m_buffer->encoding,
                EGL_SAMPLE_RANGE_HINT_EXT, m_buffer->range,
                EGL_NONE
            };
        }
        else if (m_buffer->fourcc == DRM_FORMAT_YUYV) {
            v_attribs = {
                EGL_WIDTH, static_cast<EGLint>(m_buffer->width),
                EGL_HEIGHT, static_cast<EGLint>(m_buffer->height),
                EGL_LINUX_DRM_FOURCC_EXT, m_buffer->fourcc,
                EGL_DMA_BUF_PLANE0_FD_EXT, m_buffer->fd,
                EGL_DMA_BUF_PLANE0_OFFSET_EXT, m_buffer->offset,
                EGL_DMA_BUF_PLANE0_PITCH_EXT, static_cast<EGLint>(m_buffer->stride),
                EGL_YUV_COLOR_SPACE_HINT_EXT, m_buffer->encoding,
                EGL_SAMPLE_RANGE_HINT_EXT, m_buffer->range,
                EGL_NONE
            };
        }

        QPlatformNativeInterface *nativeInterface = QGuiApplication::platformNativeInterface();
        EGLDisplay eglDisplay = nativeInterface ? nativeInterface->nativeResourceForIntegration("egldisplay") : EGL_NO_DISPLAY;
        if (!eglDisplay || eglDisplay == EGL_NO_DISPLAY) {
            qCritical(cameraglrendernode) << "failed to get EGLDisplay";
            m_program->disableAttributeArray(0);
            m_program->disableAttributeArray(1);
            return;
        }

        //EGLContext eglContext = nativeInterface->nativeResourceForContext("eglcontext", QOpenGLContext::currentContext());
        //Q_ASSERT(eglContext);

        EGLImageKHR image = m_eglCreateImageKHR(eglDisplay,
                                                EGL_NO_CONTEXT,
                                                EGL_LINUX_DMA_BUF_EXT,
                                                NULL,
                                                v_attribs.data());
        eglCheck("eglCreateImageKHR");

        if (!image) {
            qCritical(cameraglrendernode) << "failed to import fd" << m_buffer->fd;
            m_program->disableAttributeArray(0);
            m_program->disableAttributeArray(1);
            return;
        }

        f->glGenTextures(1, &m_buffer->texture);
        glCheck("glGenTextures");

        f->glBindTexture(GL_TEXTURE_EXTERNAL_OES, m_buffer->texture);
        glCheck("glBindTexture");

        f->glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glCheck("glTexParameteri");

        f->glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glCheck("glTexParameteri");

        f->glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glCheck("glTexParameteri");

        f->glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glCheck("glTexParameteri");

        /*
         * QtOpenGLFunctions does not contain these, so they are being called
         * directly. 
         *
         * They are located with eglGetProcAddress() in LibcameraGLRenderNode::init()
         */
        m_glEGLImageTargetTexture2DOES(GL_TEXTURE_EXTERNAL_OES, image);
        glCheck("glEGLImageTargetTexture2DOES");

        m_eglDestroyImageKHR(eglDisplay, image);
        eglCheck("eglDestroyImageKHR");
    }

    f->glBindTexture(GL_TEXTURE_EXTERNAL_OES, m_buffer->texture);
    glCheck("glBindTexture");

    /* 
     * Render the EGLImage-backed texture containing the camera frame
     */
    f->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glCheck("glDrawArrays");  

    m_program->disableAttributeArray(0);
    m_program->disableAttributeArray(1);
}


void LibcameraGLRenderNode::releaseResources() {
    delete m_program;
    m_program = nullptr;

    if (m_vbo) {
        if (QOpenGLContext::currentContext()) {
            m_vbo->destroy();
        }
        delete m_vbo;
        m_vbo = nullptr;
    }

    if (QOpenGLContext::currentContext()) {
        QOpenGLFunctions *f = QOpenGLContext::currentContext()->functions();
        for (const auto &kv : m_buffers) {
            if (kv.second.texture != 0) {
                m_stale_textures.push_back(kv.second.texture);
            }
        }
        if (!m_stale_textures.empty()) {
            f->glDeleteTextures(m_stale_textures.size(), m_stale_textures.data());
        }
    }

    m_stale_textures.clear();
    m_buffers.clear();
    m_buffer = nullptr;
}
