# QChartWidget3D

## 1. 类概述

**目标参考 · 三维分支**　模块 `widgets`，头文件 [QChartWidget3D.h](../../include/core/QChartWidget3D.h)。直接继承 [QChartAbstractWidget](QChartAbstractWidget.md)。可实例化、可派生，与 [QChartWidget](QChartWidget.md) 共享容器接口。二维的窗口矩形和边框轴接口不适用于本类。

本类提供三轴范围、三维投影、相机取景和轨道交互。绘制后端独立选择，三维图表也可以使用 QPainter。

## 2. 基本使用

默认层和三根数值轴在构造时就绪，可以直接添加三维系列。

```cpp
#include "QChartWidget3D.h"
#include "QChartScatterSeries3D.h"

QChartWidget3D* makeCloud(QWidget* parent)
{
    auto* chart = new QChartWidget3D(parent);
    auto* layer = chart->layer3D();
    auto* cloud = new QChartScatterSeries3D(QStringLiteral("采样点"), layer);
    cloud->append(1.0, 2.0, 3.0);
    cloud->append(4.0, 3.0, 2.0);
    layer->addSeries(cloud);
    chart->setDataBounds3D(QVector3D(0, 0, 0), QVector3D(5, 5, 5));
    return chart;
}
```

将返回值加入父窗口布局。图表拥有默认层和轴，示例中的层拥有系列。更换活动层后，默认层仍随图表存活。`unsetLayer()` 后不会自动选回默认层，需要用保存的有效层指针重新挂接。

## 3. 公共接口 · 用户

### 3.1 可观察状态

| 签名 | 场景与寿命 |
|---|---|
| `QChartLayer3D* layer3D() const` | 向活动层添加内容。查询与 `layer()` 指向同一对象，无选择时为空 |
| `QChartAxis* axisX3D() const`、`axisY3D() const`、`axisZ3D() const` | 调整指定方向的标题、范围或刻度。缺任一必要轴时三者均为空，此时层仍可查询 |
| `QChartCamera3D* camera3D()`、`const QChartCamera3D* camera3D() const` | 调整姿态或只读检查镜头。相机归层持有，无层时为空。换层后重新查询 |
| `const QChartProjection3D* projection3D() const`、`const QChartAbstractProjection* projection() const override final` | 三维算法和通用面板分别借用同一映射。后者为目标公开接口 |
| `QCube dataBounds3D() const` | 查询三轴 Numeric 范围，要求轴组完整。无层返回默认构造的盒 |
| `QCube viewCube() const` | 取得相机的世界空间视野盒。无相机时返回默认构造的盒。视野盒不包含观察姿态 |
| `QChartLayer3D::GridMode gridMode3D() const` | 菜单回显当前网格模式。无层时返回 `FaceLine`，不可据此判断是否挂接 |

### 3.2 创建、配置和取景

| 签名 | 用法与副作用 |
|---|---|
| `explicit QChartWidget3D(QWidget* parent = nullptr)` | 创建 D3 容器、直角投影、三根范围为 0～10 的数值轴和活动层。每轴初始 5 个主刻度 |
| `~QChartWidget3D() override` | 先解除活动绑定，再释放三维投影和继承的后端资源 |
| `void setDataBounds3D(const QCube& box)`、`void setDataBounds3D(const QVector3D& dataMin, const QVector3D& dataMax)` | 按已知数据域设置三轴范围。提供有效盒或两个有序角点。无完整轴组或无效盒时不提交。写入完成后调用 `fitWorld()` |
| `void clearDataBounds3D()` | 把三轴恢复为 0～10，并按自动适配策略取景。系列保持不变 |
| `void setProjection3D(std::unique_ptr<QChartProjection3D> proj)` | 将新投影交给 Widget。替换时保留世界视野盒，反算数值域，重建依赖投影的网格并使系列派生几何失效。拒绝空投影和绘制期替换 |
| `void setGridMode3D(QChartLayer3D::GridMode m)` | 为当前层选择 `Box`、`FaceLine` 或 `Lattice`。无层时不保存预设。非恒等投影下应优先选择适合曲网格的模式 |
| `void fitWorld()` | 自动适配开启时从数据盒重新取景并恢复默认观察方向。手动模式下保留用户镜头。仅改变窗口尺寸时不需要主动调用 |
| `void setViewCube(const QCube& box)` | 恢复有效的世界视野盒，并重设近远裁剪面。相机变化会触发轴同步。无相机时无操作 |
| `QPointF worldToPixel(const QVector3D& w) const` | 把世界点投到父 Widget 逻辑像素，无相机时返回 NaN 坐标。该结果不提供深度或遮挡判定 |

