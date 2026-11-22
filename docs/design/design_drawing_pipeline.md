# 绘制结构设计（v2）

> 状态：**核心已落地，本文与当前代码对齐（2026-11-22）**。本文取代 `design_dirty_and_segments.md`。
> 约定：契约编号 `S*`；阶段编号 `§2.x`；标「现状」的段落描述**当前代码**，标「目标」的是尚未实施的计划。
> 维护规则：**代码是事实来源**。改实现必须同步改本文的「现状」；改设计必须同时写「目标」与差距。
> 当前未落地：拾取（§4）、GPU 段级批次（§2.8/S7）、投影 GLSL 翻译器（§0.8）。图例/主题/动画不在本管线范围。

---

## 第 0 部分 · 定义

后面每一节都要能指回这里某一条。定义不扎实，流程章就没法写。

### 0.1 `QChartPrimitive` —— 图元

**它是什么**：一条最小几何绘制命令。几何量一律是 **Numeric** 坐标。

字段按“谁写”分组，不按类型分组：

| 组 | 字段 | 谁写 | 用途 |
|---|---|---|---|
| 几何 | `type` | 生产者 | 形态 |
| 几何 | `numA` | 生产者 | Point 的 Numeric 坐标（Line 已删，`numB` 不存在） |
| 几何 | `numRect` | 生产者 | Rect / Ellipse（轴对齐，左上+宽高） |
| 几何 | `numVerts` / `numIndices` | 生产者 | Path / Polygon / Grid / TriangleMesh / Fan / Strip |
| 几何 | `rows` / `cols` | 生产者 | **仅 Grid**：网格的行列数 |
| 样式 | `color` / `fillColor` / `penWidth` / `markerSize` | 生产者 | 纯消费 |
| 运行时 | `visible` | renderer 裁剪步 | 本帧是否可见 |
| 变换产物 | `cartA` / `cartRect` / `cartVerts` / `cartIndices` | CPU 变换步 | **仅 CPU 后端使用**；GL 后端不填（`cartB` 不存在） |

**两条边界必须牢记**：

1. 图元**不知道**自己属于谁 —— 归属由所属的 `Segment` 表示。
2. 图元**不知道**自己在屏幕上的位置 —— 那是渲染阶段的事。

**形态清单**（9 种）：

| 形态 | 语义 | 是否参与细分 |
|---|---|---|
| `Point` | 单点（散点、刻度点） | 否 |
| `Path` | 顶点序列（折线/闭合描边；两点折线也是 Path） | **是**（按相邻点分段加密） |
| `Rect` / `Ellipse` | 轴对齐（柱状、图例底等） | 否（其边不加密） |
| `Polygon` | 任意多边形（单环，renderer 三角化） | 否 |
| `Grid` | **矩形网格**：`rows` × `cols` + 顶点表 | **是**（GPU：整格 patch） |
| `TriangleMesh` | 索引化任意三角面 | 否 |
| `TriangleFan` / `TriangleStrip` | 扇形 / 条带 | 否 |

> `Line` 已删除（B1）：折线只有 `Path`。曾经的 Line→Path 渲染期提升会造成“提升后 numVerts 为空 → 投影失效时 cartVerts 被清空 → 线段永久消失”的不可重入 bug。不要再把 Line 加回来。

> ⚠️ **`Grid` 是数据描述，不是绘制命令。** OpenGL 没有 grid 这个图元。两个后端的索引派生不同：
> - **CPU**：每格 6 个索引（2 个三角形）；
> - **GPU**：每格 4 个控制点（`i00,i01,i11,i10`），走 `GL_PATCHES` + **quads 域** TES；Grid 有独立的 `ShaderKind::Grid`，不是 Triangle 程序。
> 共享顶点靠索引复用，一个都不重复（41×41 从 9600 个展开顶点降到 1681 个）。

---

### 0.2 `Segment` —— 段

**它是什么**：一个生产者一次性产出的一批图元 + 标签。**段是增量更新的原子单位。**

```cpp
struct Segment {
    QObject* owner = nullptr;            // QChartAxis / QChartSeries
    QVector<QChartPrimitive> prims;
    QVector<QChartTextLabel> labels;

    // 运行时字段：本段的 cart* 是否仍是本段内容的有效映像。
    // ★ 新建段一律 false（结构默认值），由 renderer 在变换后置 true。
    // ★ 判据**只能看这个位，不能看 cart 的值**——"没算过"和"算出来恰好是 0/NaN"无法区分。
    bool cartValid = false;
};
```

**`cartValid` 的两个失效来源**（都落到这一个字段上）：

| 失效来源 | 谁置 false |
|---|---|
| 段被重建（内容变了） | layer 新建段时天然为 false |
| 投影变化（映射改了） | 把所有段置 false |

**段内值存储，不用指针。** 指针会引入悬垂（段表活着、owner 已销毁）、失效（owner 的 `QVector` 扩容）、读写交错（渲染读的同时数据写）三类问题。代价是重建该段时一次 vector 拷贝，而重建频次远低于绘制频次。

**段 = 原来“组”的粒度**：

- 轴：**一脊一段**（不是整个网格一段）。
- 系列：**一系列一段**。

> 为什么不能把整个网格合成一段：自由标签靠“同段最后一个可见图元”定位，合成一段后所有网格标签会塌到同一个点上。

**段内值存储，不用指针。** 指针会引入悬垂（段表活着、owner 已销毁）、失效（owner 的 `QVector` 扩容）、读写交错（渲染读的同时数据写）三类问题。代价是重建该段时一次 vector 拷贝，而重建频次远低于绘制频次。

---

### 0.3 `QChartScene` —— 场景

**它是什么**：对“这一次要画什么”的完整声明。**被动产物**，不含帧号、不含**输入**脏标记（"谁脏了"是 layer 的事）；收集的后果落在段的 `cartValid` 上（§0.2），scene 本身不额外记录任何帧状态。

```cpp
struct QChartScene {
    QVector<Segment> axisSegments;      // 轴/网格段（绘制顺序的前半）
    QVector<Segment> seriesSegments;    // 系列段（后半）
    const QChartAbstractCamera* camera = nullptr;
    const QChartAbstractProjection* projection = nullptr;
    QRectF plotArea;
    QColor backgroundColor;
};
```

**轴与系列必须分开成两个数组**，三条理由：

