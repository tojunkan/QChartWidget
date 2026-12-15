# QChartAbstractWidget

## 1. 类概述

**单活动层版 · 当前接口与布局目标**　模块 `widgets`，头文件 [QChartAbstractWidget.h](../../include/widgets/QChartAbstractWidget.h)。继承 `QWidget`。抽象类，供应用通过指针或引用统一操作二维、三维图表。直接派生限于库内的 [QChartWidget](QChartWidget.md) 和 [QChartWidget3D](QChartWidget3D.md)。尚未落地的布局接口见第 9 节。

Widget 选择当前展示的层，协调布局、输入和绘制设备。Layer 组织系列并持有相机。要切换数据组合，使用 `setLayer()`。要改变拖动行为，继承对应维度的 Widget。当前用 `setMargins()` 调整留白。[QChartLayout](../layouts/QChartLayout.md) 描述布局迁移目标。

## 2. 基本使用

在已有 `QApplication` 的窗口中准备两个视图。先创建候选层，再选择活动层。工具栏可用同一个基类函数切换二维或三维图表。

```cpp
#include "QChartWidget.h"

bool selectView(QChartAbstractWidget& chart, QChartAbstractLayer& candidate)
{
    chart.setLayer(&candidate);
    return chart.layer() == &candidate;
}

QChartWidget* makePreview(QWidget& parent)
{
    auto* chart = new QChartWidget(&parent);
    auto* overview = new QChartLayer(chart);
    auto* detail = new QChartLayer(chart);
    overview->setGridVisible(true);
    detail->setGridVisible(true);
    detail->setViewRect(QRectF(2, 2, 1, 1));
    selectView(*chart, *overview);
    selectView(*chart, *detail);
    return chart;
}
```

把返回的控件加入父窗口布局。父窗口回收图表，图表回收两个直接子层。每次只有一个活动层。`unsetLayer()` 只解除选择，保留各层的相机、网格和注册关系。外部系列的所有者由创建者指定。

## 3. 公共接口 · 用户

### 3.1 状态与查询

`enum class RenderBackend { QPainter, OpenGL }` 选择绘制路径，默认 `QPainter`。维度终身固定，交互默认开启。所有对象指针均为借用，换层、换投影或对象销毁后重新查询。

| public 签名 | 使用场景与返回值 |
|---|---|
| `ChartDimension dimension() const` | 工具栏根据 `D2` 或 `D3` 显示对应操作，不必检查具体类名 |
| `QChartAbstractLayer* layer() const` | 属性面板取得当前选择。没有活动层时为空 |
| `const QChartParameters* parameters() const` | 窗口级只读入口，随窗口存续。切层后跟随新层。空挂时仍可查询绘图区和投影，视窗和数据范围无效 |
| `virtual const QChartAbstractProjection* projection() const = 0` | 通用面板读取当前映射。只读指针不可跨投影替换保存 |
| `RenderBackend renderBackend() const` | 回显所选后端，不用于探测 GL 上下文是否就绪 |
| `bool isInteractionEnabled() const` | 查询用户开关。实际分发还要求挂接有效 |
| `qreal marginLeft() const`、`marginTop() const`、`marginRight() const`、`marginBottom() const` | 查询各边设置值，默认各 20 个逻辑像素。窗口太小时实际留白可能缩小 |
| `QChartLayout* chartLayout() const`（目标） | 获取随 Widget 存续的布局，配置基础边距。不要删除或替换它 |
| `QRectF plotArea() const` | 获取最近一次生效的绘图区，单位为父图表的逻辑像素。首轮布局前可能为空，修改边距后需等待布局生效 |

### 3.2 操作与通知

| public 签名 | 何时使用及效果 |
|---|---|
| `~QChartAbstractWidget() override` | 通过基类指针销毁图表时，先停用回调和后端，再由对象树回收剩余子对象 |
| `void setLayer(QChartAbstractLayer* layer)` | 选择直接归属本窗口的候选层，沿用其 Camera，待绘图区有效后按策略适配。有效同层重复调用不重置视窗。空指针、维度或分支不符、归属错误、投影不兼容或反算范围无效均拒绝并保留原有效关系。通过 `layer()` 检查结果 |
| `void unsetLayer()` | 退出预览并安排空白帧。保留层、网格、相机与系列，重复解绑无副作用 |
| `void setMargins(qreal left, qreal top, qreal right, qreal bottom)` | 调整四边留白。建议传入有限非负值。写入后请求重排和重绘，实际结果以 `plotArea()` 为准 |
| `void setRenderBackend(RenderBackend backend)` | 切换 CPU 与 GL 路径，保留图层和有效的数值数据。相同后端不重复创建资源 |
| `void setInteractionEnabled(bool on)` | 静态展示时关闭内置输入。关闭时应终止当前手势。仍可通过代码设置窗口 |
| 信号 `void plotAreaChanged(const QRectF& newPlotArea)` | 外部标尺跟随实际矩形变化。信号不保证相机已适配或本帧已画完 |
| 信号 `void projectionChanged(const QChartAbstractProjection* newProjection)` | 映射替换后刷新选择器。延迟处理时重新查询当前投影，避免使用过期参数 |

