# QChartWidget

## 1. 类概述

**目标参考 · 二维分支**　模块 `widgets`，头文件 [QChartWidget.h](../../include/core/QChartWidget.h)。公开继承 [QChartAbstractWidget](QChartAbstractWidget.md)，可实例化、可继续派生。默认使用直角坐标投影，初始无活动层。通用挂接、后端和绘制接口见基类。

二维 Widget 让应用在轴数值范围、Cartesian 窗口和屏幕像素之间转换。图表的内容由 `QChartLayer` 组织，实际观察窗口保存在层的相机中。

## 2. 基本使用

在已有 `QApplication` 的窗口中创建散点图。父窗口回收图表，图表回收两个轴和层，层回收系列。

```cpp
#include "QChartWidget.h"
#include "QChartLayer.h"
#include "QValueAxis.h"
#include "QScatterSeries.h"

QChartWidget* makePlot(QWidget* parent)
{
    auto* chart = new QChartWidget(parent);
    auto* x = new QValueAxis(chart, Qt::AlignBottom);
    auto* y = new QValueAxis(chart, Qt::AlignLeft);
    x->setRange(0, 10);
    y->setRange(-5, 5);
    auto* layer = new QChartLayer(x, y, chart);
    auto* points = new QScatterSeries(QStringLiteral("测量值"), layer);
    points->append(2.0, 1.0);
    points->append(7.0, -2.0);
    layer->addSeries(points);
    chart->setLayer(layer);
    return chart;
}
```

把返回值加入窗口布局。要让 X 轴显示另一段数据，修改 X 轴的范围。要把画面放大一倍，以窗口中心 `c` 调用 `zoomViewCartesian(c.x(), c.y(), 0.5, 0.5)`。两种操作的输入空间不同。

## 3. 公共接口 · 用户

### 可观察状态

| 签名 | 含义 |
|---|---|
| `QRectF dataBounds() const` | 由活动轴的最小、最大数值组装，适合回显范围编辑框。它不扫描系列求极值。无层时为空矩形 |
| `QRectF viewRect() const` | 相机当前观察的 Cartesian 矩形，适合保存视图书签。无层时为空矩形 |
| `const QChartAbstractProjection* projection() const override final`（目标可见性） | 借用当前投影，供映射检查。更换后重新查询 |

矩形的 `left()/right()` 表示 X 范围，`top()/bottom()` 是 Y 的两个数值端点。不要据此推断屏幕 Y 轴正方向。非线性映射的包围矩形往返可能扩大范围。缺轴时先检查 `axes()`，不要把残留的相机窗口当成可绘制的保证。

### 构造和视图操作

| 签名 | 用法与副作用 |
|---|---|
| `explicit QChartWidget(QWidget* parent = nullptr)` | 创建 D2 容器，建立默认 `QCartesianProjection`。挂接前可先配置投影 |
| `~QChartWidget() override` | 在二维投影和交互成员释放前解除活动关系 |
| `void setProjection(std::unique_ptr<QChartProjection> proj)` | 交出投影所有权，例如传入 `std::make_unique<QPolarProjection>()`。拒绝空对象和绘制期替换。有效替换使派生几何失效，通知观察者并请求布局与重绘 |
| `void setViewRect(const QRectF& r)` | 恢复有限且宽高为正的 Cartesian 窗口，实际变化通过相机回调反算轴范围。无层时不保存待用窗口 |
| `void panViewCartesian(qreal dx, qreal dy)` | 以空间单位平移观察窗口，保留尺寸。拖动画面时注意内容移动方向与观察窗口相反 |
| `void zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY)` | 围绕固定空间锚点分别乘以宽高系数。1 保持原尺寸，小于 1 放大内容。任一系数非正时不缩放 |
| `static qreal wheelZoomFactor(int angleDeltaY)` | 将滚轮角增量换成窗口系数 `1.15^(-angleDeltaY/120)`，零增量得到 1。可供外部控件复用 |
| `QPointF cartesianToPixel(qreal cx, qreal cy) const` | 把空间标记投到 Widget 逻辑像素。输入已经过 Projection，不能直接传类别名或极坐标角度和半径 |
| `QPointF pixelToCartesian(const QPointF& pixel) const` | 从鼠标在 Widget 内的位置取得空间点。读取原始数据还需逆投影和轴翻译 |

平移、缩放需要活动层。两项像素转换需要有效绘图区；无相机时返回两个 NaN。调用者自行判断像素是否位于 `plotArea()` 内。

