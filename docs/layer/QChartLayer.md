# QChartLayer

## 1. 类概述

**单活动层版 · 二维分支**　模块 `layers`，头文件 [QChartLayer.h](../../include/layers/2d/QChartLayer.h)。公开继承 [QChartAbstractLayer](QChartAbstractLayer.md)，可实例化和继续派生。与 [QChartWidget](../widgets/QChartWidget.md) 配合使用。

每个二维层保存自己的 Cartesian 观察矩形。需要分别记住两段时间窗口时，可以给同一条曲线创建两个层。需要同时显示多条共用视窗的曲线时，把它们加入同一个层即可。

## 2. 基本使用

**按采样范围显示波形。** 在已有 `QApplication` 的窗口内，先挂层取得映射，再按 Numeric 数据范围取景。示例要求绘图区完整显示给定矩形，允许横纵比例不同。

```cpp
#include "QChartWidget.h"
#include "QLineSeries.h"

QChartWidget* makeWaveform(QWidget& parent)
{
    auto* chart = new QChartWidget(&parent);
    auto* layer = new QChartLayer(chart);
    auto* wave = new QLineSeries(QStringLiteral("电压"), layer);
    wave->setPoints({{0, 0, 0}, {1, 1, 0}, {2, -1, 0}, {3, 0, 0}});
    layer->camera()->setFitMode(ViewRectFitMode::Stretch);
    layer->setGridVisible(true);
    chart->setLayer(layer);
    if (!layer->addSeries(wave) ||
        !layer->fitToNumericBounds(QRectF(0, -1.2, 3, 2.4))) {
        delete chart;
        return nullptr;
    }
    return chart;
}
```

将非空返回值加入父窗口布局。图表拥有层，层通过构造时的 parent 拥有波形。若要保留此次观察位置，用 `viewRect()` 保存书签，随后用 `setViewRect()` 恢复。只想临时隐藏波形时调用系列的 `setVisible(false)`，不必解除挂接。

## 3. 公共接口 · 用户

### 3.1 可观察状态

本类无新增公开字段。维度固定为 D2，默认相机窗口为 `QRectF(0, 0, 10, 10)`。成员、网格和参数入口见[基类第 3 章](QChartAbstractLayer.md)。

| 查询 | 何时使用 |
|---|---|
| `QChartCamera* camera()`、`const QChartCamera* camera() const` | 调整适配策略或读取镜头状态。指针借用至层析构，解绑期间仍有效，不能删除或转移所有权 |
| `QRectF viewRect() const` | 读取投影后的 View 空间矩形。保存视图书签、比较平移前后位置时使用。未挂接也可读 |
| `QRectF dataBounds() const` | 以当前投影反算 Numeric 包围范围，供标尺或辅助线取值。无二维投影时返回空矩形。它不统计各系列的数据极值 |

### 3.2 构造与取景

| 操作 | 场景、条件及结果 |
|---|---|
| `explicit QChartLayer(QChartWidget* parent)` | 为指定窗口创建候选层。构造不选择活动层，必须由该窗口显式 `setLayer()`。空 parent 的候选无法通过挂接检查 |
| `~QChartLayer() override`（隐式） | 由父窗口统一回收，或提前销毁堆上的候选层。外部持有的曲线可继续供其他层使用 |
| `void setViewRect(const QRectF& view)` | 在挂接前预设或恢复 Cartesian 窗口。传入有限坐标和正宽高。`!view.isValid()` 时忽略，相同矩形不重复通知。无需投影 |
| `bool fitToNumericBounds(const QRectF& bounds)` | 已知时间与振幅区间时请求取景。缺少二维投影、输入矩形无效、映射结果无效或其位置及尺寸非有限时返回 false，保留原窗口。成功提交后返回 true，绘制仍由窗口调度 |

矩形的 `top()` 和 `bottom()` 表示数值端点。鼠标位置是父控件逻辑像素，应先通过窗口的 `pixelToCartesian()` 转入 View 空间。非直角映射下还需逆投影才能读出 Numeric 值。