以上操作在 GUI 线程执行。收集或绘制回调内不要换层、解绑、切换后端或投影。结构请求被拒绝时，调用方可在回调结束后重试。普通失效请求仍可合并。

## 4. 扩展接口 · 开发者

通过具体 Widget 继承以下入口。基类的四个输入钩子默认不处理事件，具体分支提供手势。使用 `plotArea()`、`parameters()` 等读取状态。没有可写的挂接、布局或渲染器字段。事件和画笔只在调用期间借用。

| protected 签名 | 默认行为及覆写规则 |
|---|---|
| `virtual void onMousePress(QMouseEvent* e)` | 开始自定义手势。未接管的按键交给具体父类，保留内置平移或旋转 |
| `virtual void onMouseMove(QMouseEvent* e)` | 更新拖动位置。接管按下后要一致处理移动，避免同时驱动两种行为 |
| `virtual void onMouseRelease(QMouseEvent* e)` | 结束手势。内置按下必须配套内置释放，换层时不能假定还会收到释放 |
| `virtual void onWheel(QWheelEvent* e)` | 解释滚轮增量和修饰键。见[二维滚轮示例](QChartWidget.md) |
| `virtual QMarginsF additionalMargins() const`（目标） | 默认四边为零。根据字体等输入返回有限、非负的额外占位。测量时不发起新布局，不依赖尚未确定的最终矩形 |
| `virtual void drawExternalContent(QPainter& painter)` | 基类默认空实现。绘制标题等外部内容时保存并恢复画笔状态 |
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
| `bool m_fitPending = false` | 新挂接后置位，有活动层和有效矩形时消费。同尺寸换层也要适配 |
| `bool m_interactionEnabled = true` | 由交互开关写入，事件入口读取 |
| `bool m_inFrame = false`、`bool m_repaintQueued = false` | 前者在帧作用域内阻止重入，后者合并延迟请求，回调执行时复位 |
| `RenderBackend m_renderBackend`、`m_cpuRenderer`、`m_glRenderer` | 默认 QPainter。Widget 以 `unique_ptr` 持有两类渲染器，CPU 实例随构造建立，GL 实例按需建立 |
| `std::unique_ptr<GlPlotWidget> m_glHost`，空 | 仅 GL 路径创建。释放前先从布局摘除，保证子控件只销毁一次 |
| `QChartParameters m_parameters{this}` | 窗口的稳定查询入口，转发绘图区、投影与活动视窗变化。固定跟随某一层时改订阅该层的参数 |
| `QRectF m_plotArea`、`bool m_layoutDirty = true` | 保存最近一次布局结果。尺寸、边距、后端或活动关系变化时请求重新计算 |
| `m_marginLeft`、`m_marginTop`、`m_marginRight`、`m_marginBottom` | 四个 `qreal` 初值均为 20，计算时只压缩局部副本 |
| `QChartPlotAreaLayout* m_plotAreaLayout` | 构造时安装到窗口，负责把整数几何应用到借用的 GL 宿主 |

### 5.2 构造、挂接和回调

以下为库内入口。两个具体 Widget 是友元，负责构造和投影提交。友元 `GlPlotWidget` 进入帧入口，`qchart_test::WidgetAccess` 只用于内部观测。私有虚函数仍能被继续覆写，关键分支实现须用 `override final` 固定。

| 签名 | 责任 |
|---|---|
| `explicit QChartAbstractWidget(ChartDimension dimension, QWidget* parent = nullptr)` | 仅允许两个内置分支调用，建立布局、鼠标跟踪与默认后端 |
| `virtual bool acceptsLayer(QChartAbstractLayer*) const = 0` | 具体分支核对候选类型。文件内的 `hasValidWindow()` 组合相机与投影，检查反算的矩形或盒有效且各分量有限 |
| `bool replaceProjection(const QChartAbstractProjection* next)` | 拒绝空指针和帧内替换。有活动层时先验证投影要求与反算范围，更新借用后由具体类接管对象并发布通知 |
| `bool validateBinding()` | 输入、绘制或延迟写回前核对直接 parent。被外部迁移时解除关系，不抢回所有权 |
| `void track(QMetaObject::Connection connection)` | 登记需要随挂接撤销的连接 |
| `template<class Callback> auto forAttachment(Callback callback)` | 按值捕获编号，执行前比较并检查绑定。A → B → A 后，第一次 A 的窗口回调即使指针匹配也必须丢弃 |
| `virtual void endInteraction() = 0` | 分支复位拖动状态。用户扩展不得取代内置清理 |
| `void detach()` | 递增挂接编号，撤销专属连接，清除投影借用及当前选择，复位待适配状态并标记布局失效 |
| `void notifyBindingChanged(QChartAbstractLayer* previous)` | 提交后通知旧层、新层与窗口参数入口。若通知期间发生另一次切换，停止发布过期状态 |
| `bool structureLocked() const` | 检查当前帧及层的收集状态，拒绝破坏遍历或资源的操作 |

