# QChartAbstractWidget

## 1. 类概述

**目标参考 · 单活动层**　模块 `widgets`，头文件 [QChartAbstractWidget.h](../../include/widgets/QChartAbstractWidget.h)。继承 `QWidget`。抽象类，供应用通过指针或引用统一操作二维、三维图表。直接派生限于库内的 [QChartWidget](QChartWidget.md) 和 [QChartWidget3D](QChartWidget3D.md)。尚未落地的布局接口见第 9 节。

Widget 选择当前展示的层，协调布局、输入和绘制设备。Layer 组织系列并持有相机。要切换数据组合，使用 `setLayer()`。要改变拖动行为，继承对应维度的 Widget。要调整留白，配置 [QChartLayout](../layouts/QChartLayout.md)。

## 2. 基本使用

下面的预览函数适用于两种图表。调用者先按具体类的示例创建图层。退出预览时可以重新挂接原层，无需重建系列。

```cpp
#include "QChartAbstractWidget.h"

void preview(QChartAbstractWidget& chart, QChartAbstractLayer* candidate)
{
    chart.setInteractionEnabled(false);
    chart.setLayer(candidate);
    if (chart.layer() != candidate)
        chart.setInteractionEnabled(true);
}
```

传入有效的非空候选层。层及其每根必要轴都要直接以该 Widget 为 parent。Widget 可以拥有多个候选层，每次只有一个参与绘制。`unsetLayer()` 只解除选择。长期反复创建候选层时，应用应销毁确定不再使用的层，或让 Widget 在退出时统一回收子对象。

## 3. 公共接口 · 用户

### 3.1 状态与查询

`enum class RenderBackend { QPainter, OpenGL }` 选择绘制路径，默认 `QPainter`。维度终身固定，交互默认开启。所有对象指针均为借用，换层、换投影或对象销毁后重新查询。

| public 签名 | 使用场景与返回值 |
|---|---|
| `ChartDimension dimension() const` | 工具栏根据 `D2` 或 `D3` 显示对应操作，不必检查具体类名 |
| `QChartAbstractLayer* layer() const` | 属性面板取得当前选择。没有活动层时为空。必要轴丢失时仍可取得原层以便检查 |
| `QList<QChartAxis*> axes() const` | 按绑定顺序枚举活动轴。无层或缺轴时返回空列表，避免编辑半组轴 |
| `virtual const QChartAbstractProjection* projection() const = 0` | 通用面板读取当前映射。只读指针不可跨投影替换保存 |
| `RenderBackend renderBackend() const` | 回显所选后端，不用于探测 GL 上下文是否就绪 |
| `bool isInteractionEnabled() const` | 查询用户开关。实际分发还要求挂接有效 |
| `QChartLayout* chartLayout() const`（目标） | 获取随 Widget 存续的布局，配置基础边距。不要删除或替换它 |
| `QRectF plotArea() const` | 获取最近一次生效的绘图区，单位为父图表的逻辑像素。首轮布局前可能为空，修改边距后需等待布局生效 |

### 3.2 操作与通知

| public 签名 | 何时使用及效果 |
|---|---|
| `~QChartAbstractWidget() override` | 通过基类指针销毁图表时，先停用回调和后端，再由对象树回收剩余子对象 |
| `void setLayer(QChartAbstractLayer* layer)` | 选择合法候选层，从目标轴范围重新初始化视窗。有效同层重复调用不重置视窗。空指针、维度或分支不符、归属错误、缺轴或无效初始窗口均拒绝并保留原有效关系。通过 `layer()` 检查结果 |
| `void unsetLayer()` | 退出预览并安排空白帧。保留层、轴、相机与系列，重复解绑无副作用 |
| `void setRenderBackend(RenderBackend backend)` | 切换 CPU 与 GL 路径，保留图层和有效的数值数据。相同后端不重复创建资源 |
| `void setInteractionEnabled(bool on)` | 静态展示时关闭内置输入。关闭时应终止当前手势。仍可通过代码设置窗口 |
| 信号 `void plotAreaChanged(const QRectF& newPlotArea)` | 外部标尺跟随实际矩形变化。信号不保证相机已适配或本帧已画完 |
| 信号 `void projectionChanged(const QChartAbstractProjection* newProjection)` | 映射替换后刷新选择器。延迟处理时重新查询当前投影，避免使用过期参数 |

以上操作在 GUI 线程执行。收集或绘制回调内不要换层、解绑、切换后端或投影。结构请求被拒绝时，调用方可在回调结束后重试。普通失效请求仍可合并。