## 4. 扩展接口 · 开发者

用 `viewRect()`、`plotArea()` 和坐标转换查询当前位置。默认拖动起点由内置交互管理。下列覆写为 `protected`，允许进一步派生。

| 签名 | 复用默认行为的场景 |
|---|---|
| `void onMousePress(QMouseEvent* e) override` | 左键记录平移起点。若为右键菜单增加逻辑，其他按键交给父类 |
| `void onMouseMove(QMouseEvent* e) override` | 平移期间将相邻事件的像素差交给相机，零位移跳过 |
| `void onMouseRelease(QMouseEvent* e) override` | 左键结束平移。保留默认按下时应配套转发释放 |
| `void onWheel(QWheelEvent* e) override` | 默认围绕指针等比缩放。可仅接管带修饰键的滚轮输入 |
| `void drawExternalContent(QPainter& painter) override` | 按对齐方向绘制边框轴。增加外部装饰时先调用本实现，避免丢失刻度与标签 |

例如按住 Shift 时只缩放 X 方向，其余滚轮行为保持默认。

```cpp
#include "QChartWidget.h"
#include <QWheelEvent>

class StripChart : public QChartWidget
{
public:
    using QChartWidget::QChartWidget;

protected:
    void onWheel(QWheelEvent* e) override
    {
        if (!e->modifiers().testFlag(Qt::ShiftModifier)
            || !plotArea().contains(e->position())) {
            QChartWidget::onWheel(e);
            return;
        }
        const auto c = pixelToCartesian(e->position());
        zoomViewCartesian(c.x(), c.y(), wheelZoomFactor(e->angleDelta().y()), 1);
        e->accept();
    }
};
```

## 5. 内部实现 · 库作者

### 私有状态

- `std::unique_ptr<QChartProjection> m_projection` 初始持有直角投影。场景借用它，替换或析构前切断旧借用。
- `bool m_cameraTriggered = false` 在相机反写两轴期间置位，防止收到第一根轴的通知就重算窗口。
- `bool m_panning = false`、`QPointF m_lastPixel` 保存平移状态和上次位置。只有按下后才读取起点，释放或解绑时退出手势。

### 内部函数

| 签名 | 调用边界 |
|---|---|
| `QChartLayer* layer2D() const` | 从唯一选择取得类型化借用，无匹配层时为空 |
| `Attachment prepareAttachment(QChartAbstractLayer* candidate) override final` | 确认分支接口，用候选轴计算初始窗口，检查矩形有效且端点有限。提交动作连接窗口与轴并设置初值 |
| `void onAxisRangeChanged(qreal min, qreal max)` | 单轴通知只作为触发条件。读取完整轴对，用当前投影计算窗口 |
| `void updateAxes(const QRectF& viewRect)` | 对完整挂接执行逆算，在反馈保护下写 X、Y 范围 |
| `void onPlotAreaChanged(const QRectF& newPlotArea) override final` | 首次适配或改变尺寸时让层调用 Camera 的适配策略 |
| `void endInteraction() override final` | 清除平移状态，避免旧手势移动新层 |

## 6. 核心运行机制

**轴驱动。** 挂接或修改轴 → `computeViewRect()` → Layer 设置窗口并抑制本次回传。相机可能随后按绘图区比例适配。Stretch 模式保留窗口。

**相机驱动。** 用户平移、缩放或设置窗口 → Layer 转发 `viewChanged` → 验证本次挂接 → `computeDataBounds()` → 写回轴。反馈保护只阻止反向重算，轴段仍按变化失效。

**更换投影。** 已挂接时保留 Cartesian 窗口，并用新投影反算轴。切回旧层则从该层当前的轴范围出发。两种操作不能共用错误的初始输入。

## 7. 相关文档

[基类生命周期](QChartAbstractWidget.md) · [边框轴占位](../layouts/QChartLayout.md) · [挂接与延迟回调验收](../testing/S1_widget_lifecycle.md)

## 8. 实现差异与验收（临时）

[当前实现](../../src/core/QChartWidget.cpp)仍有空的 `onBeforePaint()` 和只转调 `relayout()` 的 `layoutAxes()`，目标删除两者。`projection()` 仍为 protected，内部覆写尚未全部锁定。迁移时通过基类查询读取活动层和绘图区，回归同尺寸换层、边框轴占位和 W27 的旧窗口回写。
