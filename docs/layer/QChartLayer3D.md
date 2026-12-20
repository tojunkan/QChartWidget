# QChartLayer3D

## 1. 类概述

**单活动层版 · 三维分支**　模块 `layers`，头文件 [QChartLayer3D.h](../../include/layers/3d/QChartLayer3D.h)。公开继承 [QChartAbstractLayer](QChartAbstractLayer.md)，可实例化和继续派生。配合 [QChartWidget3D](../widgets/QChartWidget3D.md) 使用。

三维层保存独立相机，组织点云、曲面等内容，并决定参考网格的生成方式。Widget 提供投影、绘图区与交互。需要切换观察对象但保留各自的镜头和网格时，为每组内容创建一个候选层。

## 2. 基本使用

**为样本点云显示外框。** 下例使用默认三维直角投影，指定世界视野盒，并把 Box 设为该层的网格模式。

```cpp
#include "QChartWidget3D.h"
#include "QScatterSeries.h"

QChartWidget3D* makeSampleVolume(QWidget& parent)
{
    auto* chart = new QChartWidget3D(&parent);
    auto* layer = new QChartLayer3D(chart);
    auto* cloud = new QScatterSeries(QStringLiteral("样本"), layer);
    cloud->append(QVector3D(-1, 0, 2));
    cloud->append(QVector3D(3, 1, 4));
    layer->setGridMode(QChartLayer3D::GridMode::Box);
    layer->setGridVisible(true);
    layer->setViewCube(QCube(QVector3D(-2, -2, -2), QVector3D(6, 6, 6)));
    chart->setLayer(layer);
    if (chart->layer3D() != layer || !layer->addSeries(cloud)) {
        delete chart;
        return nullptr;
    }
    return chart;
}
```

在已有 `QApplication` 的父窗口中调用，将非空返回值放入布局。父窗口回收图表，图表回收层，层回收相机、网格及以它为 parent 的点云。用户清空外部系列后仍能看到网格。如需隐藏参考几何，调用 `setGridVisible(false)`。

## 3. 公共接口 · 用户

### 3.1 类型与可观察状态

`enum class GridMode { Box, FaceLine, Lattice }` 选择三维网格的组织方式。默认请求 FaceLine，网格初始隐藏。模式与可见性独立。以下定义均在 Numeric 空间中成立，映射后路径可以弯曲。

| 模式 | 适用场景 | 几何规则 |
|---|---|---|
| `Box` | 用外框估计直角坐标点云的范围 | 十二条棱和第三分量下界处的两族底面线。只在投影报告恒等映射时生效 |
| `FaceLine` | 在球坐标中观察固定半径的球面及一条径向线 | 固定第三分量的算术中点生成面，固定前两分量各自的算术中点生成穿面线 |
| `Lattice` | 在体数据内部对照三个方向的位置 | 固定两个分量于各自刻度集合的组合，沿剩余分量生成曲线。刻度过密时应先减少刻度数量 |

| 查询 | 使用场景与寿命 |
|---|---|
| `GridMode gridMode() const` | 设置面板回显用户请求的模式，投影回退不改写此值 |
| `GridMode effectiveGridMode() const` | 解释当前采用的模式。请求 Box 时，投影为空或非恒等映射均返回 FaceLine。无投影时实际不生成图元 |
| `QChartCamera3D* camera3D()`、`const QChartCamera3D* camera3D() const` | 配置自动适配、读取镜头或执行环绕。借用到层析构，解绑后仍然有效，不能删除 |
| `QCube viewCube() const` | 读取 View 空间的世界视野盒，适合保存观察区域。完整镜头书签还需另存姿态等相机参数 |
| `QCube dataBounds() const` | 当前投影从视野盒反算的 Numeric 包围盒。未挂接时返回默认无效盒。窗口对应查询名为 `dataBounds3D()` |

### 3.2 创建与调整

| 操作 | 使用条件和效果 |
|---|---|
| `explicit QChartLayer3D(QChartWidget3D* parent)` | 构造 D3 候选层。指定目标窗口为直接 parent，随后由窗口显式选择 |
| `~QChartLayer3D() override`（隐式） | 可提前销毁堆上的候选层。活动层销毁时 Widget 清空选择，其他层继续保留各自的相机 |
| `void setGridMode(GridMode mode)` | 可在挂接前配置。相同值不重复置脏，改变模式使网格结果失效，不自动打开显示 |
| `void setViewCube(const QCube& view)` | 已知世界坐标范围时直接设置，无需投影。无效盒不提交。自动模式尝试按父窗口绘图区适配，手动模式重设近远裁剪面 |
| `bool fitToNumericBounds(const QCube& bounds)` | 已知三个 Numeric 分量范围时调用。要求有三维投影、输入盒和映射结果均有效。失败返回 false，保留原盒。成功表示已提交视野盒，不保证布局或渲染完成 |

