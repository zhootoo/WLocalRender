#include "SmokeTest.h"
#include "../src/VideoItem.h"
#include <QGuiApplication>
#include <QQuickWindow>
#include <QTimer>
#include <QImage>
#include <QElapsedTimer>
#include <functional>

// 首次驱动/着色器初始化耗时不固定，按实际条件等待，超时则以错误码退出。
static void waitUntil(QGuiApplication& app, std::function<bool()> ready,
                      std::function<void()> next, int errorCode)
{
    auto* timer = new QTimer(&app);
    auto elapsed = std::make_shared<QElapsedTimer>();
    elapsed->start();
    QObject::connect(timer, &QTimer::timeout, &app,
                     [&, timer, elapsed, ready, next, errorCode] {
        if (ready()) {
            timer->stop();
            timer->deleteLater();
            next();
        } else if (elapsed->elapsed() > 10000) {
            qCritical() << "Smoke test timed out at stage" << errorCode;
            timer->stop();
            app.exit(errorCode);
        }
    });
    timer->start(100);
}

void runSmokeTest(QGuiApplication& app, QQuickWindow* window)
{
        auto* video = window->findChild<VideoItem*>("video");
        auto check = [window, video](bool mirrored) {
            const QImage image = window->grabWindow();
            if (image.isNull()) return false;
            const qreal dpr = image.devicePixelRatio();
            const qreal aspect = video->alternateSize() ? 642.0 / 480.0 : 640.0 / 360.0;
            const qreal w = qMin(video->width(), video->height() * aspect);
            const qreal h = w / aspect;
            const QPointF origin = video->mapToScene(QPointF((video->width()-w)/2,
                                                            (video->height()-h)/2));
            const QColor expected[] = {Qt::white, Qt::yellow, Qt::cyan, Qt::green,
                                       Qt::magenta, Qt::red, Qt::blue, Qt::black};
            for (int i = 0; i < 8; ++i) {
                const QPointF point = origin + QPointF(w*(i+0.5)/8, h/4);
                const QColor pixel = image.pixelColor(qRound(point.x()*dpr), qRound(point.y()*dpr));
                const QColor wanted = expected[mirrored ? 7-i : i];
                if (qAbs(pixel.red()-wanted.red()) > 8 || qAbs(pixel.green()-wanted.green()) > 8
                    || qAbs(pixel.blue()-wanted.blue()) > 8) {
                    return false;
                }
            }
            return image.save(QCoreApplication::applicationDirPath() + "/smoke-test.png");
        };
        waitUntil(app, [video, check] {
            return video->frameInfo().contains("640 x 360") && check(false);
        }, [&, window, video, check] {
            video->setAlternateSize(true);
            video->setMirrored(true);
            window->resize(900, 700);
            waitUntil(app, [video, check] {
                return video->frameInfo().contains("642 x 480") && check(true);
            }, [&, video, check] {
                video->setRunning(false);
                // 允许已经在途的一帧抵达后再验证暂停。
                QTimer::singleShot(150, &app, [&, video, check] {
                    const QString info = video->frameInfo();
                    QTimer::singleShot(200, &app, [&, video, check, info] {
                        if (video->frameInfo() != info || !check(true)) { app.exit(4); return; }
                        qInfo() << "SMOKE TEST PASS: color bars, padded stride, mirror, resize, pause";
                        app.exit(0);
                    });
                });
            }, 3);
        }, 2);
}