## 4. 扩展接口 · 开发者

通过具体 Widget 继承以下入口。使用 `plotArea()`、`axes()` 等读取状态。没有可写的挂接、布局或渲染器字段。事件和画笔只在调用期间借用。

| protected 签名 | 默认行为及覆写规则 |
|---|---|
| `virtual void onMousePress(QMouseEvent* e)` | 开始自定义手势。未接管的按键交给具体父类，保留内置平移或旋转 |
| `virtual void onMouseMove(QMouseEvent* e)` | 更新拖动位置。接管按下后要一致处理移动，避免同时驱动两种行为 |
| `virtual void onMouseRelease(QMouseEvent* e)` | 结束手势。内置按下必须配套内置释放，换层时不能假定还会收到释放 |
| `virtual void onWheel(QWheelEvent* e)` | 解释滚轮增量和修饰键。见[二维滚轮示例](QChartWidget.md) |
| `virtual QMarginsF additionalMargins() const`（目标） | 默认四边为零。根据字体等输入返回有限、非负的额外占位。测量时不发起新布局，不依赖尚未确定的最终矩形 |
| `virtual void drawExternalContent(QPainter& painter)` | 基类默认空实现。绘制标题等外部内容时保存并恢复画笔状态。二维父类还要绘制边框轴 |
| `virtual QColor sceneBackgroundColor() const` | 默认白色。可读取主题并返回底色，不在查询中修改数据。GL 宿主清屏颜色见 [GlPlotWidget 第 8 节](GlPlotWidget.md) |
| `void scheduleRepaint()` | 外观变化但尺寸不变时请求重绘。非虚，协调父控件与可见 GL 宿主，不置脏布局或系列 |
| `void requestLayout()`（目标） | 字体、标题高度等改变空间需求时，使布局失效并安排重绘。非虚，不要求同步得到新矩形 |

同一标题，改变颜色只要重绘，高度改变还要重新测量。完整示例见[布局扩展](../layouts/QChartLayout.md)。不提供任意帧前写入入口，也不承诺父控件绘制能覆盖 GL 子控件。

## 5. 内部实现 · 库作者

### 5.1 私有状态

| 字段与初值 | 写入与使用边界 |
|---|---|
| `const ChartDimension m_dimension` | 内置分支构造时指定，用于挂接准入 |
| `QPointer<QChartAbstractLayer> m_layer`，空 | 唯一活动选择，由挂接流程写入。弱引用失效不能代替解绑清理 |
| `quint64 m_attachmentId = 0` | 提交新关系或旧绑定失效时递增，一次换层只更新一次。拒绝、重复选择和空解绑不变 |
| `QList<QMetaObject::Connection> m_bindings`，空 | 只保存本次挂接的连接。解绑逐条撤销，保留应用自己的连接 |
| `bool m_fitPending = false` | 新挂接后置位，有完整轴和有效矩形时消费。同尺寸换层也要适配 |
| `bool m_interactionEnabled = true` | 由交互开关写入，事件入口读取 |
| `bool m_inFrame = false`、`bool m_repaintQueued = false` | 前者在帧作用域内阻止重入，后者合并延迟请求，回调执行时复位 |
| `RenderBackend m_renderBackend`、`m_cpuRenderer`、`m_glRenderer` | 默认 QPainter。Widget 以 `unique_ptr` 持有两类渲染器，CPU 实例随构造建立，GL 实例按需建立 |
| `std::unique_ptr<GlPlotWidget> m_glHost`，空 | 仅 GL 路径创建。释放前先从布局摘除，保证子控件只销毁一次 |
| 图表布局引用 | 构造时安装，两个后端共用。布局保存最终矩形，Widget 保留首次适配责任 |

### 5.2 构造、挂接和回调

以下为库内入口。内置分支通过受限访问参与协作。私有虚函数仍能被继续覆写，关键分支实现须用 `override final` 固定。

