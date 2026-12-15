# QChartWidget3D

## 1. 类概述

**单活动层版 · 三维分支**　模块 `widgets`，头文件 [QChartWidget3D.h](../../include/widgets/QChartWidget3D.h)。直接继承 [QChartAbstractWidget](QChartAbstractWidget.md)，可实例化、可继续派生。初始使用三维直角投影，无活动层。后端独立选择，三维图表也可以使用 QPainter。

本类提供三维投影、取景、世界点定位和轨道交互。QChartLayer3D 管理相机与网格。创建层并不会自动选中它。

## 2. 基本使用

在已有 `QApplication` 的窗口中创建三维点云。网格模式保存在层上，换层后各自保留。

```cpp
#include "QChartWidget3D.h"
#include "QScatterSeries.h"

QChartWidget3D* makeCloud(QWidget& parent)
{
    auto* chart = new QChartWidget3D(&parent);
    auto* layer = new QChartLayer3D(chart);
    auto* cloud = new QScatterSeries(QStringLiteral("采样点"), layer);
    cloud->append(QVector3D(1, 2, 3));
    cloud->append(QVector3D(3, 1, 2));
    layer->addSeries(cloud);
    layer->setGridMode(QChartLayer3D::GridMode::Box);
    layer->setGridVisible(true);
    chart->setLayer(layer);
    chart->setViewCube(QCube(QVector3D(0, 0, 0), QVector3D(4, 4, 4)));
    return chart;
}
```

将返回值加入父窗口布局。父窗口回收图表和子层，层回收自有网格及以它为 parent 的点云。`unsetLayer()` 只解绑。切换到非恒等投影后，Box 回退到 FaceLine，仍保留用户请求的模式。

## 3. 公共接口 · 用户

### 观察与定位

| 签名 | 使用场景与寿命 |
|---|---|
| `QChartLayer3D* layer3D() const` | 取得当前层以设置网格或注册内容。无活动层返回空指针 |
| `QChartCamera3D* camera3D()`、`const QChartCamera3D* camera3D() const` | 借用层内相机以配置镜头。无层返回空，切层后重新查询 |
| `const QChartProjection3D* projection3D() const`、`const QChartAbstractProjection* projection() const override final` | 读取同一投影的三维或通用接口，替换后旧地址失效 |
| `QCube viewCube() const` | 保存相机的世界视野盒。无层返回无效盒，盒本身不包含姿态 |
| `QCube dataBounds3D() const` | 从视野盒按当前投影反算 Numeric 包围盒。无层返回无效盒，不扫描点云 |
| `QPointF worldToPixel(const QVector3D& w) const` | 输入已经过 Projection 的世界点。返回父控件逻辑像素，无相机返回两个 NaN。应等待有效绘图区，结果不能判定遮挡 |

### 创建、配置与释放

| 签名 | 使用场景与副作用 |
|---|---|
| `explicit QChartWidget3D(QWidget* parent = nullptr)` | 创建 D3 容器与 `QCartesianProjection3D`，可先配置投影再挂层 |
| `~QChartWidget3D() override` | 在三维投影释放前解除活动关系 |
| `void setProjection3D(std::unique_ptr<QChartProjection3D> proj)` | 交出候选所有权。空对象、帧内替换、活动层不接受或反算范围无效时保留原投影，候选不退回。成功后安排重绘并发出 `projectionChanged` |
| `void setViewCube(const QCube& box)` | 将有效世界视野盒交给活动层。自动适配时按绘图区取景，手动时重设近远裁剪面。无层或盒无效时忽略 |

以下静态函数仅计算增量，适用于外部控制器。

| 签名 | 输入与结果 |
|---|---|
| `static qreal orbitYawDelta(qreal dxPixels)` | 水平移动 20 个逻辑像素，偏航变化 −10° |
| `static qreal orbitPitchDelta(qreal dyPixels)` | 垂直移动 20 个逻辑像素，俯仰变化 −10°。最终角度由相机限制 |
| `static qreal wheelDollyFactor(int angleDeltaY)` | 推拉系数为 `1.10^(-angleDeltaY/120)`，零增量返回 1 |