## 4. 扩展接口 · 开发者

本类不新增 protected 字段或虚函数。可使用 `camera()`、`parameters()` 及基类注册接口组合内容，覆写 `acceptsProjection()` 限制映射。构造时可以配置相机，但要等挂接成功后再进行依赖投影的取景。

**极坐标方向图。** 开发者把角度和半径组织成折线，并负责恢复被调用方清空的内部成员。下面用弱引用处理曲线被提前删除的情形。

```cpp
#include "QChartWidget.h"
#include "QPolarProjection.h"
#include "QLineSeries.h"
#include <QPointer>

class DirectionLayer final : public QChartLayer
{
public:
    explicit DirectionLayer(QChartWidget* host) : QChartLayer(host)
    {
        setGridVisible(true);
    }

    bool setProfile(const QVector<QVector3D>& angleRadius)
    {
        if (!m_profile)
            m_profile = new QLineSeries(QStringLiteral("方向图"), this);
        if (!addSeries(m_profile.data()))
            return false;
        m_profile->setPoints(angleRadius);
        return true;
    }

protected:
    bool acceptsProjection(const QChartAbstractProjection& p) const override
    {
        return dynamic_cast<const QPolarProjection*>(&p) != nullptr;
    }

private:
    QPointer<QLineSeries> m_profile;
};
```

宿主可在空挂时调用 `chart.setProjection(std::make_unique<QPolarProjection>())`，再挂接方向图层。若宿主仍使用直角投影，挂接被拒绝。用户随后调用 `clearSeries()` 会解除曲线注册。下一次 `setProfile()` 使用幂等注册恢复显示，不改变公共清空语义。

## 5. 内部实现 · 库作者

**私有状态。** `QChartCamera m_camera` 是值成员，初始适配策略为 `ViewRectFitMode::Preserve`。它持有观察矩形。层借用窗口的投影，查询范围时即时组合二者，无需维护另一份可写范围。

**内部操作。** 构造时向基类传入 `ChartDimension::D2`，将相机 `viewChanged` 分别接至层参数的 `viewChanged` 和层的 `invalidated`。前者通知依赖视窗的内容，后者使活动窗口有机会提交新帧。`const QChartAbstractCamera* sceneCamera() const final` 仅供基类收集时借用同一相机，派生类不能替换此入口。

## 6. 核心运行机制

1. **从数据取景。** `fitToNumericBounds()` 取得 `QChartProjection`，用 `computeViewRect()` 求观察矩形。校验通过后交给 `setViewRect()`。随后有效布局可能按相机策略调整宽高。
2. **从视窗读数。** 平移、缩放后，`dataBounds()` 通过 `computeDataBounds(viewRect())` 反算范围。非线性映射的包围矩形会丢失几何信息，禁止将每次反算结果自动用作下一次取景请求。
3. **换层与恢复。** 卸下后仍可直接改变相机。此时按 Numeric 取景会失败。重挂后使用本层保存的观察矩形，窗口根据绘图区适配。二维网格固定一个分量、遍历另一个分量，极坐标下可得到圆弧和径向线。

## 7. 相关类与参考文档

- [二维层实现](../../src/layers/2d/QChartLayer.cpp)与[相机接口](../../include/cameras/QChartCamera.h)说明矩形适配。
- [二维 Widget](../widgets/QChartWidget.md)说明交互和像素换算。[网格定义](../design/grid_series.md)说明刻度位置如何生成路径。
- [挂接测试](../../Test/unit/tests/lifecycle/test_widget_lifecycle.cpp)中的 W36、W37 验证映射拒绝与参数来源。[网格测试](../../Test/unit/tests/test_grid_series.cpp)验证未挂接状态和两族网格线。

## 8. 待讨论的问题

**是否需要延后执行 Numeric 取景？** 当前要求先挂接，失败可立即识别。若允许在构造阶段保存取景意图，需要决定挂接前再次修改相机或替换投影时谁优先。可用先预设范围、再恢复书签的场景检验是否值得引入待办状态。