1. 重建触发不同：轴段看脏表的 `axis` 行（相机经轴范围变化、或轴属性变化），系列段看脏表的系列行。
2. 绘制顺序天然要求轴在前。
3. 检索时不需要类型判断。

**不再有独立的 `labels` 数组** —— 标签属于段（见 §2.11）。

---

### 0.4 编号体系

经过“拾取不需要精确到图元级”这一决定之后，编号被压缩到**只剩一种**：

| 名字 | 数什么 | 存在哪 | 谁用 |
|---|---|---|---|
| **段号** | 段在 `seriesSegments` 里的下标（0 .. S−1） | 不存字段，就是下标 | **只有拾取**（GPU 编码成颜色） |

被删除的三个编号概念：

| 删掉 | 原因 |
|---|---|
| `prim.sourceId` | 段的下标就是组号，字段冗余 |
| `scene.groupSources` | 段自带 `owner`，`qobject_cast` 直接问 |
| `prim.dataStart` | 拾取不再细化到数据点，没有消费者 |
| `Segment::firstId` | 段号即下标，不需要全局扁平的起点 |

两条性质写死：

- **段号不跨帧稳定。** 每帧按收集顺序重排，只用于当帧拾取。
- **轴段不编号、不进 ID 帧。** 命中网格/轴一律视为“未命中系列”。

---

### 0.5 `Camera` —— 视图与像素的全部换算

**职责**：Cartesian ↔ 像素，以及 y 朝向翻转。**朝向只允许在这里实现**，CPU 的 `project/unproject` 与 GLSL 用的矩阵必须遵守同一约定。

| 函数 | 说明 |
|---|---|
| `project(cart, plotArea) → {screen, depth}` | Cartesian → 像素 + 视图深度 |
| `unproject(pixel, plotArea) → Ray` | 像素 → 射线（`origin` 在近平面、`direction` 归一化）**已存在** |
| **`unproject(pixel, depth, plotArea) → QVector3D`** | **未实施（拾取阶段）**：像素 + 深度缓冲值 → Cartesian 点（非线性换算需要 near/far，属相机私有状态） |
| `viewProjectionMatrix(aspect)` | GLSL 用 |
| **`pixelToFramebuffer(pixel, plotArea, deviceSize, dpr) → QPointF`** | **未实施（拾取阶段）**：Qt 顶左逻辑像素 → GL 底左设备像素（`glReadPixels` 用） |

> 现状：`QChartAbstractCamera` 只有 `project(cart, plotArea)` 与 `unproject(pixel, plotArea)`；后两个新增函数随拾取一起落地。

---

### 0.6 `Projection` —— Numeric ↔ Cartesian

| 函数 | 说明 |
|---|---|
| `toCartesian` / `fromCartesian` | 双向映射（后者在球/柱坐标有极点与缝的损失，接受） |
| `isIdentityMapping` | 恒等快路径（决定是否需要细分、是否需要快绘制） |
| `computeViewRect` / `computeDataBounds` | 相机窗口 ↔ 轴范围的换算（2D/3D 各自重载） |

**退役**：`samplingSegmentsHint`。采样密度不再由投影推荐，改由 renderer 按 §2.5 的判据自适应决定，因此投影与**收集**彻底无关。

> 现状：`QChartAbstractProjection` 仍保留该虚函数（旧 3D 调用未清），新 2D 管线不再使用。

---

### 0.7 `Renderer` 基类 —— 阶段与交接物

`render(scene, device)` 是一条固定流水线，四个纯虚：

```cpp
void render(QChartScene& scene, QPaintDevice* device);
  ├─ transformNumericToCartesian(scene);   // 纯虚（含细分）
  ├─ cullAndResolveLabels(scene);          // 纯虚
  ├─ drawPrimitives(scene, device);        // 纯虚
  └─ drawLabels(scene, device);            // 纯虚
```

**基类只规定阶段顺序与交接物**（scene 进、像素出），不规定每段怎么做。GPU 后端把其中若干阶段做成空函数是**正确用法**（见 §1.3）。

**不新增内部旗标，也不给 `render()` 加参数。** "要不要重算 cart"由段自己带着（§0.2 的 `cartValid`）：

| 情形 | 变换 + 细分 | 裁剪 | 换程序 |
|---|---|---|---|
| 某段被重建 | **只算该段**（`cartValid == false`） | ✅ 全量 | — |
| 投影变化 | **全部段** | ✅ 全量 | ✅ |
| 仅视图变化 | — | ✅ 全量 | — |
| 都没变 | — | — | — |

两条要点：

- **`cull` 永远全量**，不看 `cartValid` —— 相机/plotArea 一动，所有图元的像素位置都变。谁也别拿 `cartValid` 去跳过裁剪。
- 现状：**renderer 没有任何视图脏位**（`m_viewDirty`/`invalidateView` 已删除），裁剪每帧全量；`cartValid` 是唯一的“要不要重算 cart”判据。

---

### 0.8 GL 动态程序组织

GL 版本基线升级到 **4.3 Core**（tessellation 需 4.0+）。

**程序矩阵（现状）**（按 `ShaderKind`，共 4 个 + 1 个遗留）：

| 程序 | 阶段 | 投影表达式注入点 | 备注 |
|---|---|---|---|
| `Point` | VS + FS | VS | `gl_PointSize` |
| `Line` | VS + **TCS + TES** + FS | TES | `isolines` 域，2 控制点/patch |
| `Triangle` | VS + FS | VS | 不细分 |
| `Grid` | VS + **TCS + TES** + FS | TES | `quads` 域，4 控制点/patch |
| `Pick`（遗留） | — | — | 旧拾取程序；新拾取未实施，勿作为契约 |

**TES 的域**：Line 用 `isolines`；Grid 用 `quads`；Triangle 不走 TES。Grid 的“每格 4 控制点”是 quads 域的自然形式，与 CPU 的“每格 6 索引（2 三角形）”是同一几何的两种派生。

> 现状债务：程序缓存键是 `(ShaderKind, projectionTypeHash)`，而 `projectionTypeHash` 只看 `typeid(*proj)` + 维度（`QChartGL.cpp:486`）。两个不同 `QInterpolatedProjection` 实例会命中同一程序；`u_blendAlpha` 只能混合端点，不能替换端点表达式。修法：键改为 `glslToCartesian()` 源码哈希或投影自带 revision。FunctionalProjection 的 GLSL 翻译器落地后，表达式哈希是自然键。