## 4. 扩展接口 · 开发者

通过 `camera3D()`、`viewCube()` 和 `plotArea()` 读取当前状态。内置拖动模式由基类分派后的三维处理器维护。以下均为 protected 覆写。

| 签名 | 默认行为 |
|---|---|
| `void onMousePress(QMouseEvent* e) override` | 左键开始环绕，中键或右键开始平移，并记录起点 |
| `void onMouseMove(QMouseEvent* e) override` | 环绕改变观察姿态，平移按视野盒与绘图区的比例移动中心，保留盒尺寸 |
| `void onMouseRelease(QMouseEvent* e) override` | 释放上述按键时结束拖动。接管自定义手势时配套处理按下和释放 |
| `void onWheel(QWheelEvent* e) override` | 推拉改变盒尺寸；实际发生改变且自动适配开启时再解算镜头 |

例如演示窗口只允许旋转和平移，可单独屏蔽滚轮。需要把滚轮留给外层滚动区时使用 `ignore()`。

```cpp
#include "QChartWidget3D.h"
#include <QWheelEvent>

class OrbitPreview : public QChartWidget3D
{
public:
    using QChartWidget3D::QChartWidget3D;
protected:
    void onWheel(QWheelEvent* e) override { e->ignore(); }
};
```

## 5. 内部实现 · 库作者

### 私有状态

| 成员 | 写入和使用 |
|---|---|
| `std::unique_ptr<QChartProjection3D> m_projection3D` | 构造时建立，替换通过基类检查后接管新对象 |
| `Drag3D m_drag3D = Drag3D::None`、`QPointF m_lastPixel` | 按下时选择 Orbit 或 Pan，移动时计算逻辑像素增量，释放或中止时回到 None |
| `m_plotAreaFitCount`、`m_plotAreaFitChangeCount`、`m_interactionFitCount` | 三个从零开始的 int，分别统计布局适配尝试、实际改变及滚轮触发的镜头适配。友元 `qchart_test::WidgetAccess` 可读写测试计数，不参与业务决策 |

### 内部函数

- `bool acceptsLayer(QChartAbstractLayer*) const override final` 核对 QChartLayer3D 接口，基类另查归属和投影兼容。
- `void endInteraction() override final` 清除拖动模式，避免新层沿用上次按下的位置。
- `void onPlotAreaChanged(const QRectF& newPlotArea) override final` 在已有相机且开启自动适配时，读取已提交的 `plotArea()` 并按 `FitConstraint::FixedFov` 调用 `fitCameraConfig()`。

## 6. 核心运行机制

**挂接与换投影。** 挂接沿用候选层视野盒，首次有效布局可适配镜头。更换投影保留世界视野盒，从新映射反算范围，网格重新判断有效模式。若已知的是 Numeric 盒，使用活动层的 `fitToNumericBounds()` 显式取景。

**拖动与滚轮。** 环绕使用相邻像素差计算偏航和俯仰。平移按视野盒宽高与绘图区宽高之比换算，绘图区无效时跳过。滚轮调用 `dolly()`，盒未变化时结束。盒改变且开启自动适配时才按固定视场角重算镜头，最后请求重绘。

## 7. 相关类与参考文档

[通用挂接与后端](QChartAbstractWidget.md) · [三维层取景](../../src/layers/3d/QChartLayer3D.cpp) · [交互实现](../../src/widgets/QChartWidget3D.cpp) · [三种网格模式](../design/grid_series.md) · [S1 三维销毁与降级](../testing/S1_lifecycle.md)

## 8. 待讨论的问题

**手动镜头切换投影时应保留哪些观察参数？** 现有路径优先保留世界视野盒。若提供按新数据域重新取景的选项，需要区分是否重设姿态、是否覆盖手调距离。可用关闭自动适配、旋转后切换映射的场景比较两种行为。
