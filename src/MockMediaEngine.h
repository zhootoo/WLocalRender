#pragma once
#include "VideoFrame.h"
#include <QThread>
#include <atomic>

// run() 模拟解码回调线程；这里没有窗口、QML 或 OpenGL 调用。
class MockMediaEngine final : public QThread {
    Q_OBJECT
public:
    explicit MockMediaEngine(std::shared_ptr<FrameMailbox> mailbox);
    ~MockMediaEngine() override;
    void setPaused(bool value) { paused.store(value); }
    void setAlternateSize(bool value) { alternateSize.store(value); }
signals:
    void frameAvailable();
protected:
    void run() override;
private:
    static VideoFramePtr makeFrame(int width, int height, quint64 sequence);
    std::shared_ptr<FrameMailbox> mailbox;
    std::atomic_bool paused{false}, alternateSize{false};
};