输入宜使用有限、有序的角点。`QCube::isValid()` 允许某一维跨度为零，不能据此保证三维体积或可见面积非零。跨维数据仍遵循[维度准入和分量适配](../design/design_base_derived.md)。例如，以半径为第三分量的球坐标需要输入方提供合适的半径。

## 4. 扩展接口 · 开发者

本类不新增 protected 字段或虚函数。可以用 `camera3D()` 配置镜头，用基类 `setGridTickRule()` 定制每个分量的取值。需要强制限制投影时才覆写 `acceptsProjection()`。

**固定比较尺度的实验样本层。** 若报告要求直角外框始终成立，可主动拒绝非恒等投影，避免普通 Box 的自动回退。每维取三个位置以便比较多个样本。

```cpp
#include "QChartWidget3D.h"

class SampleBoxLayer final : public QChartLayer3D
{
public:
    explicit SampleBoxLayer(QChartWidget3D* host) : QChartLayer3D(host)
    {
        setGridMode(GridMode::Box);
        setGridVisible(true);
        setGridTickRule([](qreal lo, qreal hi, int) {
            return QVector<qreal>{lo, (lo + hi) / 2, hi};
        });
    }

protected:
    bool acceptsProjection(const QChartAbstractProjection& p) const override
    {
        return p.isIdentityMapping();
    }
};
```

限制覆盖挂层和换投影两条入口。它只约束映射，调用者仍可调整网格或清空成员。若只想优先显示 Box，同时允许切到球面，使用普通三维层即可。

## 5. 内部实现 · 库作者

**私有状态。** `QChartCamera3D m_camera` 是值成员，初始视野盒为 `(0,0,0)` 至 `(10,10,10)`，默认开启自动适配。请求模式由基类私有网格保存，三维层不再复制一份模式字段。有效模式随当前投影查询。

**内部入口。** 构造时传入 `ChartDimension::D3`。相机请求保留在候选状态，活动层由窗口在帧首统一提交。发布后再通知视野变化。`const QChartAbstractCamera* sceneCamera() const final` 为场景提供同一相机。基类授予本类友元访问权，三个模式方法转发给网格，派生类只能使用公开配置接口。

## 6. 核心运行机制

**从数据盒取景。** 层取得 `QChartProjection3D`，调用 `computeViewCube(bounds.min, bounds.max)`。得到有效盒后进入 `setViewCube()`。相机开启自动适配时使用父窗口当前的 `plotArea()`，若首次布局尚未完成，由窗口在有效布局到来时再次驱动镜头适配。

**Box 回退与恢复。** 例如请求 Box 后从直角投影切到球面。参数入口转发投影变化，网格清除旧的告警标记并失效。真正收集可见网格时才对非恒等映射发出警告并生成 FaceLine，单独查询模式不告警。切回恒等映射后恢复 Box。解绑期间保留请求，暂停生成几何。

**刻度与采样。** Box 的底面使用第 0、1 维刻度，Lattice 使用全部三维。FaceLine 的曲面由投影采样提示决定行列数，每个方向至少两个采样点，穿面线连接第三维两端。自定义刻度规则不会移动中值面。可用 `[-2,6]` 验证固定值为 2，即使范围包含零也一样。

## 7. 相关类与参考文档

- [基类](QChartAbstractLayer.md)说明系列注册和网格样式。[三维 Widget](../widgets/QChartWidget3D.md)说明投影替换与轨道交互。
- [三维层实现](../../src/layers/3d/QChartLayer3D.cpp)和[网格实现](../../src/series/QGridSeries.cpp)分别负责取景与几何生成。
- [网格数学定义](../design/grid_series.md)与[几何测试](../../Test/unit/tests/test_grid_series.cpp)可对照三种模式。[S1](../testing/S1_lifecycle.md)的 W12、W13、W38 检查释放、换层恢复及跨维共享。

## 8. 待讨论的问题

**高密度晶格怎样控制成本？** 三个方向各有 N 个刻度时，裁剪前会产生 3N² 条曲线。保留所有指定刻度可保证逐项对照，按显示尺度降密度可减少遮挡与生成成本。应比较不同投影下的可读性，并明确能否省略用户显式指定的刻度。
