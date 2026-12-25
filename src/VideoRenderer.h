#pragma once
#include "VideoFrame.h"
#include <QQuickFramebufferObject>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QSize>

// 全部 GPU 资源仅由渲染线程创建、使用、释放。
class VideoRenderer final : public QQuickFramebufferObject::Renderer,
                            protected QOpenGLFunctions_3_3_Core {
public:
    ~VideoRenderer() override;
    void synchronize(QQuickFramebufferObject* item) override;
    void render() override;
    QOpenGLFramebufferObject* createFramebufferObject(const QSize& size) override;
private:
    void initialize();
    void uploadFrame();
    VideoFramePtr m_frame;
    bool m_mirrored = false, m_dirty = false, m_initialized = false;
    GLuint m_textures[3] = {}, m_vao = 0, m_vbo = 0;
    QSize m_textureSize;
    QOpenGLShaderProgram m_program;
};