**拾取程序（目标）**：不另设程序，片元着色器带 `u_pickMode` 分支。现状：代码里仍有一个遗留 `ShaderKind::Pick` 程序，新拾取尚未接线（§4 未实施）。

**缓存的键**：`(ShaderKind, projection)`。投影一变直接换程序（现状已是这个形式，`QChartGL::program(kind, scene.projection)`）。

**共享常量**：细分判据的 `ratio` 与上限放在一个头里，shader 源码用 `.arg()` 注入，不出现魔法数字。

**两个 GL 侧硬前置条件**：

1. `QSurfaceFormat::setDefaultFormat()` 必须在 `QApplication` 构造**之前**调用 —— 否则 Qt 用默认格式建窗口，tessellation 程序编不出来。
2. shader 的 `#version 330 core` → `#version 430 core`。

---

## 第 1 部分 · 管线全貌

两条管线的**交接物完全相同**（同一份 scene、同一份标签、同一套相机约定），差别只在“谁来做”。

### 1.1 CPU 管线（QPainter）：全程 RAM，没有“上传”这一步

```
① 收集(layer)          Data → Numeric，写 axisSegments / seriesSegments
② 变换+细分(renderer)   num → cart 写 cart*；同一趟里按 §2.5 加密线类图元
③ 裁剪(renderer)        cart → pixel，按 plotArea 判，写 prim.visible
④ 上传                 —— 不存在 ——
⑤ 绘制(renderer)        逐图元 cart → pixel，QPainter setPen/setBrush/draw*
⑥ 标签                  锚点 → pixel → QFontMetrics → drawText
```

特征：**没有 VRAM 这一步**；⑤ 每次重绘都要把全部图元重投影成像素，这段开销不吃脏标记。

### 1.2 GPU 管线（OpenGL 4.3）：RAM → VRAM，之后由硬件接管

```
① 收集(layer)          Data → Numeric（与 CPU 同）
② 变换(renderer)       = 空函数，交给 TES/VS
   细分                 = 硬件细分器（TCS 算 level，TES 求点）
③ 裁剪                 = 交给硬件；CPU 侧 visible 一律 true
④ 打包上传(renderer)    现状：**每次 render 都 clearBatches + 重新打包 + glBufferData**（与脏表无关）。
                        目标（S7）：段级批次 + 段脏才重建；相机移动零上传。
                        CPU 侧做索引派生（CPU：Grid 每格 6 索引；GPU：Grid 每格 4 控制点/quads patch；
                        Fan/Strip → 展开成三角形列表）。
⑤ 绘制(renderer)        bind VAO + 设 uniform（u_viewProj / u_blendAlpha / u_numMin/max …）
                        + 单趟按批次序（轴段在前、系列段在后；不再按 ShaderKind 分三趟）
⑥ 标签                  全程 CPU：QPainter 画进 QImage → 合成上屏
```

### 1.3 对照表与三处既定差异

| 关注点 | CPU | GPU |
|---|---|---|
| 坐标变换 | CPU | TES / VS |
| 细分 | **只加密 `Path`**；面（Grid/Rect/Ellipse/Polygon/Mesh）一律不加密 | **现状只加密 `Line`/`Grid`**（TES）；Triangle/Rect/Polygon/Mesh 不细分。目标：所有面走 `triangles` 域 |
| 谁判“谁在上面” | 绘制顺序（painter） | 深度缓冲 + `GL_LEQUAL` |
| 几何加工（索引派生/三角化/扇形展开） | 绘制时逐图元 | **现状**每次 render；**目标**段重建时一次，仍在 CPU |
| 数据落点 | 全 RAM | RAM → VRAM |
| 标签 | QPainter | QPainter 覆盖层（非 GPU 内文字） |
| 基类可置空的阶段 | 无 | `transformNumericToCartesian`、`cullAndResolveLabels` 的主体 |

**三处既定差异**（都是刻意的、写进文档免得以后当 bug 追）：

1. **GL 不渲染自由标签**（tier3）—— 纯 GPU 后端无能力。
2. **CPU 曲面不细分** —— QPainter 逐三角形开销撑不住，接受粗糙。
3. **CPU 的 3D 拾取坐标是近似** —— 没有深度缓冲，只能射线求交（见 §4.2）。

---

## 第 2 部分 · 逐阶段流程

### 2.1 绘制发起：实际脏模型（以代码为准）

| 载体 | 归属 | 置位来源 | 清除 | 消费 |
|---|---|---|---|---|
| `m_layoutDirty` | widget | `resizeEvent` / `setMargins` / `addLayer` / `removeAxis` / `setProjection` / 轴 `alignmentChanged`·`visibleChanged` | `relayout()` | `paintEvent` → `relayout()` |
| `m_axisDirty` | layer | 轴 `rangeChanged`·`visibleChanged`·`styleChanged`·`tickCountChanged`·`subTickCountChanged`·`alignmentChanged`、`gridChanged`；首帧 `true` | `ensureSceneCollected()` | `collectAxisPrimitives()` |
| `m_dirtySeries`（`QSet<QChartSeries*>`） | layer | 系列 `dataChanged`·`visibleChanged`·`colorChanged`、`addSeries` | `ensureSceneCollected()` | `collectSeriesPrimitives()` |
| `cartValid` | segment | 新段默认 `false`；`setProjection` 全体 `false` | CPU 变换末尾 `true` | CPU 变换的 `todo` 筛选 |
| `scheduleRepaint` | widget↔layer | 所有 `invalidate*` 与相关 setter | —（唤醒函数） | `update()`；GL 模式额外 `glHost->update()` |
| `m_cameraTriggered` / `m_rangeTriggered` | widget / layer | 写轴 / 写相机期间 | 写完复位 | **防回环，不是脏位** |

**旧称的对应关系**：`projectionDirty` = `setProjection` 里直接置 `cartValid=false`；`cameraDirty` = 相机 `viewChanged → updateAxes → 轴 setRange → rangeChanged → invalidateAxis`；`dataDirty` = `!m_dirtySeries.isEmpty()`。**没有独立的 `m_viewDirty`/`invalidateView`。**

