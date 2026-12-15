# GlPlotWidget

## 1. 类概述

**单活动层版 · 库内部类**　模块 `widgets`，内部头文件 [GlPlotWidget.h](../../src/widgets/GlPlotWidget.h)，实现 [GlPlotWidget.cpp](../../src/widgets/GlPlotWidget.cpp)。继承 `QOpenGLWidget`，由 [QChartAbstractWidget](QChartAbstractWidget.md) 专用，不提供第三方构造或继承入口。类声明为 `final`。

GlPlotWidget 是与绘图区对齐的 OpenGL 子控件。它提供绘制设备、准备视口和清屏，渲染器解释 Scene 并提交几何。Layer 收集网格和系列，父 Widget 选择活动层并协调布局。

## 2. 基本使用

用户通过父控件选择后端，无需创建或保存宿主。

```cpp
#include "QChartAbstractWidget.h"

void useOpenGL(QChartAbstractWidget& chart, bool enabled)
{
    using Backend = QChartAbstractWidget::RenderBackend;
    chart.setRenderBackend(enabled ? Backend::OpenGL : Backend::QPainter);
}
```

在有合适 GL 环境的窗口中启用 OpenGL。切回 QPainter 时旧宿主会被释放，再次启用可能创建不同对象。不要跨切换缓存其地址。

## 3. 公共接口 · 用户

本类没有面向应用的公共成员。通过 `renderBackend()` 查看用户选择，通过 `plotArea()` 取得图表逻辑坐标中的可绘制区域。后端选择不代表上下文初始化成功。修改标题、网格或系列时使用各自的操作入口，无需单独刷新子控件。

## 4. 扩展接口 · 开发者

本类不开放可写状态或覆写点。`initializeGL()`、`resizeGL()`、`paintGL()` 虽为 protected，调用方是 Qt。图表开发者通过父类的 `scheduleRepaint()` 请求更新，通过具体 Widget 的输入钩子处理鼠标。宿主设置 `WA_TransparentForMouseEvents`，这个属性只影响鼠标投递，与颜色缓冲的透明度无关。

父控件的 `drawExternalContent()` 适合绘图区外的标题和外部装饰。它没有覆盖 GL 子控件的保证。需要跟随数据点移动的标签应随场景提交，不要用父控件在同一像素位置补画一次。

## 5. 内部实现 · 库作者

### 私有状态与资源

| 成员 | 有效期与用途 |
|---|---|
| `QChartAbstractWidget* const m_owner` | 构造时记录非空父控件，借用至宿主退出。只在有效绘制回调中访问父控件帧入口 |
| `bool m_ready = false` | `initializeGL()` 后允许进入绘制。每次使用仍要取得当前上下文支持的函数表 |

父控件持有宿主，布局只借用它。渲染器和活动层不归宿主管理。父控件授予友元权限以便进入统一的 `runFrame()`，无需将帧入口公开。

### 构造与 Qt 回调

| 签名 | 调用时机和责任 |
|---|---|
| `explicit GlPlotWidget(QChartAbstractWidget* owner)` | 选用 GL 后端时由库调用。以 owner 为 parent，设置 `QChartGL::surfaceFormat()`，初始隐藏，安装到布局后显示 |
| `void initializeGL() override` | 上下文初始化时标记就绪。不要把当前图层或投影地址缓存到宿主 |
| `void resizeGL(int w, int h) override` | 接收尺寸变化。绘图时重新读取实时尺寸与设备像素比，避免只在 resize 时更新视口 |
| `void paintGL() override` | 无就绪状态或缺少所需 GL 函数表时提前返回，否则准备目标并调用 `m_owner->runFrame(this, true)`。不自行收集第二次 Scene |
| `~GlPlotWidget() override`（隐式） | 宿主销毁时由基类释放设备相关资源。父控件须提前解除布局借用并清理需要当前上下文的后端资源 |

## 6. 核心运行机制

