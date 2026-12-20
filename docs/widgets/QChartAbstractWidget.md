# QChartAbstractWidget

## 1. 类概述

**单活动层版 · 当前接口与布局目标**　模块 `widgets`，头文件 [QChartAbstractWidget.h](../../include/widgets/QChartAbstractWidget.h)。继承 `QWidget`。抽象类，供应用通过指针或引用统一操作二维、三维图表。直接派生限于库内的 [QChartWidget](QChartWidget.md) 和 [QChartWidget3D](QChartWidget3D.md)。尚未落地的布局接口见第 9 节。

Widget 选择当前展示的层，协调布局、输入和绘制设备。Layer 组织系列并持有相机。要切换数据组合，使用 `setLayer()`。要改变拖动行为，继承对应维度的 Widget。当前用 `setMargins()` 调整留白。[QChartLayout](../layouts/QChartLayout.md) 描述布局迁移目标。

## 2. 基本使用

在已有 `QApplication` 的窗口中准备两个视图。先创建候选层，再选择活动层。工具栏可用同一个基类函数切换二维或三维图表。

```cpp
#include "QChartWidget.h"

void selectView(QChartAbstractWidget& chart, QChartAbstractLayer& candidate)
{
    chart.setLayer(&candidate);
    // 请求入队，发布后再通过 layer() 确认。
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

### 3.1 环境属性与查询

| 属性 | 读写与场景 |
|---|---|
| activeLayer | 工具栏用 `setLayer()` 或 `unsetLayer()` 申请切换，初始空。`layer()` 返回已发布对象，`pendingConfiguration().activeLayer` 仅供比较身份 |
| margins | 默认四边各 20 个逻辑像素。`setMargins()` 后查 `pendingConfiguration().layout.margins` 确认请求，发布后查 `configuration().widget.layout.margins` |
| plotArea | 只读。首帧前或空间不足时不可用。标尺在 `plotAreaChanged` 后查 `plotArea()`，不能从候选边距推断最终矩形 |
| projection | `projection()` 借用当前映射。通过具体维度的 setter 请求替换，选择器在 `projectionChanged` 后重新查询 |

#### 接口签名与约束

`enum class RenderBackend { QPainter, OpenGL }` 选择绘制路径，默认 `QPainter`。维度终身固定，交互默认开启。所有对象指针均为借用，换层、换投影或对象销毁后重新查询。

| public 签名 | 使用场景与返回值 |
|---|---|
| `ChartDimension dimension() const` | 工具栏根据 `D2` 或 `D3` 显示对应操作，不必检查具体类名 |
| `QChartAbstractLayer* layer() const` | 属性面板取得当前选择。没有活动层时为空 |
| `ChartConfiguration configuration() const` | 按值保存已发布的整帧环境，空挂时仍有 Widget 部分。普通 getter 读取 Current |
| `WidgetConfiguration pendingConfiguration() const` | 查询本窗口尚未提交的请求，例如边距。读取不驱动提交或反算 |
| 信号 `void viewChanged()`、`void dataBoundsChanged()`、`void extensionChanged(std::type_index)` | 发布后按需重新读取视野、范围或指定扩展块 |
| `const QChartAbstractProjection* projection() const` | 通用面板读取当前映射。只读指针不可跨投影替换保存 |
| `RenderBackend renderBackend() const` | 回显所选后端，不用于探测 GL 上下文是否就绪 |
| `bool isInteractionEnabled() const` | 查询用户开关。实际分发还要求挂接有效 |
| `qreal marginLeft() const`、`marginTop() const`、`marginRight() const`、`marginBottom() const` | 查询各边设置值，默认各 20 个逻辑像素。窗口太小时实际留白可能缩小 |
| `QChartLayout* chartLayout() const`（目标） | 获取随 Widget 存续的布局，配置基础边距。不要删除或替换它 |
| `QRectF plotArea() const` | 获取最近一次生效的绘图区，单位为父图表的逻辑像素。首轮布局前可能为空，修改边距后需等待布局生效 |

### 3.2 操作与通知

| public 签名 | 何时使用及效果 |
|---|---|
| `~QChartAbstractWidget() override` | 通过基类指针销毁图表时，先停用回调和后端，再由对象树回收剩余子对象 |
| `void setLayer(QChartAbstractLayer* layer)` | 选择直接归属本窗口的候选层，沿用其 Camera，待绘图区有效后按策略适配。有效同层重复调用不重置视窗。空指针、维度或分支不符、归属错误、候选投影不兼容均拒绝并保留原有效关系。发布后通过 `layer()` 检查结果 |
| `void unsetLayer()` | 请求在下一次提交时退出预览。保留层、网格、相机与系列，重复解绑无副作用 |
| `void setMargins(qreal left, qreal top, qreal right, qreal bottom)` | 调整四边留白。建议传入有限非负值。写入后请求重排和重绘，实际结果以 `plotArea()` 为准 |
| `void setRenderBackend(RenderBackend backend)` | 切换 CPU 与 GL 路径，保留图层和有效的数值数据。相同后端不重复创建资源 |
| `void setInteractionEnabled(bool on)` | 静态展示时关闭内置输入。关闭时应终止当前手势。仍可通过代码设置窗口 |
| 信号 `void plotAreaChanged(const QRectF& newPlotArea)` | 外部标尺跟随实际矩形变化。通知时可读取同轮配置，变换可能不可用，本帧也可能尚未画完 |
| 信号 `void projectionChanged(const QChartAbstractProjection* newProjection)` | 映射替换后刷新选择器。延迟处理时重新查询当前投影，避免使用过期参数 |

以上操作在 GUI 线程执行。收集或绘制回调内不要换层、解绑、切换后端或投影。结构请求被拒绝时，调用方可在回调结束后重试。普通失效请求仍可合并。

## 4. 扩展接口 · 开发者

通过具体 Widget 继承以下入口。派生类用 `configuration<T>()` 读取已发布扩展，用 `updateConfiguration<T>(edit)` 修改候选块。基类的四个输入钩子默认不处理事件，具体分支提供手势。使用 `plotArea()`、`configuration()` 等读取状态。没有可写的挂接、布局或渲染器字段。事件和画笔只在调用期间借用。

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

`WidgetConfiguration` 归窗口。dimension 固定，activeLayer 可空，layout 记录布局输入和结果，projection 保存只读定义及按值隔离的有序实参，extensions 默认空。窗口维护局部 Current、Pending 和一份已发布的[整帧快照](../design/ChartConfiguration.md)。候选身份不延长对象寿命。提交时复核归属，候选销毁不等于解绑。预约与连接留在表外。

下表列出当前实现的字段。

| 字段与初值 | 写入与使用边界 |
|---|---|
| `const ChartDimension m_dimension` | 内置分支构造时指定，用于挂接准入 |
| `QPointer<QChartAbstractLayer> m_layer`，空 | 唯一活动选择，由挂接流程写入。弱引用失效不能代替解绑清理 |
| `quint64 m_attachmentId = 0` | 提交新关系或旧绑定失效时递增，一次换层只更新一次。拒绝、重复选择和空解绑不变 |
| `QList<QMetaObject::Connection> m_bindings`，空 | 只保存本次挂接的连接。解绑逐条撤销，保留应用自己的连接 |
| `Phase m_phase`、`QPointer<QChartAbstractLayer> m_target` | 初始 I1，记录预约与候选层。目标销毁时回到仍有效的活动层，逐项保留独立请求 |
| `bool m_interactionEnabled = true` | 由交互开关写入，事件入口读取 |
| `bool m_inFrame = false`、`bool m_repaintQueued = false` | 前者在帧作用域内阻止重入，后者合并延迟请求，回调执行时复位 |
| `RenderBackend m_renderBackend`、`m_cpuRenderer`、`m_glRenderer` | 默认 QPainter。Widget 以 `unique_ptr` 持有两类渲染器，CPU 实例随构造建立，GL 实例按需建立 |
| `std::unique_ptr<GlPlotWidget> m_glHost`，空 | 仅 GL 路径创建。释放前先从布局摘除，保证子控件只销毁一次 |
| `ChartConfiguration m_current`、`ConfigurationState<WidgetConfiguration> m_config` | 保存已发布整帧快照和窗口局部两表。通知中新写入的值留到下一轮 |
| `m_changedBlocks`、`m_delta`、`m_published` | 登记修改过的扩展块，记录本帧最终变化及是否已发布 |
| `bool m_layoutDirty = true` | 布局结果由 `m_config.current.layout` 保存。尺寸、边距或后端变化时请求重新计算 |
| `QChartPlotAreaLayout* m_plotAreaLayout` | 构造时安装到窗口，负责把整数几何应用到借用的 GL 宿主 |

### 5.2 构造、挂接和回调

以下为库内入口。两个具体 Widget 是友元，负责构造和投影提交。友元 `GlPlotWidget` 进入帧入口，`qchart_test::WidgetAccess` 只用于内部观测。私有虚函数仍能被继续覆写，关键分支实现须用 `override final` 固定。

| 签名 | 责任 |
|---|---|
| `explicit QChartAbstractWidget(ChartDimension dimension, QWidget* parent = nullptr)` | 仅允许两个内置分支调用，建立布局、鼠标跟踪与默认后端 |
| `virtual bool acceptsLayer(QChartAbstractLayer*) const = 0` | 具体分支核对候选类型。范围是否可用在提交时独立计算 |
| `void replaceProjection(std::shared_ptr<const QChartAbstractProjection> next)` | 校验候选层与投影，写入 Pending，旧快照继续持有原映射 |
| `bool validateBinding()` | 输入、绘制或延迟写回前核对直接 parent。被外部迁移时解除关系，不抢回所有权 |
| `void track(QMetaObject::Connection connection)` | 登记需要随挂接撤销的连接 |
| `template<class Callback> auto forAttachment(Callback callback)` | 按值捕获编号，执行前比较并检查绑定。A → B → A 后，第一次 A 的窗口回调即使指针匹配也必须丢弃 |
| `virtual void endInteraction() = 0` | 分支复位拖动状态。用户扩展不得取代内置清理 |
| `void detach()` | 递增挂接编号，撤销专属连接，清除投影借用及当前选择，保留层自己的待提交输入 |
| `void reserve()`、`void commit()`、`void attach(QChartAbstractLayer* target)` | 合并预约，在帧首完成最终挂接、布局与相机计算。先发布后通知，计算阶段拒绝重入 |
| `bool structureLocked() const` | 检查当前帧及层的收集状态，拒绝破坏遍历或资源的操作 |

### 5.3 输入、布局与帧入口

| 签名 | 责任 |
|---|---|
| `void mousePressEvent(QMouseEvent*)`、`void mouseMoveEvent(QMouseEvent*)`、`void mouseReleaseEvent(QMouseEvent*)`、`void wheelEvent(QWheelEvent*)` | 均为 `override final`。检查开关与挂接后分发给对应钩子，保留 Qt 默认 `event()` 路径 |
| `void resizeEvent(QResizeEvent*) override final` | 尺寸变化时请求重新布局，不在这里重复计算相机 |
| `virtual void resolveCamera(CameraConfiguration& camera, const QRectF& newPlotArea, bool fit) = 0` | 有效绘图区下计算候选变换，fit 决定本轮是否适配 |
| `void paintEvent(QPaintEvent*) override final`、`bool runFrame(QPaintDevice* device, bool gl)` | 父控件与友元 `GlPlotWidget` 共用帧保护。设备只在本次调用有效 |
| `void paintContents()` | 协调背景、CPU 场景和父控件外部内容。无有效层仍清背景 |
| `QRectF calculatePlotArea() const` | 由窗口矩形扣除边距。空间不足时按比例缩减正边距，尽量为每个方向保留 40 个逻辑像素 |
| `void layoutGlHost()` | 同步宿主几何，以本轮已发布绘图区为准 |
| `void renderLayers(QPaintDevice* device)`、`void renderLayersGL(QPaintDevice* device)` | 使用本轮收集结果分别调用渲染器。GL 路径另合成标签。两条路径与上下文注入均由核心固定 |

## 6. 核心运行机制

**挂接。** 请求按调用顺序与 Pending 配对。帧首只提交最终选择，换层时结束旧交互并重建专属连接。无有效绘图区时推迟适配。反算失败仅使范围不可用。通知或收集期间的换层留到下一帧。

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

**退出。** 维度分支在自有成员销毁前解除挂接。停止排帧，撤销借用，在有效上下文释放 GL 资源，再释放宿主和剩余对象。挂接回调必须在窗口退出前失效。

## 7. 相关类与参考文档

[基类实现](../../src/widgets/QChartAbstractWidget.cpp) · [配置读取](../design/configuration_contract.md#reading) · [生命周期与异常顺序](../design/object_lifecycle_contract.md) · [失效传播及二次置脏](../design/invalidation_contract.md) · [S1 生命周期计划](../testing/S1_lifecycle.md) · [GL 宿主](GlPlotWidget.md)

## 8. 待讨论的问题

是否要从历史身份号定位仍存活的层？目前只通过窗口查询活动对象。

**如何通知自定义手势被取消？** 内置拖动在换层或禁用交互时结束。可以为派生类增加取消钩子，也可以由独立的交互对象跟踪手势。前者容易复用现有事件入口，但要保证内置清理无法被跳过。后者便于复用，需明确交互对象与挂接的寿命。用拖动中换层、关闭再开启交互检验。

## 9. 实现差异与待办事项（临时）

- [当前实现](../../src/widgets/QChartAbstractWidget.cpp)在帧首由 `commit()` 调用 `availableArea()` 计算候选矩形，发布时通过 `layoutGlHost()` 同步宿主。`m_layoutDirty` 和 `m_plotAreaLayout` 的迁移见布局篇。目标 `chartLayout()`、`requestLayout()`、`additionalMargins()` 尚未提供。
- 当前仍由 Widget 提供 `setMargins(left, top, right, bottom)` 与 `marginLeft()`、`marginTop()`、`marginRight()`、`marginBottom()`。布局迁移后由布局对象统一管理。

验收布局迁移时，检查自定义标题能否请求重新测量、两种后端能否使用相同绘图区，以及同尺寸换层是否仍会适配新相机。迁移完成前，调用方使用现有边距接口。

- 已保存投影定义与参数向量。S3 补充[带参映射](../projection/projection_parameters_contract.md)的单槽和整组校验、实参传递，恢复 F04、F12、F25 的带参用例。