> 现状债务：轴信号被 layer 构造与 `QChartWidget::addAxis` 重复接线；`QChartAxis::setRange` 同时发 `rangeChanged` 与 `styleChanged`，一次 range 变化会触发 2～3 次 `invalidateAxis`（幂等，但日志/调用重复）。建议轴信号只归一个所有者接线。

**外溢边**（判据：只要 B 的输入里含有 A 的产出，就有一条边；每条边上的**每一跳自己负责置脏**）：

| 边 | 路径 |
|---|---|
| camera → 轴段 | 相机变 → `updateAxes()` → 轴 `setRange` → 刻度变 → 轴图元变 |
| layout → camera → 轴段 | plotArea 变 → 相机 `fitToPlotArea` → 轴范围变 |
| projection → camera → 轴段 | `setProjection` 重算相机窗口 → 轴范围变 |

**三条纪律**：

1. **camera 不直接进收集。** 它只做两件事：让 renderer 的裁剪每帧全量跑（无需脏位）；触发轴范围重算。轴范围**真的变了**才动轴段。
2. **layout 变化会让相机 fit**，所以由布局引发的相机变化不需要额外的相机脏位。`addLayer` 与 `layoutDirty` 无关（层必在 plotArea 内）。
3. **projection 不碰收集。** 因为轴与系列吐的都是 Numeric 直线，加密归 renderer。

#### 2.1.1 从输入到重建：两层

输入旗标描述的是**"哪种输入变了"**；真正决定 renderer 干什么的是**"哪几段内容要重建"**。两者之间隔着一张表：

| 层 | 内容 | 归属 | 谁看 |
|---|---|---|---|
| **输入层** | 实际脏载体（§2.1 表） | widget / layer | 决定"要不要重算域、要不要重裁" |
| **后果层** | **脏表**：`axis` 一行 + 每个 series 一行 | layer | 决定"哪几段内容要重建" |
| **后果的落地** | `Segment::cartValid` | 段自己 | renderer 决定"哪几段重算 cart" |

- **`m_dirtySeries` 就是数据脏表**（表非空 ⇔ 有系列要重建）。这就是"把数据脏下放到系列"的确切含义，**且不需要给 `QChartSeries` 加字段**——dirty 是接收方的状态，系列已经用信号表达了"我变了"。
- **轴只要一行**：所有脊永远同建同弃（域变全变、任一轴属性变也全变），不需要按脊细分。
- **轴属性变化（可见 / 样式 / 刻度 / 对齐）在 §2.1 的载体里没有独立位置**，它的正位就是"把脏表的 `axis` 那一行置 true"。

**输入 → 脏表 → 后果**：

| 输入变化 | 脏表 | `cart` | `cull` |
|---|---|---|---|
| `camera` 变 | 重算域 → **域真变了**才置 `axis` | 仅轴段 | 全部 |
| `camera` 变但域没变（如 3D orbit） | 不清任何行 | 无 | 全部 |
| 轴属性变 | 置 `axis` | 仅轴段 | 全部 |
| `data` 变（某系列） | 置该系列行 | 仅该段 | 全部（新图元未裁） |
| `layout` 变 | 经 fit 走 camera 那条 | — | 全部 |
| `projection` 变 | **不清任何行** | **全部**（映射改了） | 全部 |

最后一行是唯一"cart 失效 ≠ 段重建"的情形，单独记住。

**不变量**：**脏表非空 ⇒ 必须有一帧 paint 在排队。** 否则就是"数据改了、表里躺着、没人来画"（实测踩过：改数据后 10 秒零收集）。所以"置脏即请求重绘"不是补丁，是这张表的配套条件——表是待办，paint 是来办。

---

### 2.2 图元收集

**谁收集**：

| 内容 | 谁 | 落进哪个数组 |
|---|---|---|
| 轴脊、刻度点、网格脊 | layer 代管（调 `axis->drawAtPosition`） | `axisSegments` |
| 系列图元 | 系列自己的 `collectPrimitives` | `seriesSegments` |

**提交格式**：`QChartPrimitive`（纯 Numeric）+ `QChartTextLabel`（意图，见 §2.11）。

**汇总**：layer 把段塞进 `scene.axisSegments` / `scene.seriesSegments`。

**分段重建的规则**：

1. 先轴段、后系列段（保证两个数组各守其位）。
2. **只重建脏表里标了的行**，没标的一个字节不动。
3. **重建 = 新段对象 ⇒ `cartValid` 自然为 `false`**（结构默认值，不靠人记得清）。
4. 系列段重建后**按 `m_series` 顺序归并一次**（O(S)，S 是系列数）：缺的补、多余的删、顺序对齐。这样 `addSeries` / `removeSeries` 走同一条路，不需要额外的"结构脏"旗标。
5. 段数变化只影响数组项数，**不涉及任何平移**（段是独立项，不是一段连续内存）。

**调用序（时序对齐的唯一依据）**：

```
widget.paintEvent
  → pushContextToLayers()             // 注入 plotArea / camera / projection
  → layer.ensureSceneCollected()      // ① 收集：按脏表重建相应段
  → renderer->render(scene, device)   // ② 绘制：只读段，只写 cart* / visible / cartValid
```

- **widget 通知 layer 准备数据，renderer 只读。** renderer 不反向依赖 layer / widget。
- 收集与绘制**同一帧内不重叠**，所以"边改边画"从结构上不可能发生——也就不需要任何并发保护。

---

### 2.3 编号赋予

**没有需要“赋予”的编号了。** 段号 = 它在 `seriesSegments` 里的下标，由数组位置天然决定；段内图元不需要编号。

举例：轴 2 脊 + 3 个系列

```
axisSegments   [0]=脊A  [1]=脊B                  ← 不编号、不进 ID 帧
seriesSegments [0]=系列X  [1]=系列Y  [2]=系列Z   ← 段号 0/1/2
```

拾取命中系列 Y → 段号 1 → `seriesSegments[1].owner` → 系列 Y。**没有 id、没有偏移、没有查表。**

> 现状：GL 的 `u_baseId` 仍是图元级旧编号（拾取未接线）；段号编码随 §4 一起落地。

---

### 2.4 动态程序编译

- 触发：`(ShaderKind, projection)` 未命中缓存时编译并缓存。
- 投影切换：换程序（不是重编），旧程序保留在缓存里备切回。

