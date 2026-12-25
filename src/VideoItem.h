#pragma once
#include "MockMediaEngine.h"
#include <QQuickFramebufferObject>

class VideoRenderer;

// GUI 线程对象：承接帧通知，保存界面属性，请求 Qt Quick 更新。
class VideoItem : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY mirroredChanged)
    Q_PROPERTY(bool alternateSize READ alternateSize WRITE setAlternateSize NOTIFY alternateSizeChanged)
    Q_PROPERTY(QString frameInfo READ frameInfo NOTIFY frameInfoChanged)
public:
    explicit VideoItem(QQuickItem* parent = nullptr);
    ~VideoItem() override;
    Renderer* createRenderer() const override;
    bool running() const { return m_running; }
    bool mirrored() const { return m_mirrored; }
    bool alternateSize() const { return m_alternateSize; }
    QString frameInfo() const;
    void setRunning(bool value);
    void setMirrored(bool value);
    void setAlternateSize(bool value);
signals:
    void runningChanged();
    void mirroredChanged();
    void alternateSizeChanged();
    void frameInfoChanged();
private:
    friend class VideoRenderer; // 仅 synchronize() 可以跨 Item/Renderer 访问状态。
    std::shared_ptr<FrameMailbox> m_mailbox;
    std::unique_ptr<MockMediaEngine> m_engine;
    VideoFramePtr m_frame;
    bool m_running = true, m_mirrored = false, m_alternateSize = false;
};
