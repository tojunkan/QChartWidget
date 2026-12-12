# 基类-子类分工设计（讨论记录）

> 状态：**讨论记录，未实施**（2026-12-10）。本文只记录 2D/3D 在 layer / widget / series / camera / projection 上的基类-子类分工诊断与候选判据，**不含实施计划**。
> 约定：标「现状」的段落描述**当前代码**（可按行号核对）；标「候选」的是尚未决定的方案；标「已排除」的是讨论中否掉的方向及理由。
> 范围：**2D/3D 的类层次分工**。多图层共用轴见 `multi_layers_plan.md`；生命周期契约见 `docs/testing/evidence/`。
> 维护规则：**代码是事实来源**。本文引用的行号若与代码不符，以代码为准并回来改本文。

---

## 1. 诊断

一句话：**renderer 是「基类定流程、子类填钩子」；layer 和 widget 是「基类放数据、子类把流程各写一遍」。**

### 1.1 renderer 是样板

[QChartRenderer.h:61](../../include/core/QChartRenderer.h#L61) 的 `render()` 是**非虚**的公开入口，四步流水线在基类里跑；差异全部落成四个纯虚：

| 步骤 | 钩子 | 行号 |
|---|---|---|
| 变换 Numeric → Cartesian | `transformNumericToCartesian` | [:81](../../include/core/QChartRenderer.h#L81) |
| 裁剪 + 标签解析 | `cullAndResolveLabels` | [:84](../../include/core/QChartRenderer.h#L84) |
| 画图元 | `drawPrimitives` | [:91](../../include/core/QChartRenderer.h#L91) |
| 画标签 | `drawLabels` | [:95](../../include/core/QChartRenderer.h#L95) |

外加 [:152](../../include/core/QChartRenderer.h#L152) 两个默认空的可选钩子 `onRenderBegin` / `onRenderEnd`。

**「要不要做这一步」是子类的事，「先做哪一步」是基类的事。** GL 后端能留空函数，正是这个分工的直接结果。

### 1.2 series 是对的那一个

维度差异用**默认参数**消化，而不是加继承层：[QChartSeries.h:41](../../include/series/QChartSeries.h#L41) 的 `collectPrimitives(seg, ax, ay, az = nullptr)` 是唯一纯虚，二维忽略 `az`、三维用满三根，签名完全一致，所以 [QChartSeries3D.h:74](../../include/series/3d/QChartSeries3D.h#L74) 是干净的 `override`。

### 1.3 widget 与 layer 的重复（现状）

重复是逐字级的：

- `QChartAbstractWidget::renderLayers` 与 `QChartWidget3D::renderLayers`（[QChartWidget3D.cpp:298](../../src/core/QChartWidget3D.cpp#L298)）**只差一个指针**（`!m_layer` vs `!m_layer3D`），后面四步一模一样；`renderLayersGL` 同理，连 DPR 标签位图那段都抄了一遍。
- 三维层的 `setScene3DProjection/PlotArea/Background`（[QChartLayer3D.h:101](../../include/layers/3d/QChartLayer3D.h#L101)）是基类 `setSceneProjection/PlotArea/Background`（[QChartAbstractLayer.h:43](../../include/layers/QChartAbstractLayer.h#L43)）的**改名副本**，函数体逐字相同。
- 基类持有脏表 `m_dirtySeries`（[QChartAbstractLayer.h:116](../../include/layers/QChartAbstractLayer.h#L116)）与组级行 `m_seriesListDirty`（[:117](../../include/layers/QChartAbstractLayer.h#L117)），却把**系列列表**留给子类（`m_series` / `m_series3D`）。一半在上一半在下 → `addSeries/removeSeries/clearSeries` 与 `addSeries3D/removeSeries3D` 两套、`collectSeriesPrimitives` 两份，组级行也要被两处各消费一次。

3D widget 继承 2D widget 是同一个病的另一种表现——**维度差异用继承层表达**：

- 成员遮蔽：`m_cameraTriggered` / `m_lastPixel` 在三维里各声明了一份（[QChartWidget3D.h:129](../../include/core/QChartWidget3D.h#L129)），遮蔽了 `QChartWidget` 的同名成员（[QChartWidget.h:121](../../include/core/QChartWidget.h#L121)）。现在没出事，只因为三维从不调 `addAxis`、基类那两个成员恒为初值。
- 三维继承了一堆用不到的二维状态：`m_projection`（二维投影，三维走自己的 `m_projection3D`）、`m_axes` 注册表、`onAxisRangeChanged` / `updateAxes(QRectF)`、`m_panning`。
- API 层面直接误导：三维 widget 上能调 `setProjection()` / `addAxis()` / `removeAxis()`，全是二维语义，调了不报错但没用。
- 三维构造时调的是 `QChartWidget::addLayer`（二维语义的方法，靠 `dynamic_cast` 失败才绕开轴校验）。

### 1.4 为什么 renderer 遇不到「变量放哪」的问题

因为它**几乎没有状态**：[QChartRenderer.h:155](../../include/core/QChartRenderer.h#L155) 明写「内部状态：**没有**」。唯一的状态是 t75 的标签避让 LRU（[:167](../../include/core/QChartRenderer.h#L167)），而它与后端无关，天然放基类。

**没有变量，就没有「变量放哪」的问题。** widget 和 layer 都是重状态的，必须回答它。

### 1.5 「维度差异用第三分量表达」已经是库的既成手法

不是 series 的孤例，骨架上已经铺开：

- [QChartAbstractCamera.h:36](../../include/core/QChartAbstractCamera.h#L36) 的 `project(const QVector3D&, ...)` 是统一接口，二维相机实现它、z 忽略；[:37](../../include/core/QChartAbstractCamera.h#L37) 的注释直接写着「2D 下退化：原点在 z=0 平面」。
- 图元的 `numA` / `numVerts` / `cartA` / `cartVerts` 全是 `QVector3D`（[QChartPrimitive.h:37](../../include/core/QChartPrimitive.h#L37)、[:44](../../include/core/QChartPrimitive.h#L44)、[:57](../../include/core/QChartPrimitive.h#L57)、[:59](../../include/core/QChartPrimitive.h#L59)），二维图元本来就带第三分量。
- `QChartProjection` 与 `QChartProjection3D` 同源于 `QChartAbstractProjection`。

---

## 2. 变量放哪：三档判据

**判据：基类该不该持有这个变量，取决于基类要不要对它负责。**

| 放法 | 什么时候用 | 本库落点（现状） |
|---|---|---|
| **基类持有** | 基类的流程要对它负责（编排 / teardown / 回调注入） | `m_layer`、`m_plotArea`、`m_scene`（[QChartAbstractLayer.h:114](../../include/layers/QChartAbstractLayer.h#L114)）、`m_axisDirty`（[:115](../../include/layers/QChartAbstractLayer.h#L115)）、`m_dirtySeries`（[:116](../../include/layers/QChartAbstractLayer.h#L116)）、`m_seriesListDirty`（[:117](../../include/layers/QChartAbstractLayer.h#L117)）、`scheduleRepaint`（[:49](../../include/layers/QChartAbstractLayer.h#L49)） |
| **子类持有，基类用虚访问器索取** | 基类流程需要它，但存储有生命周期讲究 | 相机：二维 [QChartLayer.h:133](../../include/layers/2d/QChartLayer.h#L133) / 三维 `m_camera3D` 都是**值成员**，子类自己存，`m_scene.camera` 指向它 |
| **纯子类状态** | 基类流程完全不碰 | 轴绑定（[QChartLayer.h:129](../../include/layers/2d/QChartLayer.h#L129)）、grid 样式、`m_axes3D`、fit 配置（[QChartCamera.h:72](../../include/core/QChartCamera.h#L72)） |

「widget 持有 layer 指针」落在第一档：基类析构要写 `m_layer->scheduleRepaint = nullptr`、渲染编排要用它、上下文推送要用它。**只要基类要做这三件事，指针就必须在基类**——否则 `renderLayers` 只能变虚函数、teardown 只能交给每个子类自己记得做。

相机落在第二档是因为它是**值成员**：子类自己存，生命周期问题直接消失，基类只通过 `QChartAbstractCamera` 索取。**能值成员就别上提。**

### 2.1 子类「不特化」的两种形态

| 形态 | 做法 | 风险 |
|---|---|---|
| 按需类型化访问器 | 基类持有，子类提供 `layer2D()` 这类按需 `dynamic_cast` 的访问器 | 低——前提是入口有准入校验，转换实际上不可能失败 |
| **副本** | 子类再存一份自己的指针 | **高**——副本必然与基类不同步 |

`m_layer3D`（[QChartWidget3D.h:119](../../include/core/QChartWidget3D.h#L119)）就是副本：它导致 W13 的悬垂判定失效，也导致 `addLayer3D`（[QChartWidget3D.cpp:43](../../src/core/QChartWidget3D.cpp#L43)）不更新它。

### 2.2 「不写感觉也行」的代价

确实能跑——三维现在就是这样。代价不在写下变量那一刻，而在**之后每一个基类需要用到它的位置**：要么把流程下放成虚函数（重复），要么每个子类各自记得处理（漏一次就是一个生命周期缺陷）。

判据可以再收紧一点：**如果这个变量将来有任何可能被基类的流程用到，就放基类**；放子类是「基类确定永远不碰它」时才成立的赌注。

按此表，系列列表该整体上提——`QChartSeries3D` 是 `QChartSeries` 子类，类型统一没有障碍。

---

## 3. 维度标签

### 3.1 现状：谁有标签，谁没有

| 类 | 现状 |
|---|---|
| **projection** | **有**：[QCartesianProjection.h:12](../../include/projection/2d/QCartesianProjection.h#L12) 的 `type()` 返回 `QChartAbstractProjection::CoordinateSystem`（Cartesian / Cartesian3D / Spherical / Cylindrical / Functional3D），子类各返回自己的 |
| layer | 没有：`QChartAbstractLayer` 里没有任何维度标识，只能靠类身份 |
| camera | 没有：`QChartAbstractCamera` 只有矩阵/投影接口和 `viewChanged` |
| series | 靠类身份（`QChartSeries3D : QChartSeries`），基类指针会丢失区分 |
| **axis** | **不需要**：二维和三维用的是**同一个 `QValueAxis`**，轴本身无维度 |

### 3.2 收益边界

标签解决的是**校验与诊断**，**不解决类型化访问**。

`dynamic_cast<QChartLayer*>(l)` 返回 null 时，分不清是「这是个三维层」还是「这压根不是层」——两者处置完全不同，但代码只能写成一个 `if (!l2) return;`。现在的 `QChartWidget::addLayer`（[QChartWidget.cpp:35](../../src/core/QChartWidget.cpp#L35)）正是这样：**静默跳过轴校验**，既不拒绝也不解释。缺的其实不是能力，是「拒绝 + 说清楚为什么」。

所以标签与 `static_cast` 是**配对**的：标签负责「能不能进」，`static_cast` 负责「进来之后怎么用」。只加标签不加 `static_cast`，访问照样要 RTTI，收益减半。

### 3.3 硬约束：标签必须不可伪造

`dynamic_cast` 是 RTTI 校验，**不会说谎**；标签是个成员变量，**可能写错**。

所以不要让子类「在定义的地方写死」了事——**让基类构造函数要求传入维度**（`QChartAbstractLayer(QObject* parent, DimensionFlag d)`），成员 `const`。子类忘不掉也改不了。这样才比 RTTI 更可靠。

否则外部可以把二维层标成三维、绕过准入，等于把 W13 那类问题换了个形式。

### 3.4 不要把 projection 塞进同一个枚举

`CoordinateSystem` 是「坐标系统」这条变化轴，跟「维度」不是一回事：**二维 widget 完全可以挂 `QPolarProjection`，它仍然是二维**。

projection 只需要一个从 `type()` 派生的 `dimension()`，不要用新枚举覆盖掉更细的 `CoordinateSystem`。

### 3.5 候选落地

`include/utils/DimensionFlag.h`，只定义一个枚举类（基类 / 二维 / 三维 …），layer、widget、series、camera 引入后在**基类构造时传入并写死**。

**未决**：是否真的落地、枚举里除了二维/三维是否还需要「基类/未知」这一档。

---

## 4. 操作粒度：三条判据

粒度不是拆得越细越好。按优先级：

### 4.1 副作用边界（决定性）

找到「第一个不可逆动作」，它之前的所有检查归一段，之后归另一段。**段内不用再拆。**

以 `addLayer` 为例，不可逆点是 `detachLayer()`——旧层的连接断了、`scheduleRepaint` 置空了，回不去。所以天然两段：

- **校验段**：无副作用，可任意失败；
- **提交段**：有副作用，必须不可失败。

**校验必须在拆旧层之前**。先 detach 再校验、然后拒绝，会毁掉一个合法状态——widget 变成「没有层」，而调用方以为只是「新层没加上」。

现在 `QChartWidget::addLayer` 被迫「先做二维轴校验、再调基类」，正是因为基类没有钩子、它只能抢在前面自己判。拆出钩子后这个抢跑就消失了。

### 4.2 失败原因是否需要不同处置

一段里有两种失败原因要分开报告，就拆；处置相同就合。维度不符与「轴不是 widget 子对象」是两种原因，该分开。

### 4.3 钩子只留给基类做不到的事

从 renderer 学的：四个纯虚都是「基类做不了」的事（变换、裁剪、画），「先做哪一步」基类自己定。

### 4.4 应用：`addLayer` 收敛成「非虚流程 + 一个虚钩子」

按 §4.3 审一遍常见的三个钩子，**能砍掉两个**：

| 钩子 | 判据 | 结论 |
|---|---|---|
| `acceptsLayer()` 维度校验 | 基类自己能做（比较两个标签） | **不必虚** |
| `onLayerRejected()` 诊断 | 基类知道两个标签 | **不必虚** |
| `onLayerAttached()` 接二维 `viewChanged → updateAxes` | 基类不知道这个信号 | **必须虚** |

所以候选形状是：

```cpp
void QChartAbstractWidget::addLayer(QChartAbstractLayer* layer)
{
    if (!layer || m_layer.data() == layer) return;
    if (layer->dimension() != m_dimension) {   // ① 基类自判，非虚
        qWarning() << ...;                     // ② 基类自报，非虚
        return;                                //    不动任何状态
    }
    detachLayer();                             // ③ 第一个不可逆动作
    m_layer = layer;
    layer->scheduleRepaint = [this]{ QChartAbstractWidget::scheduleRepaint(); };
    onLayerAttached(layer);                    // ④ 唯一虚钩子
    m_layoutDirty = true;
    scheduleRepaint();
}
```

子类只填 ④。存储、生命周期、顺序全在基类，**子类不可能把顺序写错**。

二维那个「轴必须是 widget 子对象」如果保留，按 §4.2 是第二个失败原因，可以再给一个钩子——但那是二维自己的契约，不是基类的。

**未决**：钩子最终几个；维度不符是「拒绝」还是「拒绝 + 明确诊断」。

---

## 5. 已排除

### 5.1 模板

模板解决的是「同一份代码作用在不同类型上」。这里 `QChartSeries3D` 已是 `QChartSeries` 子类、脏表已统一成 `QSet<QChartSeries*>`，**模板的收益是零**。

剩下的差异是**行为差异**——收集什么（网格脊 vs 盒/面/晶格）、相机怎么解算（`fitToPlotArea` vs `fitCameraConfig` + 近远面）——模板对行为差异无能为力，那是虚函数或策略对象的活。

代价是纯负的：实现得从 `.cpp` 搬进头文件、MSVC/MinGW 双工具链的编译时间、调试器里看不到具体实例、报错信息变长。

模板真正划得来的场景是「同一算法作用在 N 种数值类型或维度数上」。**如果要支持任意 N 维**（不是 2/3 两档），轴槽数和窗口类型才需要参数化。现在两档，`z=0` 约定够用。

### 5.2 轴作唯一权威窗口

见 `multi_layers_plan.md` §3.1。排除理由：Numeric ↔ Cartesian 的换算需要一个窗口类做缓冲，主流修改流程是「camera 算窗口 → 采样反算 → 给 axis」，把权威挪到轴等于取消这个缓冲。

---

## 6. 待单独处理的一处：`updateAxes` 的维度差异

二维是 `QRectF`（viewRect），三维是 `QCube`（viewCube），现在是两个**重载**——这也是三维 widget 成员遮蔽的源头。

统一成 `QCube` 技术上可行：[QCube.h:70](../../include/utils/QCube.h#L70) 的 `isValid()` 只要求每轴 `min <= max`，z 退化（`min.z == max.z`）仍然有效；`isNull()` 会为真（depth=0），但三维 widget 那条路径用的是 `isValid()` 不是 `isNull()`。

不过这是「能跑」不是「干净」：二维 `QRectF` 的取向（`dataBounds()` 里 `setTop(min)` / `setBottom(max)` 那套）在搬进 `QCube` 时要格外小心。**建议单独拿一轮做，不要和 §2–§4 混在一起。**

---

## 7. 与本方案无关的现存问题

本方案不涉及、也**不解决**以下问题，列出以免混淆：

- 二维生命周期已全绿（14 PASS / 2 SEGV，证据见 `docs/testing/evidence/s0_lifecycle_2d_final_2026-11-22/`）。
- 三维仍红：**W13** `QChartWidget3D::m_layer3D` 裸指针副本、**W14** `QChartLayer3D::m_series3D` 裸指针。
- 三维轴仍是裸指针（`QChartLayer3D::m_axisX/Y/Z`、`QChartAxes3D::AxisConfig::axis`），且**没有任何 W 用例覆盖**。
- `QChartWidget3D::addLayer3D()` 不更新 `m_layer3D`。

这些问题属于对象归属契约。其中 W13 与本文 §2.1 的「副本」是同一件事——按本文的判据删掉副本即可，不必等继承层次重构。
