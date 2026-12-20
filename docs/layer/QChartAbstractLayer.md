# QChartAbstractLayer

## 1. 类概述

**单活动层版 · 目标参考**　模块 `layers`，头文件 [QChartAbstractLayer.h](../../include/layers/QChartAbstractLayer.h)。继承 `QObject`，抽象类，不可实例化。应用通过共同接口管理二维和三维内容。开发者从 [QChartLayer](QChartLayer.md) 或 [QChartLayer3D](QChartLayer3D.md) 派生。外部派生类无法直接调用抽象层的私有构造函数。

一个 Layer 把按序注册的系列和自有网格放在同一台相机下。Widget 选择活动层、提供唯一投影并调度绘制。Series 生成图元和文字，Layer 收集只读批次，Renderer 负责输出。切换取景组合用不同的层，复用同一份内容可以注册同一个 Series。

## 2. 基本使用

**同一条曲线，两个视图。** 在已有 `QApplication` 的窗口中准备总览和局部视图。曲线由窗口持有，因此移除某一处注册或销毁其中一层都不会删除它。

```cpp
#include "QChartWidget.h"
#include "QLineSeries.h"

bool previewDetail(QWidget& parent)
{
    auto* chart = new QChartWidget(&parent);
    auto* overview = new QChartLayer(chart);
    auto* detail = new QChartLayer(chart);
    auto* trace = new QLineSeries(QStringLiteral("信号"), chart);
    trace->setPoints({{0, 0, 0}, {4, 3, 0}, {8, 1, 0}});

    for (QChartAbstractLayer* layer : {overview, detail}) {
        if (!layer->addSeries(trace)) {
            delete chart;
            return false;
        }
    }
    detail->setViewRect(QRectF(3, 2, 2, 2));
    detail->setGridVisible(true);
    chart->setLayer(overview);
    chart->setLayer(detail);
    if (chart->layer() != detail) {
        delete chart;
        return false;
    }
    chart->show();
    return true;
}
```

调用时传入可见的父窗口。父窗口退出时回收图表及其子对象。实际工具栏可以分别在两个按钮中调用 `setLayer()`。创建候选层不会抢占当前层。`unsetLayer()` 解除活动关系，保留相机、网格配置和成员。若曲线还要服务其他窗口，请把它交给寿命覆盖所有窗口的对象管理。

## 3. 公共接口 · 用户

### 3.1 类型与可观察状态

**dataBounds · 只读范围。** 初始不可用。网格或辅助线在 `dataBoundsChanged()` 后检查 `configuration().dataBounds`，按维度用 `numericRect()` 或 `numericCube()` 读取。解绑或反算失败时不能沿用其他层的结果。地图层未显示时可调整自己的相机，挂接并发布前，普通查询仍返回原视野。

没有公开数据成员。`GridTickRule` 是 `std::function<QVector<qreal>(qreal, qreal, int)>`。三个参数依次为 Numeric 下界、上界和从 0 开始的分量下标。返回值是该分量上的网格位置，单位与输入相同。

| 查询 | 使用场景及有效期 |
|---|---|
| `ChartDimension dimension() const` | 属性面板根据 D2 或 D3 选择视窗编辑器。层的维度终身固定 |
| `LayerConfiguration configuration() const` | 读取本层已发布的相机、范围和扩展块。切层后仍可保存旧值 |
| `LayerConfiguration pendingConfiguration() const` | 检查本层尚未发布的输入。非活动层等到选中才提交 |
| `plotArea()`、`numericRect()`、`numericCube()` | 获取绘图区和已缓存的对应维度范围。不可用时返回空值 |
| `viewChanged()`、`plotAreaChanged()`、`projectionChanged()`、`dataBoundsChanged()`、`extensionChanged(std::type_index)` | 发布后通知依赖本层环境的读者 |
| `const QChartAbstractProjection* projection() const` | 判断是否已有可用映射。仅挂接时借用，未挂接返回空。换投影或解绑后重新查询，不能自行释放 |
| `QList<QChartAbstractSeries*> seriesList() const` | 图例按注册顺序枚举外部系列。返回列表副本，包含隐藏成员，不含自有网格。修改副本不会重排，裸指针不延长对象寿命 |
| `bool isGridVisible() const`、`QColor gridColor() const`、`qreal gridLineWidth() const` | 回显网格设置。初始隐藏，颜色 `#DCDCDC`，线宽 1。可见开关开启时仍须有有效环境才能生成几何 |