> 现状债务：缓存键只看投影类型，`QInterpolatedProjection` 的不同实例会命中同一程序；见 §0.8。
- 拾取：不换程序，只把 `u_pickMode` 置 true。
- 常量注入：细分判据的 `ratio` / 上限用 `.arg()` 写进源码，保证 C++ 与 GLSL 用的是同一份数字。

---

### 2.5 细分（多采样）

**判据（纯 Cartesian，与相机无关）**：

```
c0 = toCartesian(n0);  c1 = toCartesian(n1);  cm = toCartesian((n0+n1)/2)
d  = |cm − (c0+c1)/2|
L  = |c1 − c0|
现状实现不是递归二分，而是按同样判据一次算 k = ceil(d / (ratio·L))，
钳到 [1, SUBDIV_MAX_SEGMENTS=32]，再均匀取 k 段（QPainterChartRenderer.cpp:31-49）。
```

三个性质：

- 只用 `toCartesian`，**不碰 camera / plotArea** → 细分结果与视图无关。
- 与尺度无关：10 单位长和 0.01 单位长的线段得到同样合理的密度。
- 恒等投影下第一层就通过（`d ≡ 0`），可用 `isIdentityMapping` 直接短路。

**上限**：圆心附近这类局部曲率爆炸处，任何固定密度的多边形逼近都会露馅 —— 那是映射本身的缺陷，不该靠无限加密掩盖。所以必须有级数上限（现状 CPU `SUBDIV_MAX_SEGMENTS = 32`，GPU 用硬件上限）。

**两条落点**：

| 后端 | 在哪 | 产物 |
|---|---|---|
| CPU | 变换阶段（`transformNumericToCartesian` 内） | 加密后的 `cartVerts` |
| GPU | TCS 算 level、TES 生成点 | 顶点由硬件产生，**VBO 里只存控制点** |

**失效条件只有 `{段内容, 投影}`** —— 相机完全不参与。因此：

- GL 的顶点数由硬件决定，**VBO 缓存键不含任何视图成分**；
- 相机拖动时，VBO 与细分结果一个字节都不用动。

**参与范围**：

| 形态 | CPU | GPU |
|---|---|---|
| `Path` | 加密 | 加密（`Line` 程序，`isolines` 域） |
| `Grid` | **不加密**（CPU 曲面不细分，既定差异） | 加密（`Grid` 程序，`quads` 域，每格 4 控制点） |
| `Rect` / `Ellipse` / `Polygon` | **不加密**（接受非线性投影下的直边；Rect/Ellipse 现状会被改成 Polygon） | 不加密（Triangle 程序）；目标：`triangles` 域 |
| `TriangleMesh` / `Fan` / `Strip` | 不加密 | 不加密（Triangle 程序）；目标：`triangles` 域 |

---

### 2.6 坐标变换

| 后端 | 做什么 |
|---|---|
| CPU | 逐顶点 `projection->toCartesian(num)` → 写 `cart*`（细分在同一趟里完成） |
| GPU | **空函数**。`cart = glslToCartesian(num)` 在着色器里算（Point/Triangle 在 VS；Line/Grid 在 TES） |

同一套投影的数学存在 C++ 与 GLSL 两份，这是既定事实（着色器无法回调 C++）。一致性靠“同一份常量 + 对照 demo”保证，不做自动对齐测试。

> 现状债务：两份实现目前**没有自动对齐测试**；程序缓存键又只看类型（§0.8），所以两处偏差都可能静默。GLSL 翻译器落地前，至少先做 CPU↔GL 的像素对等测试。

---

### 2.7 裁剪

- **只标 `visible`、永不删元素。** 删了段内下标就抖，拾取与标签组尾全部失效。
- CPU：图元包围盒 vs plotArea（经相机变换后），写 `prim.visible`。
- GPU：`visible` 一律 true，真裁交给硬件。
- **顺序：先裁剪、后细分。** 但细分结果按图元缓存（随段内容/投影失效），所以“先裁后细”不会把细分绑回相机。
- 已知边界误差：外凸曲线在视图边缘可能被切掉最宽约 `ratio × 弦长`（约 0.5%）的一条细边，接受。

---

### 2.8 VBO 打包与上传

**现状**：Grid 已用 `ELEMENT_ARRAY_BUFFER`（每格 4 索引/quads patch）；其余仍走 `glDrawArrays`。**目标**：所有形态统一索引绘制。

| 形态 | 索引派生 |
|---|---|
| `Grid` | CPU：每格 6 索引（2 三角形）；GPU：每格 4 控制点（`i00,i01,i11,i10`）+ `GL_PATCHES`/quads |
| `TriangleMesh` | 直接用 `numIndices`（现状展开后走 `glDrawArrays`） |
| `TriangleFan` / `TriangleStrip` | **目标：打包阶段展开**成三角形列表；现状仍按顺序顶点当三角形列表用（D6） |
| `Polygon` | 三角化后按索引（现状展开后走 `glDrawArrays`） |
| `Rect` | 4 角 → 2 三角形（6 顶点直传） |

**批次归属段，绝不跨段合批。**

> 现状债务：`buildBatches` 每次 render 把轴段/系列段分别拍平后按 `(ShaderKind, markerSize, lineWidth)` 分组——**跨段合批**，与 S7/本节目标不符。相机拖动会导致全量重传；两个 `QPolygonSeries` 的“面/描边”顺序可能被拉平成 `[面0,面1,描边0,描边1]`，违反段序。Fan/Strip 目前仍按顺序顶点当三角形列表用（5 顶点只画出 1 个三角形），也在这轮一起修。

```
struct GLBatch {
    GLuint vao, vbo, ibo;
    GLenum primitive;        // GL_TRIANGLES / GL_LINES / GL_POINTS / GL_PATCHES
    GLsizei indexCount;
    int patchVertices;       // 0 = 非 patch；2 = 线 patch；4 = 网格 patch
    ShaderKind shaderKind;
    float pointSize, lineWidth;
};

struct SegmentBatches { QVector<GLBatch> batches; bool dirty = true; };
QVector<SegmentBatches> m_segmentBatches;   // 与 scene 的段一一对应
```

**重建时机（目标）**：

| 变化 | 动作 |
|---|---|
| 相机动 | **零**。只更新 `u_viewProj` |
| 某系列数据变 | 只重建该段的批次 |
| 轴范围变 | 只重建轴段的批次 |
| 加/删系列 | 增删对应段与其批次项 |