### 5.3 输入、布局与帧入口

| 签名 | 责任 |
|---|---|
| `void mousePressEvent(QMouseEvent*)`、`void mouseMoveEvent(QMouseEvent*)`、`void mouseReleaseEvent(QMouseEvent*)`、`void wheelEvent(QWheelEvent*)` | 均为 `override final`。检查开关与挂接后分发给对应钩子，保留 Qt 默认 `event()` 路径 |
| `void resizeEvent(QResizeEvent*) override final` | 尺寸变化时请求重新布局，不在这里重复计算相机 |
| `virtual void onPlotAreaChanged(const QRectF& newPlotArea) = 0` | 有效矩形变化或新层需要首次适配时进入维度分支 |
| `void paintEvent(QPaintEvent*) override final`、`void runFrame(QPaintDevice* device, bool gl)` | 父控件与友元 `GlPlotWidget` 共用帧保护。设备只在本次调用有效 |
| `void paintContents()` | 协调背景、CPU 场景和父控件外部内容。无有效层仍清背景 |
| `QRectF calculatePlotArea() const` | 由窗口矩形扣除边距。空间不足时按比例缩减正边距，尽量为每个方向保留 40 个逻辑像素 |
| `void relayout()`、`void layoutGlHost()` | 先提交矩形并按需发信号，再驱动相机适配，把取整后的矩形交给宿主布局 |
| `void renderLayers(QPaintDevice* device)`、`void renderLayersGL(QPaintDevice* device)` | 使用本轮收集结果分别调用渲染器。GL 路径另合成标签。两条路径与上下文注入均由核心固定 |

## 6. 核心运行机制

**挂接。** 校验候选对象 → 验证现有视窗的 Numeric 包围范围 → 结束旧交互并解绑 → 安装新连接和环境 → 通知参数读者并安排绘制 → 取得有效布局后适配相机。无有效尺寸时保留待适配状态。换层过程中不发布中间空白帧。

**参数与收集。** `runFrame()` 在保护区内先处理待办布局，即使 GL 子控件先收到绘制请求也一样。Layer 结合 Camera、当前投影、绘图区与背景组织 Scene，先收集可见网格，再按注册顺序取得可见 Series 的只读快照。换层不强制独立数据重新取数。

**绘制。** 父控件和 GL 宿主可分别收到绘制请求，下图表示任务归属，不规定两次回调的先后。

```text
scheduleRepaint()
├─ 父控件 paintEvent → runFrame → paintContents
│  ├─ CPU   背景 → 场景 → 外部内容
│  └─ GL    背景 → 外部内容
└─ 可见 GL 宿主 paintGL → runFrame → renderLayersGL → 场景及标签
```

收集只取走本轮待办。回调再次置脏时保留新请求，帧结束后按最新活动关系补绘。普通补绘不携带旧窗口，无需挂接编号。

**退出。** 维度分支在自有成员销毁前解除挂接。停止排帧，撤销借用，在有效上下文释放 GL 资源，再释放宿主和剩余对象。挂接回调必须在派生类释放投影前失效。

## 7. 相关类与参考文档

[基类实现](../../src/widgets/QChartAbstractWidget.cpp) · [参数查询](../../include/scene/QChartParameters.h) · [生命周期与异常顺序](../design/object_lifecycle_contract.md) · [失效传播及二次置脏](../design/invalidation_contract.md) · [S1 生命周期计划](../testing/S1_lifecycle.md) · [GL 宿主](GlPlotWidget.md)

## 8. 待讨论的问题

**如何通知自定义手势被取消？** 内置拖动在换层或禁用交互时结束。可以为派生类增加取消钩子，也可以由独立的交互对象跟踪手势。前者容易复用现有事件入口，但要保证内置清理无法被跳过。后者便于复用，需明确交互对象与挂接的寿命。用拖动中换层、关闭再开启交互检验。

## 9. 实现差异与待办事项（临时）

- [当前实现](../../src/widgets/QChartAbstractWidget.cpp)仍在帧准备时执行 `relayout()`、`calculatePlotArea()` 和 `layoutGlHost()`。`m_plotArea`、`m_layoutDirty`、`m_plotAreaLayout` 及四个 `m_margin*` 的迁移见布局篇。目标 `chartLayout()`、`requestLayout()`、`additionalMargins()` 尚未提供。
- 当前仍由 Widget 提供 `setMargins(left, top, right, bottom)` 与 `marginLeft()`、`marginTop()`、`marginRight()`、`marginBottom()`。布局迁移后由布局对象统一管理。

验收布局迁移时，检查自定义标题能否请求重新测量、两种后端能否使用相同绘图区，以及同尺寸换层是否仍会适配新相机。迁移完成前，调用方使用现有边距接口。
