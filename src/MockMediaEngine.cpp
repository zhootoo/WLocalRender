#include "MockMediaEngine.h"
#include <QElapsedTimer>
#include <algorithm>
#include <cmath>

MockMediaEngine::MockMediaEngine(std::shared_ptr<FrameMailbox> mailbox)
    : mailbox(std::move(mailbox)) {}

MockMediaEngine::~MockMediaEngine()
{
    requestInterruption();
    wait(); // 先停生产者，再销毁信箱和 GUI 接收者；不使用 terminate()。
}

void MockMediaEngine::run()
{
    quint64 sequence = 0;
    while (!isInterruptionRequested()) {
        QElapsedTimer timer;
        timer.start();
        if (!paused.load()) {
            const bool alternate = alternateSize.load();
            auto frame = makeFrame(alternate ? 642 : 640, alternate ? 480 : 360, ++sequence);
            if (mailbox->publish(std::move(frame)))
                emit frameAvailable();
        }
        // 简单约 30 fps，暂停时也休眠；退出最多等待一帧周期。
        msleep(static_cast<unsigned long>(std::max<qint64>(1, 33 - timer.elapsed())));
    }
}

VideoFramePtr MockMediaEngine::makeFrame(int width, int height, quint64 sequence)
{
    auto frame = std::make_shared<VideoFrame>();
    frame->width = width;
    frame->height = height;
    frame->sequence = sequence;
    // 故意将每行补齐到 32 字节，642 宽模式可直观看出 stride != width。
    for (int p = 0; p < 3; ++p) {
        const int w = p == 0 ? width : width / 2;
        const int h = p == 0 ? height : height / 2;
        frame->stride[p] = (w + 31) / 32 * 32;
        frame->plane[p] = QByteArray(frame->stride[p] * h, char(0));
    }
    // 白、黄、青、绿、品红、红、蓝、黑：BT.601 limited range 的测试值。
    static constexpr int bars[8][3] = {
        {235,128,128}, {210,16,146}, {170,166,16}, {145,54,34},
        {106,202,222}, {81,90,240}, {41,240,110}, {16,128,128}
    };
    const int cx = int(width * (0.5 + 0.36 * std::sin(sequence * 0.045)));
    const int cy = height * 3 / 4;
    const int radius = height / 12;
    for (int p = 0; p < 3; ++p) {
        const int scale = p == 0 ? 1 : 2;
        const int w = width / scale, h = height / scale;
        auto* data = reinterpret_cast<unsigned char*>(frame->plane[p].data());
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const int px = x * scale, py = y * scale;
                int value = bars[std::min(7, px * 8 / width)][p];
                // 下半屏的移动白球 + 顶部扫描线，便于观察动画、镜像和上下方向。
                if ((px-cx)*(px-cx) + (py-cy)*(py-cy) < radius*radius)
                    value = p == 0 ? 235 : 128;
                if (py < height / 32 && px < int(sequence * 7 % width))
                    value = p == 0 ? 81 : (p == 1 ? 90 : 240);
                data[y * frame->stride[p] + x] = static_cast<unsigned char>(value);
            }
        }
    }
    return frame;
}