### 3.3 复用默认手势的换算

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

| 字段 | 写入与寿命 |
|---|---|
| `std::unique_ptr<QChartProjection3D> m_projection3D` | 初始持有 `QCartesianProjection3D`。替换前更新活动场景的借用，解绑撤销借用 |
| `bool m_cameraTriggered = false` | 批量写三轴或按数据盒适配时暂时抑制反馈，防止部分更新或留白反写 |
| `Drag3D m_drag3D = Drag3D::None`、`QPointF m_lastPixel` | 按下时进入 `Orbit` 或 `Pan`，移动时消费上次位置，结束时恢复 `None` |
| `int m_plotAreaFitCount`、`m_plotAreaFitChangeCount`、`m_interactionFitCount` | 初值均为 0，依次统计布局解算、确实改变镜头的布局解算、交互解算。仅供诊断，不决定是否适配 |

### 内部函数

- `Attachment prepareAttachment(QChartAbstractLayer* candidate) override final` 验证三维分支、轴辅助对象、数据盒和投影后的视野盒。提交时注入投影，连接视野与轴变化并设置初始盒。
- `void updateAxes(const QCube& viewCube)` 先确认完整挂接与有效逆算结果，再在反馈保护内写三轴范围。
- `void onPlotAreaChanged(const QRectF& newPlotArea) override final` 按新宽高比调整自动镜头。窗口尺寸变化保留观察姿态。
- `void endInteraction() override final` 停止环绕或平移，禁止旧起点影响下一层。
- 诊断查询 `int plotAreaFitCount() const`、`int plotAreaFitChangeCount() const`、`int interactionFitCount() const` 配合 `void resetDriveCounters()` 使用。测试前归零，用于区分“解算后值未变”和“未执行解算”。

## 6. 核心运行机制

| 触发 | 计算路径 | 应保留的状态 |
|---|---|---|
| 首次挂接或换层 | 目标三轴 → 数据盒 → `computeViewCube()` → 相机 → 有效布局后适配 | 目标层的轴语义，不读取旧层视野 |
| `fitWorld()` | 数据盒投影到世界空间，每侧增加相应边长 6% 的留白，按固定视场角适配并恢复约 45° 偏航、30° 俯仰 | 不把留白写回数据域 |
| 调整窗口 | 使用新的绘图区比例解算相机距离及裁剪面 | 视野锚点和用户旋转姿态 |
| 滚轮推拉 | 调整视野盒，按需解算镜头，反算三轴范围 | 用户姿态 |
| 切换投影 | 原世界视野盒 → 新映射的 `computeDataBounds()` → 三轴 | 世界视野盒 |

因此若希望用户旋转后仍保持观察角度，窗口缩放时不要手动调用 `fitWorld()`。

## 7. 相关文档

[通用挂接与后端](QChartAbstractWidget.md) · [GL 宿主](GlPlotWidget.md) · [S1 三维销毁与降级](../testing/S1_widget_lifecycle.md)

## 8. 实现差异与验收（临时）

[当前实现](../../src/core/QChartWidget3D.cpp)的通用 `projection()` 为 private，诊断计数接口仍公开。调整权限时保留等价观测能力。校验自动与手动镜头、同尺寸重挂、缺轴停用及 W13、W14、W28。S1 不覆盖所有三维镜头参数和投影几何。
