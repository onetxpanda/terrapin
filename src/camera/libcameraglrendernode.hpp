#ifndef _LIBCAMERA_GL_RENDER_NODE_H_
#define _LIBCAMERA_GL_RENDER_NODE_H_

#include <map>
#include <vector>

#include <qopengl.h>
#include <qsgrendernode.h>

#include <QQuickItem>

class QOpenGLShaderProgram;
class QOpenGLBuffer;

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "camera_buffer.hpp"

class LibcameraGLRenderNode : public QSGRenderNode {
public:
    explicit LibcameraGLRenderNode(bool forceRotate): m_rotate(forceRotate) {}

    ~LibcameraGLRenderNode() {
        releaseResources();
    }

    void render(const RenderState *state) override;
    void releaseResources() override;
    
    StateFlags changedStates() const override {
        return DepthState | StencilState | ScissorState | ColorState | BlendState | CullState | ViewportState;
    }
    
    RenderingFlags flags() const override {
        return BoundedRectRendering | DepthAwareRendering;
    }
    
    QRectF rect() const override {
        return QRect(0, 0, m_width, m_height);
    }

    void sync(QQuickItem *item, QRectF contentRect, uint64_t generation) {
        m_width = item->width();
        m_height = item->height();
        m_contentRect = contentRect;

        if (generation != m_buffer_generation) {
            for (const auto &kv : m_buffers) {
                if (kv.second.texture != 0) {
                    m_stale_textures.push_back(kv.second.texture);
                }
            }
            m_buffers.clear();
            m_buffer = nullptr;
            m_buffer_generation = generation;
        }

        //qDebug() << "width:" << m_width << ", height:" << m_height;
    }

    void newBuffer(const CameraBuffer &buffer);

private:
    void init();

    std::map<int, CameraBuffer> m_buffers;
    std::vector<GLuint> m_stale_textures;
    uint64_t m_buffer_generation = 0;
    CameraBuffer *m_buffer = nullptr;

    int m_width = 0;
    int m_height = 0;

    QRectF m_contentRect;

    QOpenGLShaderProgram *m_program = nullptr;
    QOpenGLBuffer *m_vbo = nullptr;

    int m_matrixUniform;
    int m_opacityUniform;
    int m_samplerUniform;

    bool m_rotate = false;

    PFNEGLCREATEIMAGEKHRPROC m_eglCreateImageKHR = nullptr;
    PFNEGLDESTROYIMAGEKHRPROC m_eglDestroyImageKHR = nullptr;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC m_glEGLImageTargetTexture2DOES = nullptr;

};
#endif
