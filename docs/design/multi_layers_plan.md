# 多图层共用轴 · 方案记录

> 状态：**讨论记录，未实施**（2026-12-10）。本文只记录「单 widget 多 layer 共用两根轴」这条路的现状障碍、已排除的方案与候选约束，**不含实施计划**。
> 约定：标「现状」的段落描述**当前代码**（可按行号核对）；标「候选」的是尚未决定的方案；标「已排除」的是讨论中否掉的方向及理由。
> 范围：**仅 2D**。3D 的多图层不在本文范围。
> 维护规则：**代码是事实来源**。本文引用的行号若与代码不符，以代码为准并回来改本文。

---

## 1. 背景与起因

最初的设想是「单 widget 配多 layer 并共用轴」。落地时发现 camera 不支持这一点，互动（平移/缩放）一旦发生，轴的范围就不好确定，于是多图层与双 Y 被移出范围，现行代码是**单层**。

现在重新评估这条路，先把当初的两个障碍写清楚。

### 1.1 障碍一：轴的范围由 Cartesian 窗口反算

数值侧（Numeric）与视图侧（View Cartesian）之间需要一个**窗口**做缓冲。当前链路是：

```
相机 viewRect（Cartesian）
  → QChartLayer 转发 viewChanged
  → QChartWidget::updateAxes(viewRect)
  → m_projection->computeDataBounds(viewRect)   // 非恒等投影这里是采样
  → 写两根轴的 setRange
```

