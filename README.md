# WLocalRender

这个仓库用于项目复盘和学习记录，归档一个本地验证过的 RenderDemo 示例，回顾「视频帧怎样从媒体线程走到 Qt Quick 画面」。它不是生产代码，也不打算作为组件发布。

示例基于 Qt 6.5+、桌面 OpenGL 3.3 Core、C++17 和 CMake，不需要摄像头、视频文件、Qt Multimedia 或网络。本机验证环境是 Qt 6.8.3 和 MinGW 13.1。离线图解文档 `docs/RenderDemo-Guide.html` 只保留在本地，没有提交。

## 运行

在本目录的 PowerShell 里执行：

```powershell
.\run.ps1                  # 编译并打开窗口
.\run.ps1 -Mode build      # 仅编译
.\run.ps1 -Mode smoke      # 打开窗口做像素回读检查，然后退出
```

脚本默认使用本机的 Qt 路径，换机器时可以通过 `-QtRoot` 和 `-ToolsRoot` 指定。也可以用 Qt Creator 打开 `CMakeLists.txt`，选择桌面 Qt 6 MinGW kit。运行需要显卡驱动支持 OpenGL 3.3，程序启动时会打印实际使用的 `GL_RENDERER`。

窗口里有八色彩条、下半屏移动的白球和顶部红色扫描条。可以暂停、水平镜像和切换源分辨率。底部的 `received #` 是 GUI 收到的帧编号，不是已显示帧数。暂停后停在最后一帧，分辨率切换要等恢复播放后才生效。

## 三个线程

```text
模拟媒体线程                    GUI 线程                    渲染线程
MockMediaEngine::run()
  生成 I420 帧
  mailbox.publish() ──通知──>  takeLatest()
                               update() ────────────>  synchronize(item)
                                                       复制当前帧和镜像属性
                                                       render()
                                                         Y/U/V 上传为纹理
                                                         着色器转 RGB 写入 FBO
                                                         Qt Quick 合成到窗口
```

媒体线程只负责生产帧，线程里没有 QML、窗口或 GL 调用。帧发布之后不再修改，示例里每帧重新分配，方便看清生命周期。

GUI 线程只更新 Item 状态，通知用 `Qt::QueuedConnection` 投递，收到后调用 `update()`。注意 `update()` 只是请求重绘，不是直接调用 `render()`。信箱只保留最新一帧，GUI 忙的时候旧帧会被覆盖，通知不会越积越多。

渲染线程独占 GPU 资源。`synchronize()` 是 Item 和 Renderer 交换状态的唯一时机，此时 GUI 线程会被 Qt 阻塞。`render()` 只用自己手里的快照，不保存也不访问 Item 指针。

信箱里的互斥锁解决的是媒体线程到 GUI 线程的并发，`synchronize()` 解决的是 GUI 状态到 Renderer 状态的同步，两者不是一回事。`shared_ptr` 只管生命周期，不会让像素数据自动变成线程安全。

## 渲染过程

I420 的 Y 平面是 `W × H`，U/V 各是 `W/2 × H/2`。示例只接受偶数宽高、8 bit、BT.601 limited range，Y/U/V 顺序固定。

`uploadFrame()` 把三个平面分别传到三个 `GL_R8` 纹理。分辨率改变时用 `glTexImage2D()` 重新分配，普通的新帧只用 `glTexSubImage2D()` 更新内容。没有新帧时也能重绘，比如暂停时拖动窗口或打开镜像。

stride 是一行实际占用的字节数，可能比图像宽度大。642 宽的模式下 Y 的 stride 是 672，U/V 是 352。上传时设置 `GL_UNPACK_ALIGNMENT=1` 和 `GL_UNPACK_ROW_LENGTH=stride`，让 GL 自己跳过每行末尾的填充。

顶点缓冲只有 6 个顶点，组成两个三角形。顶点着色器负责把矩形等比缩放进 FBO，剩余区域显示清屏色，镜像通过 `u = 1-u` 实现。

片元着色器采样 Y/U/V 后按 BT.601 limited range 转成 RGB：

```text
y = 1.16438356 × (Y - 16/255)
u = U - 128/255
v = V - 128/255
R = y + 1.59602678 × v
G = y - 0.39176229 × u - 0.81296765 × v
B = y + 2.01723214 × u
```

CPU 只负责准备和传递数据，采样、颜色转换、缩放和光栅化都在 GPU 上做。帧仍然要先传到 GPU，所以这不是零拷贝方案。

## FBO 和 Qt Quick

FBO 是离屏渲染目标，本身不会显示出来。`createFramebufferObject()` 返回 FBO，尺寸和生命周期由 Qt 管理。`render()` 进入时 Qt 已经绑定好它，`glDrawArrays()` 把颜色写进它的颜色纹理，Qt Quick 再把这张纹理当作一个 Item 合成到窗口。

所以不要在 `render()` 里绑定 framebuffer 0、调用 swapBuffers 或 glFinish，也不需要写循环一直调用 `Renderer::update()`。所有 GL 创建、上传、绘制和删除都在渲染线程里做，返回前调用 `QQuickOpenGLUtils::resetOpenGLState()` 恢复 Qt 的状态。

源帧第一行存在顶部，所以顶点上方对应 `v=0`。`setMirrorVertically(true)` 处理的是 FBO 纹理在 Qt Quick 里的上下方向，这是另一件事，不要和源数据方向搞混。白球在下半屏、扫描条在顶部，可以用来判断画面有没有翻。

Windows 上 Qt 6 默认可能选择 D3D11，所以 `main.cpp` 在创建窗口前调用了 `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)`。示例只支持桌面 OpenGL 3.3，没有做 GLES、D3D、Metal 或 Vulkan。

## 建议阅读顺序

1. `src/VideoFrame.h`：平面、stride、只读共享所有权和单槽信箱。
2. `src/MockMediaEngine.cpp`：独立线程生产动态 I420 数据。
3. `src/VideoItem.cpp`：queued 通知和 `update()`。
4. `src/VideoRenderer.cpp`：先看 synchronize 和 render，再看 uploadFrame，最后看着色器。
5. `qml/Main.qml`、`src/main.cpp`：QML 注册、OpenGL 后端选择和界面交互。

以后如果要接真实媒体引擎，在回调里按平面和 stride 把内存复制进 `VideoFrame`，或者持有引擎那边能延长生命周期的帧引用，再发布到同一个信箱并触发通知。不要直接把回调结束就失效的裸指针交给 Renderer。NV12、硬件解码纹理、BT.709 和 full range 都需要另外适配，这个示例没有实现。

## 验证

`-Mode smoke` 会打开真实的 Qt Quick 窗口并回读图像，检查八个色条的颜色，然后切到带 padding 的 642×480 模式，再测镜像、调整窗口大小和暂停。暂停后会检查帧编号不再变化且画面仍能重绘。失败时返回非零退出码，成功会输出 `SMOKE TEST PASS`，截图保存在 `build/smoke-test.png`。这个检查需要能显示窗口的桌面和 OpenGL 驱动，不是无界面单元测试。

验证代码单独放在 `tests/SmokeTest.cpp`，不影响主渲染链路的阅读。

Qt 文档参考：[QQuickFramebufferObject](https://doc.qt.io/qt-6/qquickframebufferobject.html)、[Renderer 的 synchronize/render 约定](https://doc.qt.io/qt-6/qquickframebufferobject-renderer.html)。