**代价（目标）**：不再跨段合批，draw call 从“约 5 个”变成“段数 × 每段 kind 数”（20 系列约 40 次，可接受；200 系列需重新考虑）。

---

### 2.9 绘制顺序

```
for batch in m_batches:        // 批次序 = 打包顺序 = 轴段在前、系列段在后
    glPatchParameteri(...)（若是 patch）
    draw
```

**现状规则：单趟、批次序。** 曾经的“三趟（Triangle→Line→Point）”会把网格线（Line 趟）压到柱体（Triangle 趟）之上，与“轴在系列之下”的段序相反——代码已明确废弃（`QOpenGLChartRenderer.cpp:620`）。目标（S7）是“批次按段组织”，届时应保持“段序优先”，不要再回到按 kind 分趟。

---

### 2.10 深度与偏置

**不设任何偏置。** 深度该是什么就是什么。

| 项 | 结论 |
|---|---|
| `QChartPrimitive::depth` | **删**（GL 用硬件深度缓冲；CPU 3D 排序每帧现算，存字段等于存一个立即过期的缓存） |
| `depthBias` | **删**（ε 魔法数） |
| `isGrid` / `isDecor` | **删**（当年是为了“网格微靠前”“装饰不测深度”而靠 `depth` 猜出来的补丁；GL 从不写 `depth`，所以这两个判据在 GL 下**恒为 false**，早已是死代码） |
| 同深度谁赢 | `glDepthFunc(GL_LEQUAL)` + 段顺序 → **后画的赢**，与 CPU painter 的“后来者覆盖”同一语义 |

**2D 没有深度可言。** 2D 的投影不产生 z 差异，所有图元深度相同，“谁在上面”完全由**绘制顺序**决定；3D 才是真深度。所以：

- **2D**：不需要造一个假深度，也不需要任何特判 —— 所有图元 z 相同，`GL_LEQUAL` + 段顺序自然得到“后画的赢”，与 CPU painter 的顺序语义完全一致。（哪天想绕开深度测试直接关掉它，结果一样。）
- **3D**：深度由 `u_viewProj` 真实给出，`GL_LEQUAL` 只负责解决同深度平手；CPU 的 painter 排序在同深度时按段序。

一句话：**深度只在 3D 里有意义；2D 的层级就是绘制顺序。**

> 现状补充：3D 半透明分两趟（先不透明写深度，再半透明关深度写），`GLBatch::translucent` 是这条路径的标记；2D 仍单趟。

真共面时没有正确答案，硬塞 ε 只会让问题换个形式出现 —— 那种情况应由图表设计避免。

---

### 2.11 文字标签

**组织**：标签放进 `Segment`，与图元一起重建。**不再有独立的 `labels` 数组。**

| 项 | 依赖 | 重算时机 |
|---|---|---|
| 生成与绑定（文字内容、锚在哪个段、段内哪个图元） | 段内容 | **随所属段的脏**（轴段看 `m_axisDirty`、系列段看对应系列行） |
| 落位（`numericAnchor → cartesianAnchor → 像素`） | 投影 + 相机 | **每次重绘**算一遍（几十 µs，比 `drawText` 便宜三个数量级，不值得缓存） |

**三级绑定，一律不引用全局编号**：

| tier | 判定 | 锚点 |
|---|---|---|
| tier1 显式锚点 | `numericAnchor` 有非 NaN 分量 | 直接投影 |
| tier2 绑定图元 | 锚点全 NaN 且 `segPrim >= 0` | 该段内第 `segPrim` 个图元 |
| tier3 自由标签 | 锚点全 NaN 且 `segPrim == -1` | 该段**最后一个可见图元**的组尾锚点 |

> 现状 `QChartTextLabel::refPrimitiveId` 存的是**场景数组下标**（`QPainterChartRenderer.cpp:119` 直接 `scene.primitives[...]`），段化之后这个下标会变，必须换成段内偏移（`segPrim`）。

**避让迟滞的键**：从“文字 + 字号”改成“`owner` 指针 + 文字”，更稳定。

**既定差异**：GL 后端不渲染 tier3（纯 GPU 无能力）。

> 现状补充：**两个后端的标签都由 QPainter 绘制**（GL 也是覆盖层，不是 GLSL 文字）。tier2 对 Point/Path/Polygon 两后端一致；**只有 Rect/Ellipse 分叉**：CPU 取 `cartRect` 中心，GL 取 `toCartesian(numRect.center())`。非线性投影下两者不同，属已知差异/可统一项。

---

## 第 3 部分 · 契约

- **S1** 段序 = 绘制顺序；`axisSegments` 恒在 `seriesSegments` 之前。
- **S2** 段是更新的原子单位：重建一段不得影响其它段的图元与标签。
- **S3** 段内图元同属一个 `owner`，且最多两种 `ShaderKind`（仅两个例外：轴段、`QPolygonSeries` 的描边段）。
- **S4** 变换/细分 由 `Segment::cartValid` 驱动（失效来源只有两个：**段重建**、**投影变化**）；裁剪由 {相机, plotArea} 驱动，且**永远全量**，不得用 `cartValid` 跳过。
- **S5** 细分只改“供绘制的几何”，**不改段结构、不改图元数量、不改段号**。
- **S6** `visible` 只标 `false`，**永不删元素**。
- **S7** `m_segmentBatches` 与 scene 的段**一一对应**（数量与顺序同步）。
- **S8** 标签随所属段一起重建；绑定用段内偏移或段尾，**不引用段号以外的编号**。
- **S9** 渲染器与拾取器**不得改变段与图元的数量、顺序、所有者**（结构只读）；渲染器**可以写**运行时字段：`seg.cartValid`、`prim.cart*`、`prim.visible`、标签的 `cartesianAnchor` / `visible` / `pixelpos`；**拾取器一个字段都不写**。
- **S10** 拾取的编号 = `seriesSegments` 下标；**不跨帧稳定**；轴段不编码。
- **S11** `cartValid` 是段的运行时位：layer 建段时为 `false`，renderer 算完 `cart*` 置 `true`；投影变化必须把**所有段**置 `false`。判据只能看这个位，**不许拿 `cart` 的值去猜"算没算过"**（`0` / `NaN` 都可能是合法结果）。

### 契约落实（2026-11-22 核查）