| 签名 | 责任 |
|---|---|
| `explicit QChartAbstractWidget(ChartDimension dimension, QWidget* parent = nullptr)` | 仅允许两个内置分支调用，建立布局、鼠标跟踪与默认后端 |
| `using Attachment = std::function<void()>`、`virtual Attachment prepareAttachment(QChartAbstractLayer*) = 0` | 分支无副作用地验证类型并计算窗口。空动作表示拒绝，成功返回提交时执行的接线与初始化动作 |
| `bool validateBinding()` | 输入、绘制或延迟写回前核对直接 parent 和必要轴。被外部迁移时解除关系，不抢回所有权 |
| `void track(QMetaObject::Connection connection)` | 登记需要随挂接撤销的连接 |
| `template<class Callback> auto forAttachment(Callback callback)` | 按值捕获编号，执行前比较并检查绑定。A → B → A 后，第一次 A 的窗口回调即使指针匹配也必须丢弃 |
| `virtual void endInteraction() = 0` | 分支复位拖动状态。用户扩展不得取代内置清理 |
| `void detach(bool keepLayer = false)` | 撤销本次连接、排帧回调和场景借用。缺轴时保留层选择并停用旧场景 |
| `bool structureLocked() const` | 检查当前帧及层的收集状态，拒绝破坏遍历或资源的操作 |

### 5.3 输入、布局与帧入口

| 签名 | 责任 |
|---|---|
| `void mousePressEvent(QMouseEvent*)`、`void mouseMoveEvent(QMouseEvent*)`、`void mouseReleaseEvent(QMouseEvent*)`、`void wheelEvent(QWheelEvent*)` | 均为 `override final`。检查开关与挂接后分发给对应钩子，保留 Qt 默认 `event()` 路径 |
| `void resizeEvent(QResizeEvent*) override final` | 尺寸变化时请求重新布局，不在这里重复计算相机 |
| `virtual void onPlotAreaChanged(const QRectF& newPlotArea) = 0` | 有效矩形变化或新层需要首次适配时进入维度分支 |
| `void paintEvent(QPaintEvent*) override final`、`void runFrame(QPaintDevice* device, bool gl)` | 父控件与友元 `GlPlotWidget` 共用帧保护。设备只在本次调用有效 |
| `void paintContents()` | 协调背景、CPU 场景和父控件外部内容。无有效层仍清背景 |
| `void pushContextToLayers()` | 注入当前投影、绘图区和背景，不复用旧挂接的环境 |
| `void renderLayers(QPaintDevice* device)`、`void renderLayersGL(QPaintDevice* device)` | 使用本轮收集结果分别调用渲染器。GL 路径另合成标签。两条路径与上下文注入均由核心固定 |

## 6. 核心运行机制

**挂接。** 校验候选对象 → 计算目标窗口 → 结束旧交互并解绑 → 安装新连接和环境 → 全量置脏 → 取得有效布局后适配相机。无有效尺寸时保留待适配状态。换层过程中不发布中间空白帧。

**绘制。** 父控件和 GL 宿主可分别收到绘制请求，下图表示任务归属，不规定两次回调的先后。

```text
scheduleRepaint()
├─ 父控件 paintEvent → runFrame → paintContents
│  ├─ CPU   背景 → 场景 → 外部内容
│  └─ GL    背景 → 外部内容
└─ 可见 GL 宿主 paintGL → runFrame → renderLayersGL → 场景及标签
```

收集只取走本轮待办。回调再次置脏时保留新请求，帧结束后按最新活动关系补绘。普通补绘不携带旧窗口，无需挂接编号。

**退出。** 维度分支在自有成员销毁前解除挂接。停止排帧，撤销借用，在有效上下文释放 GL 资源，再释放宿主和剩余对象。不得依赖轴和层的析构顺序。

## 7. 相关文档

[生命周期与异常顺序](../design/object_lifecycle_contract.md) · [失效传播及二次置脏](../design/invalidation_contract.md) · [S1 实测](../testing/S1_widget_lifecycle.md) · [GL 宿主](GlPlotWidget.md)

## 8. 待讨论的问题

**如何通知自定义手势被取消？** 内置拖动在换层或禁用交互时结束。可以为派生类增加取消钩子，也可以由独立的交互对象跟踪手势。前者容易复用现有事件入口，但要保证内置清理无法被跳过。后者便于复用，需明确交互对象与挂接的寿命。用拖动中换层、关闭再开启交互检验。

## 9. 实现差异与待办事项（临时）

- [当前实现](../../src/widgets/QChartAbstractWidget.cpp)仍在帧准备时执行 `relayout()`、`calculatePlotArea()` 和 `layoutGlHost()`。`m_plotArea`、`m_layoutDirty`、`m_plotAreaLayout` 及四个 `m_margin*` 的迁移见布局篇。目标 `chartLayout()`、`requestLayout()`、`additionalMargins()` 尚未提供。
- 当前仍由 Widget 提供 `setMargins(left, top, right, bottom)` 与 `marginLeft()`、`marginTop()`、`marginRight()`、`marginBottom()`。布局迁移后由布局对象统一管理。
