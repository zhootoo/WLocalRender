#pragma once
#include <QByteArray>
#include <QMutex>
#include <QMutexLocker>
#include <memory>
#include <utility>

// 固定格式：I420、BT.601 limited range、偶数宽高、从上到下存储。
// 每个平面拥有自己的内存；发布后不可修改，避免媒体引擎复用内存造成撕裂。
struct VideoFrame {
    int width = 0, height = 0;
    int stride[3] = {};
    QByteArray plane[3];
    quint64 sequence = 0;

    bool isValid() const {
        if (width <= 0 || height <= 0 || width % 2 || height % 2)
            return false;
        for (int i = 0; i < 3; ++i) {
            const int w = i == 0 ? width : width / 2;
            const int h = i == 0 ? height : height / 2;
            if (stride[i] < w || plane[i].size() < qint64(stride[i]) * h)
                return false;
        }
        return true;
    }
};
using VideoFramePtr = std::shared_ptr<const VideoFrame>;

// 单槽信箱：只保留最新帧，慢消费者丢弃旧帧，不累积延迟或排队的通知。
class FrameMailbox {
public:
    bool publish(VideoFramePtr frame) {
        QMutexLocker lock(&mutex);
        latest = std::move(frame);
        return !std::exchange(notificationPending, true);
    }
    VideoFramePtr takeLatest() {
        QMutexLocker lock(&mutex);
        notificationPending = false;
        return std::exchange(latest, {});
    }
private:
    QMutex mutex;
    VideoFramePtr latest;
    bool notificationPending = false;
};
