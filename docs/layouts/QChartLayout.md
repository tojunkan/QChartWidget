# QChartLayout

## 1. 类概述

**目标参考 · 布局接口尚未落地**　模块 `layouts`，拟用头文件 `QChartLayout.h`。每个 [QChartAbstractWidget](../widgets/QChartAbstractWidget.md) 管理一个常驻图表布局。CPU 与 GL 共用同一份几何结果。以下以直接继承 `QLayout` 的方案说明 Qt 协作，是否保留独立 Qt 适配器仍可调整。

布局汇总窗口尺寸、基础边距、轴占位和开发者申请的空间，给出唯一的 `plotArea`。标题、边框轴等可以分得各自的矩形，无需各自创建一个 Qt 布局。相机和渲染器只读取所需矩形。应用不替换布局、不直接指定中心区域。

## 2. 基本使用

**目标示例**　给任意图表设置左右各 24、上下各 12 个逻辑像素的基础留白。布局由 Widget 创建和释放。

```cpp
#include "QChartAbstractWidget.h"
#include "QChartLayout.h"

void configurePage(QChartAbstractWidget& chart)
{
    chart.chartLayout()->setContentsMargins(24, 12, 24, 12);
}
```

需要在布局生效后定位外部标尺时，监听 Widget 的 `plotAreaChanged`。若立即读取 `plotArea()`，得到的可能仍是上次布局结果。首次有效布局前应允许空矩形。

## 3. 公共接口 · 用户

### 可观察状态

下面的签名采用 Qt 整数边距方案。整数单位是逻辑像素。应用通过 `chartLayout()` 借用当前布局，修改参数后由库协调计算与绘制。

| 目标签名 | 示例与边界 |
|---|---|
| `QMargins contentsMargins() const` | 在页面设置对话框回显基础留白。这里不包含轴宽度和扩展占位 |
| `QRectF plotArea() const` | 查询场景绘图区，坐标相对父 Widget。`widget->plotArea()` 返回同一结果，GL 子控件采用对应的整数几何 |
| `void setContentsMargins(int left, int top, int right, int bottom)` | 给报表留出固定空白。使用非负值，参数顺序为左、上、右、下。更改后重新布局 |
| `void setContentsMargins(const QMargins& margins)` | 将统一的页面配置应用于多个图表。各图的轴占位仍按自身内容计算 |

基础边距表达用户意图，实际占位还受可用空间约束。窗口过小时读取最终矩形判断可用区域，不要从设置值自行推算相机尺寸。

## 4. 扩展接口 · 开发者

当前目标不开放布局替换和任意中心矩形写入。开发者在自己的 Widget 子类中使用以下入口。

- `QMarginsF additionalMargins() const override` 只测量自身新增的内容，基础留白和轴占位由布局统一计入。
- `void requestLayout()` 在测量输入变化后安排重算。不得在测量函数中反复调用。
- `void scheduleRepaint()` 只请求刷新已有区域，例如标题颜色变化。
- `void drawExternalContent(QPainter& painter) override` 在外部留白内绘制。保存画笔状态，保留所需的父类内容。

### 示例：顶部单行标题

**目标示例**　字体固定时，标题从空变为非空才需要新增高度。替换一行文字时只重绘。绘制时限制可用高度，避免标题侵入中心绘图区。

```cpp
#include "QChartWidget.h"
#include "QChartLayout.h"
#include <QPainter>

class TitledChart : public QChartWidget
{
public:
    using QChartWidget::QChartWidget;

    void setTitle(const QString& text)
    {
        if (text == m_title) return;
        const bool resizeBand = text.isEmpty() != m_title.isEmpty();
        m_title = text;
        if (resizeBand) requestLayout();
        else scheduleRepaint();
    }

protected:
    QMarginsF additionalMargins() const override
    {
        const qreal h = m_title.isEmpty() ? 0 : fontMetrics().height() + 8;
        return QMarginsF(0, h, 0, 0);
    }

    void drawExternalContent(QPainter& painter) override
    {
        QChartWidget::drawExternalContent(painter);
        const QRectF plot = plotArea();
        if (m_title.isEmpty() || !plot.isValid()) return;
        const qreal y = chartLayout()->contentsMargins().top();
        const qreal h = qMin(additionalMargins().top(), plot.top() - y);
        if (h <= 0) return;
        const QRectF band(plot.left(), y, plot.width(), h);
        painter.save();
        painter.setClipRect(band, Qt::IntersectClip);
        painter.drawText(band, Qt::AlignCenter | Qt::TextSingleLine, m_title);
        painter.restore();
    }

private:
    QString m_title;
};
```

本例假设顶部只有标题，X 轴位于底部。支持顶部多组件时应由布局分配各自区域，避免多个扩展自行从同一个位置开始绘制。组件通过 `sizeHint()` 申报需求、同侧排序与压缩优先级属于后续设计，目前不承诺通用组件注册 API。

## 5. 内部实现 · 库作者

### 状态与所有权

| 状态 | 写入、消费与释放 |
|---|---|
| 基础边距 | 统一由布局持有，沿用图表每边 20 个逻辑像素的默认配置。采用 Qt contentsMargins 时应显式设置，避免意外继承平台默认值 |
| `QRectF m_plotArea` | 初始为空。每轮几何计算完成后提交，Widget、Camera 与 Scene 读取相同结果。外部不能写入 |
| `QWidget* m_host`，初始为空 | 对 GL 子控件的借用。切换回 CPU 或退出前摘除；无宿主时仍计算图表布局 |
| `QLayoutItem* m_item`，初始为空 | 仅包装宿主。布局拥有该项，移除时释放包装，不删除由 Widget 管理的宿主 |
| `int m_applyCount`、`m_skipCount` | 均从 0 开始，分别统计几何写入和跳过次数，不能作为是否需要计算图表布局的依据 |

