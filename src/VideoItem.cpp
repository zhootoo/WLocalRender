#include "VideoItem.h"
#include "VideoRenderer.h"

VideoItem::VideoItem(QQuickItem* parent)
    : QQuickFramebufferObject(parent), m_mailbox(std::make_shared<FrameMailbox>()),
      m_engine(std::make_unique<MockMediaEngine>(m_mailbox))
{
    // FBO 纹理与 Qt Quick 的上下方向不同；视频行方向由 shader 的 UV 单独定义。
    setMirrorVertically(true);
    connect(m_engine.get(), &MockMediaEngine::frameAvailable, this, [this] {
        // QueuedConnection 确保 update() 在 GUI 线程运行。
        auto frame = m_mailbox->takeLatest();
        if (frame && frame->isValid()) {
            m_frame = std::move(frame);
            emit frameInfoChanged();
            update(); // 调度 synchronize + render，并非立即画图。
        }
    }, Qt::QueuedConnection);
    m_engine->start();
}

VideoItem::~VideoItem() { m_engine.reset(); }

QQuickFramebufferObject::Renderer* VideoItem::createRenderer() const
{
    return new VideoRenderer;
}

QString VideoItem::frameInfo() const
{
    if (!m_frame) return QStringLiteral("Waiting for I420 frame...");
    return QStringLiteral("I420 / BT.601 limited  |  %1 x %2  |  stride %3 / %4 / %5  |  received #%6")
        .arg(m_frame->width).arg(m_frame->height).arg(m_frame->stride[0])
        .arg(m_frame->stride[1]).arg(m_frame->stride[2]).arg(m_frame->sequence);
}

void VideoItem::setRunning(bool value)
{
    if (m_running == value) return;
    m_running = value;
    m_engine->setPaused(!value);
    emit runningChanged();
}
void VideoItem::setMirrored(bool value)
{
    if (m_mirrored == value) return;
    m_mirrored = value;
    emit mirroredChanged();
    update();
}
void VideoItem::setAlternateSize(bool value)
{
    if (m_alternateSize == value) return;
    m_alternateSize = value;
    m_engine->setAlternateSize(value);
    emit alternateSizeChanged();
}