对应 [src/core/QChartWidget.cpp:252](../../src/core/QChartWidget.cpp#L252) 与 [src/core/QChartWidget.cpp:386](../../src/core/QChartWidget.cpp#L386)。

反向（数值侧驱动）同样存在：`axis rangeChanged → onAxisRangeChanged → computeViewRect(dataBounds) → layer->setViewRect()`，见 [src/core/QChartWidget.cpp:240](../../src/core/QChartWidget.cpp#L240)。

两个方向靠两个布尔守卫防回环：widget 侧 `m_cameraTriggered`、layer 侧 `m_rangeTriggered`。

**结论**：轴的范围是相机窗口经投影反算的结果，**轴不是窗口的权威持有者**。多层共用轴时，"谁的窗口说了算"必须显式规定。

### 1.2 障碍二：各层的窗口适应策略可以不同

`fitToPlotArea` 不是"只算宽比"，它**直接改写 `m_viewRect` 并 emit `viewChanged`**（[src/core/QChartCamera.cpp:70](../../src/core/QChartCamera.cpp#L70)）。而 fit 的三项配置都是**每相机一份**：

| 配置 | 位置 | 默认 |
|---|---|---|
| `m_fitMode`（Stretch/Expand/Crop/Preserve） | [include/core/QChartCamera.h:72](../../include/core/QChartCamera.h#L72) | `Preserve` |
| `m_fitStrategy`（锚点） | [include/core/QChartCamera.h:73](../../include/core/QChartCamera.h#L73) | `KeepCenter` |
| `m_scale` | [include/core/QChartCamera.h:74](../../include/core/QChartCamera.h#L74) | `1.0` |

于是一次 resize 会走完 `onPlotAreaChanged → fitToPlotArea → viewChanged → updateAxes → 写轴`。两个 layer 只要 fit 配置不同，就是两份不同的轴范围互相覆盖。

---

## 2. 已确认的设计前提

- **一个 widget 对应一个 plotArea**。多个 plot 的联动放在 **widget 之间**做，不在 widget 内部做多 plotArea。
  现状与之相符：`m_plotArea` 在容器里是唯一成员（[include/core/QChartAbstractWidget.h:128](../../include/core/QChartAbstractWidget.h#L128)），`pushContextToLayers()` 把它广播给层（[src/core/QChartAbstractWidget.cpp:215](../../src/core/QChartAbstractWidget.cpp#L215)）。
  这条前提是多图层共用轴**成立的基础**：各层像素域相同，窗口才可能收敛到同一个值。

---

## 3. 已排除的方案

### 3.1 轴作唯一权威窗口（已排除）

曾考虑让轴成为唯一权威：交互算出的 numeric 增量直接写轴，所有层的相机从轴派生（不再有"相机改窗口"这一路）。

**排除理由**：Numeric ↔ Cartesian 的换算需要一个窗口类做缓冲，主流修改流程是「camera 算窗口 → 采样反算 → 给 axis」。把权威挪到轴，等于取消这个缓冲，与现有空间分离架构相悖。

**保留的结论**：权威仍然是「当前输入源那一层的相机窗口」，轴只是它反算出来的镜像。

### 3.2 不限制投影、直接做轴联动（已排除）

恒等投影下 `computeDataBounds` / `computeViewRect` 往返精确无损；非恒等投影（如极坐标）往返有损——A 层平移后反算出的轴范围再正算回去，得到的窗口不等于 A 的，B 层看到的内容就会和 A 层不一致。

**排除理由**：非恒等投影下多层无法严格镜像。

---

## 4. 候选方案：限制多图层的使用场景

思路是不改架构，只把多层共用轴**限制在能严格镜像的场景**里。

### 4.1 约束一：projection 必须是 Cartesian

判据用投影自带的 `isIdentityMapping()`（[include/projection/2d/QCartesianProjection.h:14](../../include/projection/2d/QCartesianProjection.h#L14)），不要按具体类型特判。

Cartesian 下 `computeDataBounds` / `computeViewRect` 都是恒等（[include/projection/2d/QCartesianProjection.h:34](../../include/projection/2d/QCartesianProjection.h#L34)），往返逐位无损 ⇒ 「相机窗口 ↔ 轴范围」是双射 ⇒ 其余各层从轴正算回去得到的窗口与输入源那层**完全相同**。

**这是"严格镜像"的充分条件**，且可检测，可以在 attach 时拒绝。

### 4.2 约束二：相机的 fit 配置归 widget，单一决策分发

表述为「**fit 配置由 widget 统一持有并注入各层，layer 不暴露 setter**」，而不是「禁止 fit」。

理由：`fitStrategy` 与 `scale` 同样是每相机一份，即使 `fitMode` 相同，不同 `scale` 在 `Preserve` 的面积守恒下也会分叉（见 §1.2 的表）。只有三项全部统一，镜像才成立。

### 4.3 约束三：交互只认一个输入源

交互发生在**指针所在的那一层**；它的 `viewChanged` 写轴；轴变化**广播**给所有层 `setViewRect()`。

不需要新的回环守卫：`QChartLayer::setViewRect` 已用 `m_rangeTriggered` 抑制本次 `viewChanged`（[src/layers/2d/QChartLayer.cpp:45](../../src/layers/2d/QChartLayer.cpp#L45)），广播天然是单向的。

---

## 5. 未决问题

### 5.1 fit 走哪种限制

| 选项 | 做法 | 代价 |
|---|---|---|
| **(a) 禁止 fit** | 所有相机 `fitMode = Stretch`；`fitToPlotArea` 直接返回、不改窗口（[src/core/QChartCamera.cpp:71](../../src/core/QChartCamera.cpp#L71)） | resize 永远碰不到轴范围；但 `project()` 对 x/y 独立线性映射（[src/core/QChartCamera.cpp:208](../../src/core/QChartCamera.cpp#L208)），宽比不匹配时 numeric 空间的圆在屏幕上会变成椭圆 |
| **(b) fit 决策唯一** | 保留 `Preserve`/`Expand`，但只在 widget 上算一次，结果分发给所有层相机 | fit 仍会改写轴范围——但单层今天**已经如此**，不是新增代价 |

**倾向 (b)**：用 (a) 是拿"视觉上放弃等比"换"少做一次广播"。未最终决定。

### 5.2 非恒等投影的多层是拒绝还是留待以后

在 `addLayer` 时 qWarning 并拒绝，还是先放行、后续再补。倾向拒绝（约束一本来就是可检测的），未最终决定。

---

## 6. 落地前必须拆的单层硬编码（现状清单）

以下都是「唯一图层」假设的落点，多图层需要逐处拆成列表：

| 位置 | 现状 |
|---|---|
| [include/core/QChartAbstractWidget.h:58](../../include/core/QChartAbstractWidget.h#L58) | 注释即契约：「设置唯一图层（重复调用以最后一次为准）」 |
| [src/core/QChartAbstractWidget.cpp:156](../../src/core/QChartAbstractWidget.cpp#L156) | `addLayer` 换层时 `disconnect` 旧层到本 widget 的全部连接，并置空旧层 `scheduleRepaint` |
| [src/core/QChartAbstractWidget.cpp:215](../../src/core/QChartAbstractWidget.cpp#L215) | `pushContextToLayers()` 只对 `m_layer` 推送上下文 |
| [src/core/QChartWidget.cpp:76](../../src/core/QChartWidget.cpp#L76) | `layer2D()` 返回单一二维层 |
| [src/core/QChartWidget.cpp:386](../../src/core/QChartWidget.cpp#L386) | `onPlotAreaChanged()` 只对 `layer2D()` 做 `fitToPlotArea` |
| [src/core/QChartWidget.cpp:44](../../src/core/QChartWidget.cpp#L44) | `addLayer` 校验登记轴集合与该层轴一致，不一致即拒绝（`m_axes.size() != 2` 等） |
| [src/core/QChartWidget.cpp:117](../../src/core/QChartWidget.cpp#L117) | `addAxis` 在层已存在时只接受该层已绑定的轴 |

> 与现行 B 契约的关系：B 契约（2026-11-22）明确把「多图层与双 Y」移出范围，并规定「单一轴集合、attach 后只接受已绑定轴」。本文的候选方案等于**重新打开**这一条，但只在严格受限的场景下打开。

---

## 7. 与本方案无关的现存问题

本方案不涉及、也**不解决**以下问题，列出以免混淆：

- 2D 系列生命周期仍为裸指针（`m_series` / `m_dirtySeries` / `QChartSegment::owner`），W6/W7 实测段错误。
- 3D 侧 `m_layer3D` / `m_series3D` / 三轴均为裸指针，W13/W14 实测段错误。
- `QChartWidget3D::addLayer3D()` 不更新 `m_layer3D`。

这些问题属于对象归属契约，与多图层共用轴是两条线。