| 契约 | 状态 | 说明 |
|---|---|---|
| S1 段序 | ✅ | 轴段/系列段分数组；CPU 按段序展开 |
| S2 段原子 | ✅ | 脏表按行重建 |
| S3 段内 owner/两种 kind | ✅ 收集侧 | GL 跨段合批破坏“段序优先”（见 §2.8 债务） |
| S4 cart/cull 分驱 | ✅ CPU | GL 变换为空、裁剪交给硬件；`cartValid` 只服务 CPU |
| S5 细分不改结构 | ✅ | 但 CPU 变换会把 Rect/Ellipse 原地改成 Polygon（违反 S9） |
| S6 visible 不删元素 | ✅ CPU | GL 恒 true |
| S7 段级批次 | ❌ | 现状全局合批 + 每帧全量重传 |
| S8 标签随段 | ✅ | tier3 GL 不可见是既定差异 |
| S9 结构只读 | ⚠️ | Rect/Ellipse→Polygon 改 type；建议保留类型、绘制期分支 |
| S10 段号拾取 | ❌ | 拾取未实施；GL 的 baseId 目前是图元级旧概念 |
| S11 cartValid | ⚠️ | CPU 正确；GL 变换为空，永不置 true（语义上应视为“CPU 缓存位”） |

---

## 第 4 部分 · 拾取

> 状态：**未实施**。本节是设计目标，不是现状；`QChartHitTester.cpp` 在磁盘上但未进构建，相机缺两个新函数（§0.5）。

### 4.1 `HitResult`

```cpp
struct HitResult {
    QChartSeries* series = nullptr;                 // 空 = 未命中（含命中装饰）
    QVector3D cartesian{Q_QNAN, Q_QNAN, Q_QNAN};    // 命中点（Cartesian）；未命中 = 全 NaN
};
```

- **只给 Cartesian，不给 Numeric。** Cartesian 两后端都能无损失给出；Numeric 需要 `fromCartesian`，而在球/柱下是有损的（接受损失，但把这一步留给调用方，不埋进拾取）。
- **不细化到图元、不细化到数据点。** 因此没有 `dataIndex` 字段。

### 4.2 CPU 路径（近似）

```
hitTest(pixel, scene)
  从后往前遍历系列段（顶层优先）：
    从后往前遍历段内图元：
      visible == false → 跳过
      cart* → 像素（camera->project，与绘制同一条）
      按 type 判覆盖（Point 距离 / Path 点到线段 / Rect·Polygon 包含 / 网格任三角形包含）
      命中 → series = 段.owner
  坐标：
    2D → camera->unproject(pixel).origin（唯一确定）
    3D → 射线与该图元几何求最近点（§4.1 的近似来源）
```

### 4.3 GPU 路径（精确）

**ID 帧 = 颜色附件（RGBA8，存段号）+ 深度附件（D24）**，一次 pass 同时产出“是谁”和“多深”：

```
pickIdAt(pixel)
  若 ID 帧脏 → 用同一批 VBO、同一套变换、开深度测试画一趟
  1×1 回读两样：
    RGB   → 段号 → seriesSegments[段号].owner
    DEPTH → camera->unproject(pixel, depth) → Cartesian 点
```

- **编码的是段号，不是图元号。** 所以不存在“批次重排导致 id 置换”“多顶点图元被切成多个 id”这些问题 —— 段内所有图元共用一个号。
- 一次光栅化同时给出 id 与深度，天然自洽，不依赖主绘制帧的生命周期。
- **ID 帧的失效条件 = {段重建, 视图变化, 投影变化}**：它画的是“位置”，所以相机一动就得重画（这与“VBO 段脏才重建”不是一回事，别混）。
- 轴段不进 ID 帧（既定），因此**被 3D 盒边/网格线挡住的图元仍可能被拾中**（薄线遮挡，接受）。

### 4.4 归属与分派

- `QChartAbstractWidget` 持有 `std::unique_ptr<QChartHitTester> m_hitTester`，与 renderer **成对创建**：CPU 后端 → `QPainterHitTester`（不依赖 renderer）；GL 后端 → `QOpenGLHitTester`（持 renderer 指针，调 `pickIdAt`）。
- widget 只做一次转发：`hitTest(pixel, layer->scene())`。
- **后端开关同时决定渲染与拾取**，禁止混搭。

---

## 第 5 部分 · 已定 / 待定 / 明确不做

### 已定

| 项 | 结论 |
|---|---|
| 脏变量 | `m_layoutDirty`（widget）+ 层脏表（`axis` 行 + 每系列一行）+ `cartValid`（段）；**renderer 无旗标** |
| 部分更新 | `m_dirtySeries` 就是数据脏表；后果落在 `Segment::cartValid` 上；**不给 `QChartSeries` 加字段** |
| 时序 | widget 通知 layer 收集 → renderer 只读；收集与绘制同帧不重叠，无需并发保护 |
| 图元组织 | 段化，值存储；`axisSegments` / `seriesSegments`（均已落地） |
| 编号 | 只剩段号（`seriesSegments` 下标），不跨帧稳定 |
| 细分 | 判据纯 Cartesian、上限、CPU 只加密线类 |
| GL | 4.3；Line/Grid 走 TES（`isolines`/`quads`）；Triangle 不细分；单趟批次序；**段级批次为目标（现状每帧全量）** |
| 深度 | 删字段删偏置，`GL_LEQUAL` + 段序 |
| 标签 | 进段；三级绑定；生成随内容、落位随重绘 |
| 拾取 | `HitResult{series, cartesian}`；GPU 读 id + 深度；CPU 近似 |
| 曲面 | `Type::Grid`（数据描述）；CPU 每格 6 索引，GPU 每格 4 控制点/quads |

### 基线实测（历史：重构前的旧实现，保留作对照）

| 现象 | 数据 |
|---|---|
| 部分收集 = **0%** | 29 / 28 / 44 / 121 次收集，**全部** `FULL rebuild`；系列段在任何相机变化下都被重收 |
| 变换白跑 = **100%** | transform 次数与收集次数相同，而系列段 cart 校验和全程**只有一个值** |
| `layout` 链是通的 | `resizeEvent` → `relayout` → plotArea `0x0 → 632x477` → 立即走完全链 |
| **数据变更不重绘** | 改 series 数据后 10 秒零收集（CPU 两次）；GL/2D 躺了 3 秒被鼠标捎带出来 —— `invalidateData()` 只置旗标，无人 `scheduleRepaint()` |
| 3D 脏源重复 | `rangeChanged → invalidateData` 与视图指纹同时存在，同一变化被记 2~3 次 |
| 内容指纹无效化 | `contentKey` 折进了 `contentRevision`，于是"只要 invalidate 过就必然变化"，拦不住重复收集 |