### 3.2 管理内容

在 GUI 线程操作。直接构造见两个具体类。挂接要求层的直接 parent 是目标 Widget。**注册不改变 QObject 所有权。**

| 操作 | 使用场景与结果 |
|---|---|
| `bool addSeries(QChartAbstractSeries* series)` | 追加曲线或点云。空指针、线程不同、目标维度不受支持或正在绘制时返回 false。正常重复加入返回 true，顺序不变且不重复订阅。首次加入发出 `invalidated()` |
| `void removeSeries(QChartAbstractSeries* series)` | 从一张图移除共享曲线。撤销本层订阅并通知刷新。未注册或绘制期间调用无效果 |
| `void clearSeries()` | 切换数据集时清空外部成员，保留网格。空列表或绘制期间调用无效果。以层为 parent 的系列仍存活 |
| `~QChartAbstractLayer() override` | 可通过基类指针销毁堆上的候选层。活动层销毁后窗口清空选择。层的 QObject 子对象随之析构，外部持有的系列继续存活 |
| 信号 `void invalidated()` | 通知内容、成员或视窗可能变化。活动窗口据此请求绘制。不能据此断言已完成一帧或某个具体数据点发生变化 |

### 3.3 配置参考网格

| 操作 | 使用场景与结果 |
|---|---|
| `void setGridVisible(bool visible)` | 在总览中隐藏网格，在精读视图中打开。隐藏不丢失配置 |
| `void setGridColor(const QColor& color)` | 配合背景调整线色。建议传入有效颜色，重复设置相同覆盖值不会再次通知 |
| `void setGridLineWidth(qreal width)` | 提高参考线辨识度。有效值下限为 0.5，宽度不改变网格位置 |
| `void setGridTickRule(GridTickRule rule)` | 为不同分量指定间隔。传入 `{}` 恢复默认规则。替换后使网格失效。回调返回空容器表示该分量不提供刻度 |

例如，在每个区间中点加一条参考线。规则按需执行，避免在回调中修改视窗或成员。捕获的对象须在使用期间存活。

```cpp
#include "QChartAbstractLayer.h"

void markMidpoints(QChartAbstractLayer& layer)
{
    layer.setGridTickRule([](qreal lo, qreal hi, int) {
        return QVector<qreal>{(lo + hi) / 2};
    });
    layer.setGridVisible(true);
}
```

网格会过滤非有限和越界值，排序并按容差去重。三维不同模式使用的分量见 [QChartLayer3D](QChartLayer3D.md)。

## 4. 扩展接口 · 开发者

### 可用状态

没有受保护的可写字段。派生类使用 `dimension()`、`configuration()` 和 `seriesList()` 读取状态，在构造时通过公共接口组织成员。构造期间尚未挂接，不能依赖 `projection()`。

通过 `configuration<T>()` 读取已发布的扩展块，通过 `updateConfiguration<T>(edit)` 编辑候选块。派生层自行决定内容缓存从何处失效。

### `virtual bool acceptsProjection(const QChartAbstractProjection& candidate) const`

**protected · 唯一面向派生类的业务覆写点。** 默认接受。Widget 在挂层时传入窗口投影，在活动期间换投影时传入候选投影。应直接检查参数，保持无副作用。返回 false 保留原关系，返回 true 后仍须通过公共校验。不要保存候选地址。

例如，极坐标图层可限制投影，见[二维扩展示例](QChartLayer.md)。开发者自建的系列仍遵守公共注册语义。用户调用 `clearSeries()` 后，特化层可自行重新注册仍存活的系列。若业务要求禁止外部增删，可以用组合提供受限接口。核心不提供改写收集顺序或绕过清理的钩子。

