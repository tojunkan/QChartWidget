# QChartWidget

## 1. 类概述

**单活动层版 · 二维分支**　模块 `widgets`，头文件 [QChartWidget.h](../../include/widgets/QChartWidget.h)。公开继承 [QChartAbstractWidget](QChartAbstractWidget.md)，可实例化、可继续派生。默认使用直角坐标投影，初始无活动层。通用挂接、后端和绘制接口见基类。

本类提供二维取景、坐标转换和鼠标交互。Layer 组织系列、拥有网格与相机。相机观察的是经过 Projection 映射的 Cartesian 空间。

## 2. 基本使用

在已有 `QApplication` 的窗口中创建散点图。先选层，再用该层借用的投影按 Numeric 范围取景。

```cpp
#include "QChartWidget.h"
#include "QScatterSeries.h"

QChartWidget* makeScatter(QWidget& parent)
{
    auto* chart = new QChartWidget(&parent);
    auto* layer = new QChartLayer(chart);
    auto* points = new QScatterSeries(QStringLiteral("样本"), layer);
    points->append(1.0, 3.0);
    points->append(4.0, 2.0);
    layer->addSeries(points);
    layer->setGridVisible(true);
    chart->setLayer(layer);
    if (chart->layer() == layer)
        layer->fitToNumericBounds(QRectF(0, 0, 5, 5));
    return chart;
}
```

将返回值加入父窗口布局。父窗口回收图表，图表回收层，散点由构造时指定的层回收。`addSeries()` 只注册使用关系。需要跨窗口共享时应选择寿命覆盖两处使用的所有者。

## 3. 公共接口 · 用户

### 可观察状态

| 签名 | 含义 |
|---|---|
| `QRectF dataBounds() const` | 从当前 View 矩形按投影反算 Numeric 包围范围，供标尺或网格读取。它不扫描系列求极值。无层时为空矩形 |
| `QRectF viewRect() const` | 相机当前观察的 Cartesian 矩形，适合保存视图书签。无层时为空矩形 |
| `const QChartAbstractProjection* projection() const override final` | 借用当前投影，供映射检查。更换后重新查询 |

矩形的 `left()/right()` 表示 X 范围，`top()/bottom()` 是 Y 的两个数值端点。不要据此推断屏幕 Y 轴正方向。非线性映射的包围矩形往返可能扩大范围。保存和恢复视图书签时使用 `viewRect()`。

### 构造和视图操作

| 签名 | 用法与副作用 |
|---|---|
| `explicit QChartWidget(QWidget* parent = nullptr)` | 创建 D2 容器，建立默认 `QCartesianProjection`。挂接前可先配置投影 |
| `~QChartWidget() override` | 在二维投影和交互成员释放前解除活动关系 |
| `void setProjection(std::unique_ptr<QChartProjection> proj)` | 交出投影所有权，例如传入 `std::make_unique<QPolarProjection>()`。空对象、帧内替换、活动层不接受或反算范围无效时保留原投影。按值传入的候选即使被拒绝也不会退回。成功时保留相机窗口，安排重绘并发出 `projectionChanged` |
| `void setViewRect(const QRectF& r)` | 恢复有限且宽高为正的 Cartesian 窗口，变化后参数入口通知依赖者重新读取范围。无层时不保存待用窗口 |
| `void panViewCartesian(qreal dx, qreal dy)` | 以空间单位平移观察窗口，保留尺寸。拖动画面时注意内容移动方向与观察窗口相反 |
| `void zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY)` | 围绕固定空间锚点分别乘以宽高系数。1 保持原尺寸，小于 1 放大内容。任一系数非正时不缩放 |
| `static qreal wheelZoomFactor(int angleDeltaY)` | 将滚轮角增量换成窗口系数 `1.15^(-angleDeltaY/120)`，零增量得到 1。可供外部控件复用 |
| `QPointF cartesianToPixel(qreal cx, qreal cy) const` | 把空间标记投到 Widget 逻辑像素。输入已经过 Projection，不能直接传类别名或极坐标角度和半径 |
| `QPointF pixelToCartesian(const QPointF& pixel) const` | 从鼠标在 Widget 内的位置取得空间点。恢复 Numeric 坐标还需逆投影，能否反推原始数据取决于外部算法 |

平移、缩放需要活动层。两项像素转换需要有效绘图区；无相机时返回两个 NaN。调用者自行判断像素是否位于 `plotArea()` 内。

## 4. 扩展接口 · 开发者

用 `viewRect()`、`plotArea()` 和坐标转换查询当前位置。默认拖动起点由内置交互管理。下列覆写为 `protected`，允许进一步派生。

| 签名 | 复用默认行为的场景 |
|---|---|
| `void onMousePress(QMouseEvent* e) override` | 左键记录平移起点。若为右键菜单增加逻辑，其他按键交给父类 |
| `void onMouseMove(QMouseEvent* e) override` | 平移期间将相邻事件的像素差交给相机，零位移跳过 |
| `void onMouseRelease(QMouseEvent* e) override` | 左键结束平移。保留默认按下时应配套转发释放 |
| `void onWheel(QWheelEvent* e) override` | 默认围绕指针等比缩放。可仅接管带修饰键的滚轮输入 |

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

- `std::unique_ptr<QChartProjection> m_projection` 持有二维投影。只有基类验证替换成功后才移动所有权。
- `bool m_panning = false` 与 `QPointF m_lastPixel` 保存左键拖动状态和最近一次父控件逻辑坐标。结束后不再使用旧位置。

### 内部函数

| 签名 | 责任 |
|---|---|
| `QChartLayer* layer2D() const` | 从活动层取得二维接口，失败返回空。公共代码通过 `layer()` 查询，或保留自己创建的层指针 |
| `bool acceptsLayer(QChartAbstractLayer*) const override final` | 核对候选能转换为 QChartLayer，维度相等仍需此项检查 |
| `void onPlotAreaChanged(const QRectF& newPlotArea) override final` | 由基类在绘图区改变或首次挂接适配时调用相机的 `fitToPlotArea()` |
| `void endInteraction() override final` | 在切层、解绑或关闭交互时撤销平移状态，不依赖释放事件 |

## 6. 核心运行机制

**取景。** 已知 Numeric 范围时，活动层的 `fitToNumericBounds()` 经投影求 View 矩形，失败返回 false。已知 View 矩形时直接用 `setViewRect()`。布局适配可能再改变宽高，Stretch 策略保留矩形。

**缩放。** 指针位置先由相机反投影至 View 空间，再围绕该点改变窗口。相机变化通知层参数与窗口参数。只有依赖该范围的内容需要重建，普通折线可以沿用 Numeric 快照。

**切换。** 更换投影后从同一 View 反算新的 Numeric 范围。切换活动层则改用另一台相机。窗口级标尺订阅 `parameters()`，固定属于某层的辅助线订阅该层参数。

## 7. 相关类与参考文档

[共用挂接及后端](QChartAbstractWidget.md) · [二维层取景](../../src/layers/2d/QChartLayer.cpp) · [交互实现](../../src/widgets/QChartWidget.cpp) · [挂接与延迟回调验收](../testing/S1_lifecycle.md) · [网格规则](../design/grid_series.md)

## 8. 待讨论的问题

**外围标尺与标题是否共用绘制入口？** 目前可在继承的 `drawExternalContent()` 中自行安排。独立装饰组件便于复用，但需要布局协商占位和裁剪顺序。可用顶部标尺与图例同时出现、窗口缩小时的可读性比较两种方式。