### 6.1 一帧由谁绘制

| 工作 | QPainter 路径 | OpenGL 路径 |
|---|---|---|
| 窗口背景与外围内容 | 父 Widget | 父 Widget |
| 绘图区底色 | 父控件背景 | 宿主清理颜色缓冲，写入不透明底色 |
| 场景网格和外部系列 | CPU 渲染器绘入父设备 | GL 渲染器在宿主上下文中提交几何 |
| 场景标签 | QPainter 绘入父设备 | QPainter 绘入透明图像，再在宿主内合成 |

宿主进入 `paintGL()` 后取得 OpenGL 4.3 Core 函数表，按设备像素设定 viewport，清颜色和深度缓冲，传递本帧 DPR，再进入父控件的 GL 帧路径。无可绘制层时仍需清除旧画面。使用透明标签图像可以保留下面的几何，绘图区底色则必须独立处理。

**首帧与尺寸变化。** Qt 可能先调用子控件的 `paintGL()`。父控件的 `runFrame()` 先消费待办布局并适配相机，再读取参数、收集场景。布局提交给宿主后，其实际几何和帧缓冲仍可能稍晚更新。截图验收要等宿主几何匹配 `plotArea().toRect()` 且已完成该尺寸的帧合成。取数完成不能证明图像已经可读。

### 6.2 三套坐标的换算

假设 `plotArea = QRectF(80, 20, 700, 500)`，DPR 为 1.5。

| 使用者 | 单位和原点 | 示例 |
|---|---|---|
| Camera、外围标记与鼠标 | 父 Widget 左上角，逻辑像素 | 标签落点 (180, 120) |
| 宿主标签画笔 | 子控件左上角，逻辑像素 | 减去 (80, 20) 后得到 (100, 100) |
| GL viewport | 帧缓冲设备像素 | 宿主尺寸为 700 × 500 时，视口为 1050 × 750 |

`renderLayersGL()` 建立带 DPR 的透明标签图像。渲染器在画笔上执行 `translate(-plotArea.topLeft())`，使投影、裁剪继续使用父坐标。最后以 SourceOver 合成到宿主原点。只平移一次，已经设置 DPR 的画笔不再手工放大逻辑坐标。

- 标签整体偏移一个边距时，查父坐标到宿主坐标的平移和裁剪。
- 画面只占窗口一角时，查实际宿主尺寸、DPR 与 viewport。
- 背景透出或残留旧画面时，先查清屏颜色的 alpha 和清屏时机，再查标签图像是否确实初始化为透明。
- 文字消失时，分别检查锚点可见性、透明图像上的文字和最终合成。不要仅凭最终像素认定字体绘制失败。

### 6.3 切换与销毁

启用时先创建渲染器和宿主，安装布局引用后显示。父控件和宿主分别请求更新。停用时先撤销布局项和事件过滤器，在有效上下文中清理 GL 批次，再释放宿主和后端引用。父控件整体退出时同样必须在成员销毁前清理资源，不能依赖子对象销毁顺序。

## 7. 相关类与参考文档

[布局和宿主几何](../layouts/QChartLayout.md) · [父控件帧调度](QChartAbstractWidget.md) · [标签合成实现](../../src/renderers/QOpenGLChartRenderer.cpp) · [首帧采集示例](../../prototype/grid.cpp) · [S1 GL 用例](../../Test/unit/tests/lifecycle/test_gl_host_lifecycle.cpp)

## 8. 待讨论的问题

**文字合成。** 当前透明 QImage 便于独立检查文字和坐标。直接在宿主混合绘制可减少中间图像开销，但必须验证 GL 状态、裁剪、不同 DPR 与文字可见性，再决定是否更换路径。

**绘图区底色。** 当前以不透明白色清屏，可避免父背景透出。若跟随父控件主题，需要规定带透明度的颜色如何合成，并检查空层与切换后端时的底色一致性。