## 5. 内部实现 · 库作者

### 5.1 私有状态

`LayerConfiguration` 只记录固定维度、可空 Numeric 范围及默认空的本层扩展。网格样式和 Series 列表属于内容。层拥有同维 Camera 对象，后者维护自己的配置。局部 Current 与 Pending 同型，Pending 的反算范围不作读取依据。同轮改 A 再选 B，只消费 B 和 B 的相机请求。

| 成员 | 维护责任 |
|---|---|
| `const ChartDimension m_dimension` | 具体分支构造时写入，挂接及成员准入时读取 |
| `ConfigurationState<LayerConfiguration> m_config`、`m_changedBlocks` | 保存已发布的层表、待提交扩展及变更块类型 |
| `m_identity`、`m_area` | 区分层实例并记录当前绘图区 |
| `const QChartAbstractProjection* m_projection = nullptr` | Widget 在提交挂接和替换时写入借用，解绑时清空 |
| `std::unique_ptr<QGridSeries> m_grid` | 构造时创建，读取本层已发布范围。无 QObject parent，不对外提供实例 |
| `QList<QChartAbstractSeries*> m_series` | 初始为空，保存唯一且有序的注册项。删除通知到达后只把地址用作查找键 |
| `QHash<QChartAbstractSeries*, Subscription> m_connections` | 每个注册项对应一对 `QMetaObject::Connection`。`changed` 转发失效，`destroyed` 撤销成员。移除时只断开本层连接 |
| `bool m_rendering = false` | Widget 进入帧时设置，离开时复位。阻止主动更改本层结构 |

### 5.2 内部操作与授权

- `explicit QChartAbstractLayer(ChartDimension dimension, QChartAbstractWidget* parent)` 建立父子关系、配置快照和隐藏网格，把网格失效接入层通知。
- `bool busy() const` 读取结构保护状态。`void unregisterSeries(QChartAbstractSeries* series)` 同时移除订阅和顺序项，调用方负责通知。
- `virtual const QChartAbstractCamera* sceneCamera() const = 0` 由内置维度类以 `final` 返回自有相机。`QChartScene collect(const QRectF& area, const QColor& background) const` 用本帧环境和快照构造场景。
- 友元 `QChartAbstractWidget` 管理挂接、帧保护和收集。`QChartLayer` 和 `QChartLayer3D` 构造基类部分，后者还转发私有网格模式配置。`qchart_test::LayerAccess` 仅供测试核对实例寿命和场景批次。

## 6. 核心运行机制

**从注册到显示。** 首次加入时检查 `supportsDimension()`，然后登记成员和订阅。即使 Series 已有可用快照，也要通知窗口显示它。普通成员失效只转发通知，Layer 不复制每条曲线的脏标记。

**收集期间提前销毁。** 先收集可见网格，再按顺序建立外部成员弱引用列表。逐项检查存活与可见性并取得快照。若一个供应函数销毁另一个成员，跳过失效引用，提交前再剔除来源已消失的批次。结构保护无法阻止外部直接析构对象。

**切层。** 旧层交还投影，仍保有相机。新层通过检查后借用窗口投影。参数读者在关系提交后收到通知。窗口负责安排下一帧，层不主动调用渲染器。

## 7. 相关类与参考文档

- [注册与收集实现](../../src/layers/QChartAbstractLayer.cpp)和[窗口调度](../widgets/QChartAbstractWidget.md)说明谁提交场景。
- [生命周期](../design/object_lifecycle_contract.md)与[失效契约](../design/invalidation_contract.md)说明共享、删除和补绘。
- [S1](../testing/S1_lifecycle.md) 中 W24、W38、W39、W46 分别检查维度拒绝、共享、网格保留和收集期间销毁。

## 8. 待讨论的问题

**是否增加显式重排接口？** 移除再加入可将成员移至末尾，但会重建订阅。若图例支持频繁拖动排序，可考虑仅移动顺序项。应以多层共享场景验证其他层顺序和订阅次数不变。


相对平移与尚未求值的 Numeric 目标并存时，如何展示操作顺序？需对照先平移和后平移。