### 图表计算和宿主协作

| 库内操作 | 职责 |
|---|---|
| 构造与析构 | 随图表安装一个布局。退出前撤销宿主事件过滤器、清理仍持有的布局项 |
| `calculatePlotArea`（内部计算职责） | 从可用矩形、当前字体、完整轴组和扩展需求得到中心矩形。不在计算中调整相机或提交绘制 |
| `void setHost(QWidget* host)`、`QWidget* host() const` | 绑定、查询或移除宿主。更换时先清旧项与过滤器，重复传入同一对象不重复安装 |
| `bool eventFilter(QObject* watched, QEvent* event) override` | 宿主从隐藏变为可见时请求布局，补上此前跳过的几何写入。事件继续交给正常处理路径 |
| `int applyCount() const`、`int skipCount() const`、`void resetCounters()` | 测试几何不变时是否避免重复设置。复位不影响布局结果 |

### Qt 布局接口

下列覆写用于满足布局系统的协议。即使 Qt 基类公开某些操作，应用也不应通过它们插入任意控件或取走宿主。若需要在类型层面限制这些操作，可以只对应用暴露配置与查询接口。

| 签名 | 使用边界 |
|---|---|
| `void setGeometry(const QRect& rect) override` | 从 Qt 给予的可用区域开始布局。先计算图表矩形，再决定是否写入子控件几何。无宿主、不可见或几何相同时只跳过宿主写入 |
| `QSize sizeHint() const override`、`QSize minimumSize() const override` | 向外层布局表达图表期望尺寸与最低需求。不能将宿主当前尺寸反复累加为新的需求 |
| `void addItem(QLayoutItem* item) override` | 内部登记宿主包装项。普通图表区域只保存几何，不为每个 QRectF 建立控件项 |
| `int count() const override`、`QLayoutItem* itemAt(int index) const override` | 枚举宿主项。无项时计数为 0，有项时为 1，非法索引返回空 |
| `QLayoutItem* takeAt(int index) override` | 解绑时移交包装项，由取出方释放。索引无效时返回空 |

## 6. 核心运行机制

### 6.1 从可用区域到绘图区

假设可用区域为 800 × 600，四边基础边距各 20，左轴宽 60，底轴高 40，标题额外申请顶部 32。以完整可用矩形为起点。

```text
左 = 20 + 60       右 = 20
上 = 20 + 32       下 = 20 + 40
plotArea = QRectF(80, 52, 700, 488)
```

若计算起点已经扣过 Qt 的 contentsMargins，后续只扣轴和扩展占位。基础边距只能计入一次。空间不足时先保护中心区域，按方向压缩可压缩的留白。现有每边最小绘制长度 40 可作为回归基准。可用尺寸本身不足时不得产生负宽高，无法绘制时延后适配。

### 6.2 失效、提交与相机适配

1. 窗口大小、基础留白、字体、轴占位或扩展测量输入变化时，请求布局。多次变化可以合并。
2. 布局按最新输入测量并提交结果。矩形实际改变时由 Widget 发布 `plotAreaChanged`。独立的首次适配标记保证同尺寸换层也能适配。
3. GL 模式下把最终矩形转换为子控件几何，在 Qt 布局阶段应用。不要在父控件绘制回调内调整 GL 子控件尺寸。
4. Widget 用有效结果驱动维度分支适配，将快照交给场景与相机。无有效尺寸时保留待办，等待下一次有效布局。

只有样式颜色改变时无需重新测量。仅宿主重新显示时需要检查几何，即使矩形没有改变，也不能依赖 `plotAreaChanged` 再发一次。

## 7. 相关文档

[Widget 对外接口](../widgets/QChartAbstractWidget.md) · [GlPlotWidget 坐标换算](../widgets/GlPlotWidget.md) · [布局失效与首次适配](../design/invalidation_contract.md)

## 8. 待讨论的问题

**Qt 布局的职责。** 直接继承 QLayout 可合并计算和宿主定位。另设适配器可以隔离 Qt 的可写布局接口，代价是需要同步两份几何状态。用无宿主、隐藏恢复和同步抓图验证布局时序，再决定是否移除 Widget 的 `m_layoutDirty`。

**空间不足。** 按比例压缩留白实现简单，按优先级压缩则能优先保留关键刻度。标题、图例和多根同侧轴共存时，还需明确排序、最小绘图区和裁剪策略。

## 9. 实现差异与待办事项（临时）

- 现有 [QChartPlotAreaLayout.h](../../include/layouts/QChartPlotAreaLayout.h) 和 [实现](../../src/layouts/QChartPlotAreaLayout.cpp) 只负责应用几何。现有构造 `QChartPlotAreaLayout(QWidget* host, QWidget* parent = nullptr)` 与 `setPlotArea(const QRect&)` 接收外部结果，`setGeometry()` 忽略传入区域。目标取消外部写入最终矩形的路径。
- 当前使用 Widget 的 `setMargins()`、`marginLeft()`、`marginTop()`、`marginRight()`、`marginBottom()`。迁移后由布局统一保存基础边距。`chartLayout()`、`additionalMargins()` 与 `requestLayout()` 为目标入口。
- 现有 `relayout()` 在父控件绘制准备阶段执行，GL 初始化和首次 resize 另有几何预计算。合并前先验证纯 CPU、首次显示、隐藏恢复、同步抓图、同尺寸换层和不同 DPR。