> 当前（新实现）：脏表驱动的部分收集已落地——改一个系列只重建该段；2D 平移会重建轴段（range 变），系列段不动；投影切换只把 `cartValid` 全体置 false，不重建系列段。GL 侧仍是每帧全量重传（见 §2.8）。

### 待定 / 待办

1. **脏变量落地 —— 已完成（2026-11）**：
   - `collectPrimitives` 已拆成 `collectAxisPrimitives()` / `collectSeriesPrimitives()`，由脏表驱动；
   - 系列段重建后按 `m_series` 顺序归并（O(S)）；
   - `transform` 判据已改为 `!seg.cartValid`；投影变化时全体置 `false`；
   - **重绘收口**已接：`invalidate*` → `scheduleRepaint`（表非空必有 paint 排队）；
   - 2D 内容指纹已删除（`onBeforePaint` 为空）。
2. **Fan/Strip 打包目前是错的**：现在当三角形列表用，5 顶点只画出 1 个三角形。要展开成三角形列表，等动 `uploadBatches` 那一轮一起修（那时有 demo 能验）。
3. **`m_segmentBatches`、两个相机函数、`QChartHitTester` 重写** 均为新增/改动，实施前逐项请示。
4. 逐点样式（现在 markerSize/penWidth 整段统一）：一旦允许逐点不同，段内会按样式裂成多批 —— 属后续。
5. 自由标签的 GL 支持（当轮评估过，定为既定差异，不主动扩大范围）。

### 实现债务与优化（2026-11-22 核查，按优先级）

| # | 项 | 现状 | 影响 | 建议 |
|---|---|---|---|---|
| D1 | GL 每帧全量重建批次 | `drawPrimitives → buildBatches → clearBatches + glBufferData`，与脏表无关 | 相机拖动时全量重传；大图（1M 点）约 16MB/帧 | 段级批次（S7），段脏才重建；相机只更新 `u_viewProj` |
| D2 | 跨段合批 | `uploadBatches` 把整个段数组拍平后按 `(kind, pointSize, lineWidth)` 分组 | 两个 `QPolygonSeries` 的“面/描边”可能变成 `[面0,面1,描边0,描边1]`，违反段序 | 至少“段内分组、按段发射”；目标按段持批次 |
| D3 | Shader 缓存键只看类型 | `typeid(*proj)` + 维度 | 不同 `QInterpolatedProjection` 实例共用程序，曲线静默画错 | 键改为 `glslToCartesian()` 源码哈希/投影 revision |
| D4 | Rect/Ellipse 原地改 type | CPU 非线性投影把 `type` 改成 Polygon，Ellipse 变 4 角矩形 | 违反 S9；拾取/样式/图例将来按 type 分支会读到被改写的类型 | 保留 type；变换阶段填 `cartVerts`，绘制阶段按 `isIdentityMapping()` 分支 |
| D5 | tier2 锚点两后端不同 | CPU 取 `cartRect` 中心；GL 取 `toCartesian(numRect.center())` | 非线性投影下 Rect/Ellipse 标签落点不同 | 统一定义在 Numeric 空间，两边都 `toCartesian(anchor)` |
| D6 | Fan/Strip 打包错误 | 顺序顶点直接当三角形列表 | 5 顶点只画出 1 个三角形 | 打包阶段展开成三角形列表 |
| D7 | 轴信号重复接线 | layer 构造 + `addAxis` 各连一遍；`setRange` 同时发 `rangeChanged`/`styleChanged` | 一次 range 变化触发 2～3 次 `invalidateAxis`（幂等但噪音） | 轴信号只归一个所有者；`setRange` 不再发 `styleChanged` |
| D8 | 逐帧全量统计日志 | `QChartRenderer::render` 每帧遍历全部图元算 `visible/total` | 100 万点时纯为关闭的日志付出 O(N) | 用 `logDirty().isDebugEnabled()` 守卫 |
| D9 | GL 标签覆盖层每帧新建 QImage | `renderLayersGL` 每次分配并透明填充 | 1080p@1.5 DPR 约 12MB/帧 | 复用成员 QImage，尺寸变化才重建 |
| D10 | `QChartGL::registerHost` 未接线 | 产品代码只调用 `program()`；共享上下文/程序池生命周期未生效 | 程序按当前 context 缓存，`unregisterHost` 永远不触发 | 要么在 GL 宿主初始化/销毁时接线，要么删除该 API |
| D11 | GL 拾取遗留程序 | `ShaderKind::Pick` 存在但新拾取未接线 | 旧概念（图元级 baseId）可能被误当契约 | 随 §4 一起重写或先删 |
| D12 | `samplingSegmentsHint` 残留 | 基类仍保留纯虚/虚函数 | 新 2D 管线不再使用，旧 3D 仍依赖 | 3D 迁移时一并删 |

### 测试覆盖（截至 2026-11-22）

- 构建中的单元测试：6 类 / 34 个真实槽；其中 33 个是 support 自测，**只有 1 个产品用例**（`TestWidgetSmoke::cpuContainerRenders`：轴 + 网格 + 像素非空）。
- 未覆盖：Series 收集、脏表/部分更新、投影切换、`cartValid`、裁剪、标签三级绑定、GL 输出与 CPU↔GL 对等、DPR>1、后端切换。
- 集成测试是 `main(){return 0}` 的占位，暂时不纳入结论。

### 明确不做

| 不做 | 理由 |
|---|---|
| CPU 位图缓存 | 触发重算的来源太多，命中率低 |
| “全都没变就跳过”快路径 / 计数器 | 只作排查手段，不留代码 |
| 段内指针 / 生产者常驻持有数组 | 悬垂、失效、读写交错 |
| 段内单图元更新 | 段是原子单位 |
| 深度偏置 | ε 魔法数，掩盖真问题 |
| CPU 曲面细分 | QPainter 逐三角形撑不住，接受粗糙 |
| 轴段拾取 | 无消费者；轴段不进 ID 帧 |
