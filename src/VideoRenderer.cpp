#include "VideoRenderer.h"
#include "VideoItem.h"
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QDebug>

void VideoRenderer::synchronize(QQuickFramebufferObject* item)
{
    // Qt 在这里阻塞 GUI 线程，因此不需要对 Item 再加锁。
    // 其他阶段禁止读取 Item；shared_ptr 保证 render() 使用期间帧内存有效。
    const auto* video = static_cast<VideoItem*>(item);
    if (video->m_frame != m_frame) {
        m_frame = video->m_frame;
        m_dirty = true;
    }
    m_mirrored = video->m_mirrored;
}

QOpenGLFramebufferObject* VideoRenderer::createFramebufferObject(const QSize& size)
{
    // Qt 根据 Item 大小和 DPR 提供物理像素尺寸，并负责 FBO 生命周期。
    return new QOpenGLFramebufferObject(size);
}

void VideoRenderer::initialize()
{
    if (!initializeOpenGLFunctions())
        qFatal("OpenGL 3.3 Core is required.");
    const char* vertex = R"GLSL(#version 330 core
        layout(location = 0) in vec2 position;
        layout(location = 1) in vec2 texCoord;
        uniform vec2 fitScale;
        uniform bool mirrored;
        out vec2 uv;
        void main() {
            gl_Position = vec4(position * fitScale, 0.0, 1.0);
            uv = vec2(mirrored ? 1.0 - texCoord.x : texCoord.x, texCoord.y);
        }
    )GLSL";
    const char* fragment = R"GLSL(#version 330 core
        in vec2 uv;
        uniform sampler2D planeY;
        uniform sampler2D planeU;
        uniform sampler2D planeV;
        out vec4 color;
        void main() {
            // 每个 GL_R8 纹理采样得到 [0,1]。BT.601 limited -> RGB。
            float y = 1.16438356 * (texture(planeY, uv).r - 16.0 / 255.0);
            float u = texture(planeU, uv).r - 128.0 / 255.0;
            float v = texture(planeV, uv).r - 128.0 / 255.0;
            color = vec4(clamp(vec3(y + 1.59602678 * v,
                                    y - 0.39176229 * u - 0.81296765 * v,
                                    y + 2.01723214 * u), 0.0, 1.0), 1.0);
        }
    )GLSL";
    if (!m_program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertex)
        || !m_program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragment)
        || !m_program.link())
        qFatal("Shader compilation/link failed: %s", qPrintable(m_program.log()));

    // 两个三角形组成矩形。源帧第一行是顶部，所以顶部顶点的 v=0。
    const float vertices[] = {
        -1,-1, 0,1,   1,-1, 1,1,   -1,1, 0,0,
        -1, 1, 0,0,   1,-1, 1,1,    1,1, 1,0
    };
    glGenVertexArrays(1, &m_vao);
    glBindVertexArray(m_vao);
    glGenBuffers(1, &m_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    for (GLuint i = 0; i < 2; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                              reinterpret_cast<const void*>(i * 2 * sizeof(float)));
    }
    glBindVertexArray(0);
    glGenTextures(3, m_textures);
    for (GLuint texture : m_textures) {
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    qInfo() << "OpenGL renderer:" << reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    m_initialized = true;
}

void VideoRenderer::uploadFrame()
{
    const QSize size(m_frame->width, m_frame->height);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    for (int p = 0; p < 3; ++p) {
        const int w = p == 0 ? size.width() : size.width() / 2;
        const int h = p == 0 ? size.height() : size.height() / 2;
        glActiveTexture(GL_TEXTURE0 + p);
        glBindTexture(GL_TEXTURE_2D, m_textures[p]);
        if (m_textureSize != size)
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
        // ROW_LENGTH 的单位是像素；R8 每像素恰好 1 字节，因此等于字节 stride。
        glPixelStorei(GL_UNPACK_ROW_LENGTH, m_frame->stride[p]);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED, GL_UNSIGNED_BYTE,
                        m_frame->plane[p].constData());
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    m_textureSize = size;
    m_dirty = false;
}

void VideoRenderer::render()
{
    if (!m_initialized) initialize();
    // Qt 已绑定目标 FBO。不能绑定 0，那会绕过 Qt Quick 的合成。
    const QSize target = framebufferObject()->size();
    glViewport(0, 0, target.width(), target.height());
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.025f, 0.035f, 0.055f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (m_frame) {
        if (m_dirty) uploadFrame();
        float sx = 1.0f, sy = 1.0f;
        const float videoAspect = float(m_frame->width) / m_frame->height;
        const float targetAspect = float(target.width()) / target.height();
        if (targetAspect > videoAspect) sx = videoAspect / targetAspect;
        else sy = targetAspect / videoAspect;
        m_program.bind();
        m_program.setUniformValue("fitScale", QVector2D(sx, sy));
        m_program.setUniformValue("mirrored", m_mirrored);
        m_program.setUniformValue("planeY", 0);
        m_program.setUniformValue("planeU", 1);
        m_program.setUniformValue("planeV", 2);
        for (int p = 0; p < 3; ++p) {
            glActiveTexture(GL_TEXTURE0 + p);
            glBindTexture(GL_TEXTURE_2D, m_textures[p]);
            glBindSampler(p, 0);
        }
        glBindVertexArray(m_vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        m_program.release();
    }
    // 与 Qt Quick 共享 context，必须整理 GL 状态；无需 glFinish 或主动 swap。
    QQuickOpenGLUtils::resetOpenGLState();
    // 不调用 Renderer::update()，只有新帧/界面变化才重画。
}

VideoRenderer::~VideoRenderer()
{
    // QQuickFramebufferObject 在渲染线程、context 有效时销毁 Renderer。
    if (m_initialized) {
        glDeleteTextures(3, m_textures);
        glDeleteBuffers(1, &m_vbo);
        glDeleteVertexArrays(1, &m_vao);
    }
}
