# S0 测量对象地图（测试到底在量什么）

> 定位：S0 阶段**测量对象**的地图，不是测试计划，也不是断言清单。
> 用途：新增用例前先在这里登记；写断言前先确认「测量对象 / 空间 / 区域 / 阈值」四件事。
> 事实来源：`Test/support/*`、`Test/unit/tests/*`、`docs/testing/test_architecture.md`。
> 状态：2026-11-22 初稿，S0 期间持续追加；后续节按「新增测量项模板」补。

---

## 0. 一句话结论

S0 的单元测试绝大多数在量**量具**（断言、像素统计、事件、日志、夹具、GL 上下文）；
真正在量**图表窗口**的只有 `TestWidgetSmoke::cpuContainerRenders` 一个用例，
而且只量了「plotArea 有墨、左/下轴带各有墨、右下角无墨」。

所以「S0 全绿」的准确含义是：**测量工具可信 + widget 能跑 + 类生命周期正确；不证明绘制正确**。
它不是「Series、脏表、投影切换、GL 输出正确」的证据——那些属于 S1/S3/S4/S7。

### S0 运行事实（2026-11-22，本机）

| 项 | 数值 |
|---|---|
| 测试类 | 6 |
| 真实用例槽 | 34（QTest 另记 12 个 init/cleanup，显示 46 passed） |
| 直接面向产品的用例 | 1（`TestWidgetSmoke::cpuContainerRenders`） |
| 本机跳过 | 0（有真 GL 4.3；CI offscreen 下 GL 类会全 skip） |
| 耗时 | 约 3.7 s |

> 集成测试是 `main(){return 0}` 的占位，不在本文范围。

---

## 1. 四个测量对象

先把「窗口」这个词拆开。不同测试量的是完全不同的东西：

| # | 对象 | 定义 | 谁在用 | **不是什么** |
|---|---|---|---|---|
| O1 | **内存 QImage** | 测试自己 `new` 出来的像素缓冲区，例如 `whiteImage(10,10)` | 绝大多数 `TestSupportPixels` / `Assertions` / `Events` 自测 | 不是窗口；没有 plotArea/轴；不经过 Qt 控件渲染 |
| O2 | **真实 QWidget 的 grab** | `QWidget::grab()` 把控件客户区离屏渲染成 QImage | `grabWidgetSize`、`WidgetFixture::grab()` | 不是屏幕截图；不含窗口边框、标题栏、合成器效果 |
| O3 | **QChartWidget 客户区** | 图表的整个客户区（含边距、plotArea、边框轴） | `TestWidgetSmoke` | 不是 plotArea；plotArea 只是它的一个子矩形 |
| O4 | **QOpenGLWidget 的 FBO** | GL 宿主的帧缓冲，尺寸 = 宿主 device 尺寸 | `GlHostProbe`、`Fbo` 自测 | 不是整个 widget；宿主只覆盖 plotArea |

**关键区别**：O1 量的是数学函数；O2/O3 量的是 Qt 的控件渲染；O4 量的是 GL 的一段帧缓冲。
把 O1 的通过当成 O3 的通过，是当前测试体系最容易产生的误读。

---

## 2. 空间、DPR 与「墨」

### 2.1 logical vs device

| 空间 | 谁用 | 约定 |
|---|---|---|
| logical | `plotArea`、`camera.project(cart, plotArea)`、widget 事件坐标 | 与 DPR 无关 |
| device | `QImage` 像素、`grabWidget`、`Fbo::readPixel`、`GlHostProbe::grabFramebuffer` | 物理像素 |

- `QImage::setDevicePixelRatio()` **不改变像素数**。给 400×300 的图设 DPR=2，不会变成 800×600；QPainter 仍按逻辑坐标映射到左上 400×300 的 device 区域。
  要测 DPR=2，**图像尺寸也要 ×2**，再设 DPR。
- `grabWidget` 返回的图的 `devicePixelRatio()` 是权威值；比较尺寸前不要自己「归一化」成 1。

### 2.2 `dprRect` / `dprPoint`

`dprRect(QRectF logical, dpr)` 的规则：

```
left   = floor(logical.left  * dpr)
top    = floor(logical.top   * dpr)
right  = ceil (logical.right * dpr)
bottom = ceil (logical.bottom* dpr)
```

负宽/负高矩形先归一化。例：`(10.4, 20.6, 100, 50) @1.5 → (15, 30, 151, 76)`。
这条规则决定「一个 logical 区域覆盖了哪些 device 像素」，是 O3 取样的第一步。

### 2.3 「墨」的定义

`inkIn(image, deviceRect)` 逐像素：

1. 把像素 **source-over 合成到背景**（默认白）；
2. 取 RGB 三通道与背景的最大差；
3. `> 25` 记为 1 个「有墨」像素；
4. 返回该矩形内的计数。

推论：

- 透明黑 `(0,0,0,0)` over 白 = 白 → 不算墨；
- 50% 黑 `(0,0,0,128)` over 白 = 灰 → 算墨；
- `(245,245,245)` 与白差 10 → 不算墨；
- `(220,220,220)` 与白差 35 → 算墨。

**「有墨」不等于「画对了」**：一条位置错误的黑线同样有墨。

### 2.4 O2 与 O4 的取样差异

| 对象 | 取样方式 | 尺寸 | DPR |
|---|---|---|---|
| O2 `grabWidget` | `QWidget::grab()` → QImage | 控件客户区 logical × DPR | 图的 DPR 是权威值 |
| O4 `Fbo` | `QOpenGLFramebufferObject::toImage()` | FBO device 尺寸 | 返回 raw image，DPR=1 |
| O4 `GlHostProbe` | `host->grabFramebuffer()` | 宿主 FBO device 尺寸 | 读 `host->devicePixelRatioF()` |

---

## 3. 图表窗口的区域图（O3）

`TestWidgetSmoke` 的实际取样区域：

```
(0,0) ┌──────────────────────────────────────┐
      │  margin(20)                          │
      │    ┌──────────────────────────────┐  │
      │    │                              │  │
      │ L  │          plotArea            │  │   L = 左边框轴带
      │    │   （网格/轴脊的墨）           │  │
      │    └──────────────────────────────┘  │
      │    ────────────────────────────────  │   B = 下边框轴带
      │                                [C]   │   C = 右下 5×5 角
      └──────────────────────────────────────┘
```

| 区域 | logical 矩形 | 期望 | 证明什么 |
|---|---|---|---|
| plotArea | `widget.plotArea()` | 有墨 | 网格/轴脊至少画了非白像素 |
| 左轴带 L | `x ∈ [0, plotArea.left)`，`y ∈ [plotArea.top, plotArea.bottom)` | 有墨 | 左边框轴的轴线/刻度/标签画在 plotArea 外 |
| 下轴带 B | `x ∈ [plotArea.left, plotArea.right)`，`y ∈ [plotArea.bottom, widget.height)` | 有墨 | 下边框轴画在 plotArea 外 |
| 右下角 C | `(width-5, height-5, 5, 5)` | **0 墨** | 边框轴没有侵入右下角 |
| 整个 widget | `widget.rect()` | 图尺寸 = widget 尺寸 × DPR | grab/DPR 尺寸链正确 |

注意：

- `plotArea` 不是常量。它由 margins + 边框轴 `sizeHint`（字体度量）算出；测试读 `widget.plotArea()`，不硬编码。
- 该用例只有左/下两条边框轴，所以右下角应为空；若将来加右/上轴，这个断言需要重新定义。

---

## 4. 逐类测量清单

> 每个用例回答四件事：**构造什么 → 量哪里 → 量什么数据 → 证明/不证明什么**。

### 4.1 `TestSupportAssertions`（5 个）

| 用例 | 构造 | 测量数据 | 证明 | 不证明 |
|---|---|---|---|---|
| `absRelNear` | 纯数值 | `absEq/relEq/near` 在近零点与大数处的取舍 | 容差函数语义正确 | 产品几何 |
| `nanInf` | NaN/Inf | NaN 永不相等；Inf 只同号相等 | 相等语义 | 产品几何 |
| `anglePixel` | 角度/像素 | `angleEq` 回绕；`pixelEq` 绝对容差 | 角度/像素断言 | 产品几何 |
| `pointVecRect` | QPointF/QVector3D/QRectF | `near` 的默认相对/绝对容差 | 复合类型容差 | 产品几何 |
| `colorImage` | 10×10 图 + 1 个黑点 | `compareImages` 的 `total/differing/bounds`；`colorNear` 通道容差 | 图像比较工具 | 真实渲染 |

### 4.2 `TestSupportPixels`（10 个）

| 用例 | 构造 | 测量数据 | 证明 | 不证明 |
|---|---|---|---|---|
| `isInkOpaque` | 单色 | 白/黑/灰相对白的通道差与阈值 25 | `isInk` 阈值 | 产品渲染 |
| `isInkAlpha` | 带 alpha 的单色 | source-over 合成后的颜色 | alpha 语义 | 产品渲染 |
| `inkInDevice` | 10×10 白图，device (4,4) 写 2×2 黑块 | 四个 device 矩形的墨计数（4/0/4/4） | device 区域计数与 clamp | 产品渲染 |
| `inkInLogicalDpr` | 20×20 图，DPR=2，device 4×4 黑块 | logical 区域 → device 像素计数（16） | logical/device 映射 | 真实控件 DPR |
| `inkAllBounds` | 同上 | 全图墨计数与墨包围盒；空白图为 0/空 | 包围盒 | 产品渲染 |
| `dprRectRounding` | 矩形 + DPR 1.5 | floor/ceil 与负矩形归一化 | `dprRect` 公式 | 产品布局 |
| `dprPointMapping` | 点 + DPR 1.5 | floor 映射 | `dprPoint` | 产品布局 |
| `diffDeviceLogical` | 两张 20×20 图，差 1 像素 | `diffInRect/diffInLogicalRect` 计数；尺寸不符返回 -1 | 差异计数 | 产品渲染 |
| `grabWidgetSize` | **普通 QWidget**（非图表），100×80 | grab 图尺寸 = 控件实际尺寸 × DPR | Qt grab + DPR 尺寸链 | 图表内容 |
| `artifacts` | 路径字符串 | basename 消毒、`test_artifacts` 目录存在、`test_temp` 可建 | 产物路径策略 | 产品渲染 |

### 4.3 `TestSupportEventsObservation`（6 个）

| 用例 | 构造 | 测量数据 | 证明 | 不证明 |
|---|---|---|---|---|
| `mouseDrag` | `ProbeWidget` + 合成鼠标事件 | press/move/release 次数、最后坐标；drag 步数 | 事件投递/计数 | 图表交互 |
| `wheelKey` | `ProbeWidget` + 合成 wheel/key | `angleDelta`、key 值 | 事件投递 | 图表交互 |
| `waitForPredicate` | QTimer 置 flag | 谓词等待成功/超时 | 等待工具 | 产品时序 |
| `repaintCounter` | 普通 QWidget + 事件过滤器 | Paint 事件计数 | CPU 控件重绘计数 | GL 宿主重绘 |
| `logCapture` | 全局 message handler | 作用域内/外的日志捕获 | 日志捕获 | 产品日志内容 |
| `batchParser` | **手写**两行 `[BATCH]` 文本 | 字段解析；坏行忽略；`[dirty]` 过滤 | parser 本身 | 真实 GL 输出 |

### 4.4 `TestSupportFixturesDataProbe`（7 个）

| 用例 | 构造 | 测量数据 | 证明 | 不证明 |
|---|---|---|---|---|
| `primBuilders` | `Prim::point/path/rect/grid` | type/num 字段/颜色/行列数 | 图元构造器 | 产品收集 |
| `layer2DFixture` | 轴 ±10、5 刻度、plotArea 400×400、Cartesian | `axisSegments` 非空；`renderCpu(200×150)` 图尺寸；`projectToPixel` 有限 | 夹具能收集轴段、renderer 不崩 | 轴位置/刻度/像素 |
| `layer3DFixture` | 3D 三轴、域盒 ±3、plotArea 400×400 | 同上（`scene3D`） | 3D 夹具不崩 | 3D 正确性 |
| `widgetFixtures` | `WidgetFixture(200×150)`、`Widget3DFixture` | 控件尺寸、grab 尺寸 = 尺寸×DPR；3D grab 非空 | 控件夹具能 grab | 图表内容 |
| `sceneFixture` | 手工 scene：axis Path + series Path，plotArea 400×400 | `renderCpu(200×200)` 非空 | renderer 能消费手工 scene | 任何像素/几何 |
| `dataGenerators` | sine/NaN/scatter/spherical/surface | 数量、端点、NaN 位置、确定性 | 测试数据生成器 | 产品渲染 |
| `probeRenderer` | 手工 scene + `ProbePainterRenderer` | transform/cull/draw 各调用 1 次；`cartValid` 变 true | 四阶段被调用、cartValid 置位 | 变换内容、裁剪结果、绘制像素 |

**几何错位（重要）**：`Layer2DFixture` / `Layer3DFixture` 构造时 scene plotArea = 400×400，
但 `renderCpu` 用 200×150；`SceneFixture` 用 400×400 画进 200×200。
renderer 会按 400×400 投影/裁剪，图像只显示左上角一块，且测试**只断言图非空**。
所以这三个用例目前的准确含义是「plotArea 与图像尺寸不一致时 renderer 不崩」。

### 4.5 `TestWidgetSmoke`（1 个）

| 项 | 内容 |
|---|---|
| 构造 | 400×300 `QChartWidget`；两条 `QValueAxis`（±10，5 刻度）；`QChartLayer`；网格可见 |
| 取样 | `grabWidget` 整控件客户区 device 图 |
| 测量 | plotArea 内 ink>0；左/下轴带 ink>0；右下 5×5 ink==0；图尺寸=控件×DPR；plotArea 非空且在内；CPU 后端；无 GL 宿主；`collectCount>=1` |
| 证明 | 轴/网格至少画出非白像素；边框轴在 plotArea 外；右下无轴侵入；尺寸链正确 |
| 不证明 | 刻度数量/位置；标签文字；轴范围→像素映射；线宽/颜色；Series；交互；部分更新 |

### 4.6 `TestSupportGL`（5 个）

| 用例 | 构造 | 测量数据 | 证明 | 不证明 |
|---|---|---|---|---|
| `glContext` | 离屏 4.3 Core 上下文 | 版本、profile、平台信息 | 平台 GL 能力 | 图表渲染 |
| `fboReadback` | 64×64 FBO，clear 红 | 中心像素、读回图尺寸/DPR | GL clear/readback | 图表渲染 |
| `programProbe` | trivial VS/FS + 坏 shader | 编译/链接成功/失败 | Qt shader 包装 | `QChartGL` 生成的 shader |
| `glError` | 上下文 | `glNoError`、错误串非空 | GL 错误探针 | 图表渲染 |
| `glHostProbe` | 200×150 `WidgetFixture`，切 GL | 宿主就绪、makeCurrent、FBO 尺寸=宿主×DPR | GL 宿主/FBO 几何 | 图表内容/像素 |

> `hasRealGL()` 失败时 5 个用例全部 `QSKIP`；CTest 仍绿。CI offscreen 下这是默认结果。

---

## 5. 判别力分层

| 层级 | 用例 | 说明 |
|---|---|---|
| **真判别** | Assertions 5、Pixels 9/10、Events 5/6、DataGenerators、Prim、ProbeRenderer | 改坏工具/字段会红 |
| **中等** | `TestWidgetSmoke` | 能抓白屏、角落侵入、DPR 尺寸；抓不到刻度/标签/Series |
| **接近同义反复** | `layer2DFixture` / `layer3DFixture` / `sceneFixture` 的 `!image.isNull()`；`Widget3DFixture::grab()` 非空；`GlHostProbe` 非空 | 图是测试自己 new 的，非空是构造保证；只证明「没崩」 |

判断标准：**如果删掉/改坏被测逻辑，这条断言还会不会绿？** 会绿，就不是判别。

---

## 6. 已知盲区（S0 内要消）

1. **夹具绕过生产入口**：`collectAxis()/collectSeries()` 直接调 `collectAxisPrimitives/collectSeriesPrimitives`，不经过 `ensureSceneCollected()`。脏表、清脏行、`scheduleRepaint` 全在后者。
2. **plotArea 与图像尺寸不一致**：见 §4.4；应让 `renderCpu` 同步 plotArea 或默认 400×400。
3. **非空即通过**：多个 `renderCpu` 用例只判 `!image.isNull()`；应至少加 ink/bounds。
4. **真实 widget 的 DPR>1 无覆盖**：只有合成 QImage 的 DPR=2；`grabWidget`/GL 宿主全 DPR=1。
5. **GL 输出无覆盖**：GL 用例只到上下文/FBO/宿主，不读任何图表像素，也不解析真实 `[BATCH]`。
6. **SKIP/QWARN 不是失败**：`hasRealGL` 失败全 skip；`programProbe` 的坏 shader QWARN 仍 exit 0。
7. **失败无产物**：像素/GL 失败不落图、不落批次日志、不落 shader 源码。
8. **3D 夹具与 2D 同库**：3D 不是旧架构；S0 需要 3D 生命周期覆盖，不拆库。

---

## 7. 新增测量项模板

新增任何 S0 用例，先填这张表；填不清就先别写断言。

| 字段 | 说明 |
|---|---|
| 用例 | `Class::method` |
| 测量对象 | O1 内存图 / O2 QWidget grab / O3 图表客户区 / O4 GL FBO |
| 空间 | logical / device / Numeric / Cartesian |
| 区域 | 具体矩形或「全图」；区域从哪来（plotArea / 固定 / 读回） |
| 数据 | 墨计数 / 墨包围盒 / 像素差 / 尺寸 / 字段值 / 调用计数 |
| 阈值 | `ink>0` / `ink==0` / `compareImages` 容差 / 精确相等 |
| 证明 | 这条断言能排除什么错误 |
| 不证明 | 这条断言不能排除什么（必须写） |
| 夹具前提 | plotArea、DPR、投影、相机、tab 是否显式设定 |
| 失败产物 | 失败时保存什么（图/日志/shader） |

---

## 8. 待扩展：生产侧调试钩子（S0 内规划）

> 本节是**规划清单**，不是设计定案。原则：默认零行为变化；不进入脏模型；不改 Scene 结构。

| 能力 | 需要动的生产位置 | 侵入性 | 备注 |
|---|---|---|---|
| 颜色调试（segment/batch/primitive/tessLevel/tessCoord/position） | `QChartGL` 的 FS 生成 + uniform | 低 | 与未来拾取共用编码 |
| 结构化日志（frame/owner/segIndex/segRev/programId） | `QChartRenderer` / `QOpenGLChartRenderer` | 低 | 必须带稳定 owner key，不能只带段下标 |
| 失败不静默（S0 限 qCDebug/qCWarning） | `QChartRenderer::render` 两后端 | 低 | S0 只加日志；计数/首错码结构体需单独批准，后置 |
| 覆盖层开关 | 渲染阶段拆分/测试子类 | 低 | 生产不必加 flag；测试用 phase probe |
| Shader dump / override | `QChartGL` | 中 | debug 目录；`#line` 映射 |
| Wireframe / no-tess | `QOpenGLChartRenderer` 打包/绘制 | 中 | 定位 TCS/TES 问题 |
| GL 状态守卫 | `QOpenGLChartRenderer` | 中 | 防 QPainter overlay 遗留状态 |
| 失败产物 | 测试 support | 零 | 图 + 批次日志 + shader 源码 |

**待定问题**：

- 调试钩子放 renderer 成员、`RenderOptions` 参数，还是 debug 单例？
  （`render()` 签名改动 vs 零签名改动 vs 环境变量，各有代价。）
- 颜色模式是否与拾取编码共用同一套 `DebugColorMode`？
- Shader override 是否允许运行时热替换，还是只做“启动时 dump + 手动替换”？
- 这些钩子是否只编进 Debug 构建，还是始终存在但默认零开销？

---

## 9. 变更记录

| 日期 | 变更 |
|---|---|
| 2026-11-22 | 初稿：四个测量对象、空间/DPR/墨、区域图、6 类逐用例清单、判别力、盲区、模板、调试钩子规划 |
| 2026-11-22 | 追加 §10：S0 端到端实施计划（现状盘点、P0–P6、文件改动面、测试清单、验收、变异反证） |
| 2026-11-22 | §10 按 §7 模板展开新增用例；S0 边界收窄为“widget 运作 + 类生命周期 + 竖线连通（不判图像正确）”；追加 §11 命名约定、§12 生命周期矩阵 |
| 2026-11-22 | 按反馈再收窄：S0 不做独立竖线；不拆 CPU/GL/2D/3D 库；修正“3D=旧架构”的说法；命名只采纳 `Prim`/文件/类拆分等 |
| 2026-11-22 | 3D 生命周期纳入 S0（S7 只做 3D 绘制/GL 产品）；生命周期矩阵扩展为“构造×持有×注册×销毁×挂起事件”；W2+W3 首测，W9 降为次要 |

---

## 10. S0 端到端实施计划

> 本节是 S0 的**实施手册**，不是新的切片。S0 仍按 `test_architecture.md` §8 的定义：
> **support 全量 + 自测 + 构建接线 + 2D widget/line CPU 冒烟**。
> 不设 S0.5；所有环境加固都在 S0 内完成。
>
> 读者假设：接手的人从零开始执行 S0，需要知道**先做什么、改哪个文件、怎么验收、什么不做**。

### 10.0 S0 完成定义（一句话）

**S0 完成的标志不是“测试全绿”，也不是“图像正确”，而是三件事：**

1. **测试环境能正确地红**：夹具走生产入口、几何自洽、失败有产物、SKIP/QWARN 会失败、测量对象写清楚；
2. **widget 能正常运作**：构造、show、grab、resize、析构不崩；
3. **widget 内部类的生命周期正确（2D + 3D）**：axes / layer / series / projection / renderer / GL host 在**构造方式、持有方式、注册方式、销毁顺序、挂起事件**下无 UAF、悬垂、双重释放、泄漏。

**S0 不设独立竖线/绘制链路验证**；绘制正确性在 S1–S7 逐步补。S0 只要求 widget 能跑、类生命周期正确。
**S0 不要求图像正确、映射精确、Series/脏表/投影矩阵成立**——那些属于 S1–S7。

### 10.1 现状盘点（已有 / 需改 / 新增）

图例：✅ 已有且可用；🟡 已有但需修；⬜ 新增。

| # | 项 | 状态 | 说明 |
|---|---|---|---|
| B1 | `QChartTestSupport` 静态库 | ✅ | 9 个模块已接入 |
| B2 | `QChartUnitTests` 单一入口 | ✅ | 保留单入口；GL 类排最后 |
| B3 | CPU/GL 测试拆分 | 不做 | 单目标 + GL-capable job 的严格 `skipped==0` 门禁 |
| B4 | CTest 注册 | ✅ | 但 integration 是恒绿占位（S0 不动，见 §10.9） |
| B5 | SKIP 门禁 | ⬜ | 现在 offscreen 下 GL 全 skip 仍绿 |
| B6 | QWARN 门禁 | ⬜ | `-maxwarnings 0` 实测不因 QWARN 失败 |
| B7 | offscreen 环境 | 🟡 | 仅非 Windows 设置；Windows 仍开真窗口 |
| B8 | DPR 变体 | 后置 | S0 不做；DPR 正确性属于 S1/S6 |
| S1 | Assertions | ✅ | 5 个用例 |
| S2 | Pixels | ✅ | 10 个用例 |
| S3 | Events | ✅ | 6 个用例；`RepaintCounter` 只覆盖 CPU 控件 |
| S4 | Observation | ✅ | `[BATCH]`/`[dirty]` 解析已有 |
| S5 | Fixtures | 🟡 | 生命周期顺序、plotArea/图像尺寸错位、绕过脏表入口；S0 还需要 widget/layer/axis/series 的销毁顺序变体 |
| S6 | DataGenerators | ✅ | 5 类数据 |
| S7 | ProbePainterRenderer | ✅ | 四阶段计数 |
| S8 | CountingProjection | 可选 | 供 PipelineSmoke/后续 S4 断言“只调了某段”；S0 非必需 |
| S9 | GL support（context/FBO/program/host） | ✅ | 5 个用例；无产品像素 |
| S10 | 失败产物 | 🟡 | `Artifacts` 有路径/临时目录；无 `ArtifactScope` |
| S11 | Wireframe 生成器 | ✅ | `QChartPrimitive.h::generateWireframe` 已存在；缺测试 |
| P1 | `QChartDebug` 分类 | 🟡 | 分类散落在各 .cpp；无统一配置/帧上下文 |
| P2 | 结构化日志 | ⬜ | 只有零散 `[dirty]`/`[BATCH]` |
| P3 | 静默失败观测 | 🟡 | S0 只允许加 qCDebug/qCWarning；不新增公共诊断结构 |
| P4 | 逐帧 O(N) 日志 | 🟡 | `QChartRenderer::render` 无条件统计 visible/total |
| T0 | `TestWidgetLifecycle` | ⬜ | **S0 首优先**：2D 构造/持有/注册/销毁/挂起事件矩阵 |
| T0b | `TestWidget3DLifecycle` | ⬜ | **S0 首优先**：3D 同构生命周期矩阵（不留 S7） |
| T1 | `TestWidgetSmoke` | 🟡 | 只判“widget 能跑/有绘制调用”，不判图像正确 |
| T2 | `TestPipelineSmoke` | 后置 | 竖线/绘制链路验证移出 S0，归 S1–S7 |
| T3 | `TestDebugObservability` | ⬜ | 验证 QChartDebug 分类/帧日志/静默失败可见 |
| T4 | `TestWireframeGenerator` | 后置 | 归 S7；S0 不做渲染链路 |
| T5 | DPR 冒烟 | 后置 | 归 S1/S6；S0 不做图像/DPR 正确性 |
| T6 | 失败产物验证 | ⬜ | 故意红一次，确认图/日志落盘 |
| D1 | 本文档 | ✅ | 测量对象地图 |
| D2 | S0 实施计划 | ✅ | 本节 |
| V1 | 多工具链验证 | 🟡 | MSVC/MinGW 已跑；Linux/GL job 未固定 |
| V2 | 变异反证 | ⬜ | 无记录 |

### 10.2 S0 目标

1. **构建可信**：support 库、CPU 测试、GL 测试、CTest 注册、标签、门禁脚本齐全；没有“注册了但从不失败”的测试。
2. **量具可信**：断言/像素/事件/日志/夹具/GL 探针自身有自测；夹具走生产入口且几何自洽。
3. **失败可信**：SKIP、意外 QWARN、断言失败都能让 CI 红；失败自动保存现场。
4. **观测可信**：`QChartDebug` 有统一分类/配置/帧日志；两后端有统一的日志观测（qCDebug/qCWarning）。S0 不新增公共诊断结构。
5. **widget 可运行**：能构造/show/paint/grab/resize/析构不崩；**不要求图像正确**，也不设独立绘制链路测试。
6. **生命周期正确（2D + 3D）**：axes / layer / series / projection / renderer / GL host 在各种构造方式、持有方式、注册方式、销毁顺序、挂起事件下无 UAF、悬垂、双重释放、泄漏；这是 S0 的产品侧核心交付。**3D 生命周期也在 S0，不留到 S7。**
7. **文档可信**：每个构建中的用例在本文档有测量对象、区域、数据、证明/不证明。

### 10.3 S0 非目标（明确留给后续切片）

- **图像正确性**：S0 不要求“画对”；映射、刻度位置、标签文字、绘制顺序、DPR 的像素正确性在 S1/S2/S5/S6/S7。
- S1：相机与投影的完整矩阵（`project/unproject`、fit、极坐标、插值投影）。
- S2：轴类型矩阵、刻度算法、边框轴全组合。
- S3：Series 收集（2D 四类 + 3D 三类）。
- S4：Layer 脏表/段生命周期/`cartValid` 的完整契约测试（S0 只验证“类不崩/生命周期”，不验证脏表语义）。
- S5：Renderer CPU 全矩阵。
- S6：Widget 2D 交互/更新链。
- S7：3D 绘制/GL 产品渲染、CPU↔GL 对等、程序变体、wireframe 调试视图（**3D 生命周期已归 S0**）。
- S8：Bench。
- 拾取、图例、主题、动画：不在本管线。
- 集成测试：按用户要求暂不管；但它的恒绿占位是已知问题，S0 不修。

### 10.4 实施顺序（P0–P6）

#### P0：构建与门禁（先把“红”做出来）

| 任务 | 文件 | 验收 |
|---|---|---|
| P0-1 单一测试目标 | `Test/unit/CMakeLists.txt`、`main.cpp` | **不拆 CPU/GL 库/目标**；保留一个 `QChartUnitTests` |
| P0-2 严格 skip 门禁 | CTest 包装/脚本 | GL-capable 机器跑全量并要求 `skipped==0`；无 GL 机器用 `-test` 过滤或标签，不参与门禁 |
| P0-3 SKIP 门禁实现 | 新增 `scripts/check_qtest_output.cmake`（或等价脚本）；`add_test` 包装 | 解析 `-o results.txt,txt` 的 `Totals: ... skipped`；`ALLOW_SKIP=0` 时 `skipped>0` 即失败 |
| P0-4 QWARN 门禁 | 各测试类 `initTestCase` | 无预期警告的类调用 `QTest::failOnWarning()`；预期警告用 `QTest::ignoreMessage` |
| P0-5 offscreen 统一 | `Test/unit/CMakeLists.txt` | CPU 测试在所有平台设 `QT_QPA_PLATFORM=offscreen`（若平台支持） |
| P0-6 产物目录约定 | `Test/support/Artifacts.*` | `test_artifacts/<Class>/<method>/<timestamp>/`；默认只保留最近 N 次 |

**P0 完成标准**：故意让一个 GL 用例 QSKIP，门禁红；故意产生一个 QWARN，门禁红；CPU 测试不依赖窗口。

#### P1：支撑库可信（把量具修好）

| 任务 | 文件 | 验收 |
|---|---|---|
| P1-1 夹具生命周期 | `Test/support/Fixtures.h` | `Layer2DFixture`/`Layer3DFixture` 的 `projection` 声明在 `layer` **之前**；析构顺序有注释 |
| P1-2 夹具几何自洽 | `Test/support/Fixtures.cpp` | `renderCpu(size)` 同步 `scene.plotArea`，或提供 `renderCpuAt(plotArea,size)`；禁止 400×400 plotArea 画进 200×150 |
| P1-3 生产入口 | `Fixtures.*` | 新增 `collectProduction()` 调 `ensureSceneCollected()`；保留直接 collect 作为底层入口 |
| P1-4 计数投影 | 新增 `Test/support/CountingProjection.*` | 能统计 `toCartesian/fromCartesian` 调用次数；能 reset |
| P1-5 产物作用域 | `Test/support/Artifacts.*` | `ArtifactScope`：`recordImage/recordText/recordEnv`；`QTest::currentTestFailed()` 时 flush |
| P1-6 日志工具 | `Observation.*` | 增加按分类/关键字过滤；保留 `[BATCH]` 解析；可选 `[FRAME]`/`[dirty]` 解析 |
| P1-7 GL 环境快照 | `GL.*` | `glEnvironmentSnapshot()` 返回 vendor/renderer/version/DPR/格式 |
| P1-8 3D 夹具 | `Fixtures.h` | **不拆库**：3D 也走图元收集，不是旧架构；S0 需要 3D 生命周期夹具（同库，不拆分） |

**P1 完成标准**：现有 support 自测仍绿；新增工具自测；夹具渲染不再靠 `!image.isNull()`。

#### P2：生产侧可观测性（最小侵入）

| 任务 | 文件 | 验收 |
|---|---|---|
| P2-1 QChartDebug 统一 | `include/utils/QChartDebug.h` | 分类集中声明；`QChartDebugConfig` 从 env 读取并可测试重置；帧上下文/帧计数器 |
| P2-2 日志宏 | `QChartDebug.h` | `QCHART_LOG_ENABLED(cat)` / `QCHART_LOG(cat,...)`；关闭时不构造字符串 |
| P2-3 静默失败日志 | `QChartRenderer.*`、两后端 | 静默 return 前加 qCWarning/qCDebug；不新增结构体；测试用 `LogCapture` 断言 |
| P2-4 结构化日志 | `QChartRenderer.cpp`、`QPainterChartRenderer.cpp`、`QOpenGLChartRenderer.cpp`、`QChartAbstractLayer.h`、`QChartGL.cpp` | frame begin/end、collect、transform、batch、program、error；字段见 §2.2 |
| P2-5 去掉逐帧 O(N) | `QChartRenderer.cpp` | 日志关闭时不做全图元统计；计数改为增量观测变量（不改既有逻辑） |
| P2-6 覆盖层配置位 | `QChartDebug.h`（定义）、`QChartAbstractWidget.cpp`/`drawLabels`（S7 接线） | S0 只定义，不改变行为 |

**P2 完成标准**：同一场景在日志开/关下像素一致；日志可断言；日志关闭无 O(N)；不改变既有分支/几何/输出。

#### P3：widget 生命周期（S0 的产品侧交付物）

> P3-1 生命周期矩阵不依赖 P2 观测，可在 P1 完成后**先做**；P2 随后。
> S0 不设独立“竖线/绘制链路”验证；绘制正确性在 S1–S7 逐步补。

| 任务 | 文件 | 验收 |
|---|---|---|
| P3-1 `TestWidgetLifecycle`（2D） | 新增 `test_widget_lifecycle.*` | **首优先**：widget/layer/axes/series/projection/renderer 的构造×持有×注册×销毁×挂起事件矩阵；无 UAF、悬垂、双重释放、泄漏；可选 ASAN/Application Verifier |
| P3-2 `TestWidget3DLifecycle`（3D） | 新增 `test_widget3d_lifecycle.*` | 3D widget/layer/axes/series/projection/renderer/GL host 的同构生命周期矩阵；**3D 生命周期在 S0，不留 S7** |
| P3-3 `TestWidgetSmoke`（最小化） | `Test/unit/tests/test_widget_smoke.cpp` | 构造/show/paint/grab/resize/析构不崩；plotArea 非空；有绘制调用；**不判**墨/映射/文字/顺序 |
| P3-4 `TestDebugObservability` | 新增 `test_debug_observability.*` | 默认 qCDebug 关闭；开启后能看到 frame/collect/transform 行；静默 return 有可见日志 |
| P3-5 失败产物验证 | 测试基类/scope | 故意让 P3-1 的销毁顺序断言红一次，确认 `frame.png`/`env.txt`/日志落盘；恢复 |

**P3 完成标准**：生命周期矩阵全绿；widget 能完成一次 paint/grab/析构；红时能拿到现场。
**P3 不验收**：任何绘制正确性/映射/DPR/顺序；`TestPipelineSmoke`/wireframe 不在 S0。
**纪律**：若生命周期矩阵首次运行就红，按 `test_architecture.md` §6 停下报告（用例、期望 vs 实际、最小复现、疑似位置、影响面），不继续后续测试。

#### P4：GL 环境（不做产品 GL 渲染）

| 任务 | 文件 | 验收 |
|---|---|---|
| P4-1 GL 独立目标 | `Test/unit/CMakeLists.txt`、`gl_main.cpp` | `QChartGLTests` 只含 GL 类；无 GL 机器可单独 skip/不跑 |
| P4-2 SKIP 门禁 | P0-3 脚本 | GL job `ALLOW_SKIP=0`；CPU job 不跑 GL |
| P4-3 警告治理 | `test_test_support_gl.cpp` | `programProbe` 的坏 shader 用 `ignoreMessage` 命中两条 QWARN；其余类 `failOnWarning` |
| P4-4 环境快照 | `GL.*` / `ArtifactScope` | 失败时保存 vendor/renderer/version/DPR/格式 |
| P4-5 CPU/GL support 拆分（建议） | `Test/support/CMakeLists.txt` | CPU 测试不再链接 `Qt6::OpenGL/OpenGLWidgets`；GL 单独 support（若时间紧可推迟并记债） |

**P4 完成标准**：GL job 在真 GL 机器上 0 skip；无 GL 机器上 GL job 不参与或明确失败；CPU 测试不依赖 GL 库（若做 P4-5）。

#### P5：文档与测量表收口

| 任务 | 文件 | 验收 |
|---|---|---|
| P5-1 测量表补行 | 本文档 §4 | 每个构建中的用例都有对象/空间/区域/数据/证明/不证明 |
| P5-2 绿的含义 | 本文档 §10.6 | 写清 S0 绿能说明什么、不能说明什么 |
| P5-3 调试钩子契约 | 本文档 §8（草稿） | 配置所有权/日志 schema/变体/产物触发点定稿 |
| P5-4 变更记录 | 本文档 §9 | 追加 S0 实施记录 |

#### P6：最终验证（DoD）

| 验证 | 方式 | 通过标准 |
|---|---|---|
| 构建 | MSVC + MinGW | 0 error；测试目标全部生成 |
| CPU 测试 | CTest `cpu` | 0 failed；0 unexpected QWARN |
| GL 测试 | 真 GL 机器 CTest `gl` | 0 failed；**0 skipped** |
| SKIP 门禁 | 故意 QSKIP | GL job 红 |
| 警告门禁 | 故意 QWARN | 对应类红；预期警告用 ignoreMessage 时绿 |
| 产物 | 故意红一次 | 图/日志/env 落盘，路径可读 |
| 变异 | 见 §10.7 | 每条变异都红；恢复后 sha256 一致 |
| 测量表 | 人工审阅 | 每个用例都有“不证明”栏 |

### 10.5 文件改动总表

> 只列 S0 会碰的文件；“新增”是建议文件名，可在实施时微调。

| 区域 | 文件 | 动作 | 阶段 |
|---|---|---|---|
| 构建 | `Test/unit/CMakeLists.txt` | 单一目标、严格 skip 门禁、env | P0 |
| 构建 | `Test/unit/main.cpp` | 保留单入口；GL 排序 workaround 可留 | P0 |
| 构建 | 新增 `scripts/check_qtest_output.cmake` | 解析 Totals，SKIP 门禁 | P0 |
| 构建 | `Test/CMakeLists.txt` | 注册新测试目标/标签 | P0 |
| Support | `Test/support/Artifacts.h/.cpp` | `ArtifactScope`、env、flush | P1 |
| Support | `Test/support/Fixtures.h/.cpp` | 生命周期、几何、`collectProduction`；不拆库 | P1 |
| Support | 新增 `Test/support/CountingProjection.h/.cpp` | 计数投影 | P1 |
| Support | `Test/support/Observation.h/.cpp` | 分类过滤/帧日志解析 | P1 |
| Support | `Test/support/GL.h/.cpp` | 环境快照 | P1/P4 |
| Support | `Test/support/CMakeLists.txt` | 保持单库；不拆 CPU/GL | P0 |
| 产品 | `include/utils/QChartDebug.h` | 分类、配置、帧日志宏（仅观测） | P2 |
| 产品 | `include/core/QChartRenderer.h` / `src/core/QChartRenderer.cpp` | 帧日志、去 O(N)；不新增诊断结构 | P2 |
| 产品 | `src/core/QPainterChartRenderer.cpp` | transform/静默失败日志 | P2 |
| 产品 | `src/core/QOpenGLChartRenderer.cpp` | batch/error 日志（观测） | P2 |
| 产品 | `include/layers/QChartAbstractLayer.h` | collect 日志/观测变量 | P2 |
| 产品 | `src/core/QChartGL.cpp` | program 缓存/编译日志 | P2 |
| 产品 | `src/core/QChartAbstractWidget.cpp` | 覆盖层配置位（S7 接线） | P2 |
| 测试 | 新增 `test_widget_lifecycle.*` | **首优先**：2D 构造×持有×销毁×挂起事件矩阵 | P3 |
| 测试 | 新增 `test_widget3d_lifecycle.*` | **首优先**：3D 同构生命周期矩阵 | P3 |
| 测试 | `Test/unit/tests/test_widget_smoke.cpp` | 最小化：构造/paint/grab/析构；不判墨/映射 | P3 |
| 测试 | 新增 `test_debug_observability.*` | 日志/静默失败可见 | P3 |
| 测试 | `Test/unit/tests/test_support_gl.cpp`（由 `test_test_support_gl.cpp` 改名） | 警告治理 | P4 |
| 文档 | 本文档 | 测量表/计划/契约/记录 | P5 |

### 10.6 新增测试清单（按 §7 模板展开）

> §7 的模板字段：测量对象 / 空间 / 区域 / 数据 / 阈值 / 证明 / 不证明 / 夹具前提 / 失败产物。
> 下表是 S0 新增用例的完整展开；每个用例落地后，再在 §4 补一行同样字段的简表。

| 用例 | 测量对象 | 空间 | 区域/输入 | 数据 | 阈值 | 证明 | 不证明 | 夹具前提 | 失败产物 |
|---|---|---|---|---|---|---|---|---|---|
| `TestWidgetLifecycle::*` | QObject 拓扑（widget/layer/axis/series/projection/renderer） | 不涉及像素 | 2D 构造×持有×注册×销毁×挂起事件矩阵（见 §12） | 对象存活、QPointer、信号连接数、ASAN 报告、paint 后是否访问已销毁对象 | 无 UAF/悬垂/双重释放/泄漏 | 2D 类生命周期契约 | 不证明任何渲染 | 栈/堆/父子/unique_ptr | ASAN/日志/销毁顺序记录 |
| `TestWidget3DLifecycle::*` | QObject 拓扑（3D widget/layer/axes/series/projection/renderer/GL host） | 不涉及像素 | 3D 同构矩阵（见 §12） | 同 2D，另含 GL host/上下文/程序池 | 无 UAF/悬垂/双重释放/泄漏 | 3D 类生命周期契约 | 不证明 3D 绘制 | 栈/堆/父子/unique_ptr | ASAN/GL 环境/日志 |
| `TestWidgetSmoke::cpuContainerRenders`（最小化） | O3 图表客户区 | logical | plotArea、控件客户区 | `collectCount`/paint 次数、不崩 | `>=1` | widget 能构造/paint/grab/析构 | 不证明图像/映射/文字/顺序 | 400×300，双轴 Bottom/Left，CPU 后端 | `frame.png`、`env.txt` |
| `TestDebugObservability::*` | 日志流 | 不涉及像素 | frame/collect/transform 事件 | 日志行是否存在、字段是否完整 | 精确匹配关键字/计数 | 观测链可用、静默失败可见 | 不证明渲染正确 | 简单场景 + `LogCapture` | `frame.log` |
| 失败产物验证 | 测试 harness | 不涉及像素 | 故意失败的断言 | 产物文件存在、路径可读 | 存在性 | 红时能拿到现场 | 不证明产品 | 任意用例 | 强制失败一次 |

> 新增用例前先填满上表；填不出「不证明」栏，说明断言还不够具体。

### 10.7 变异反证清单（S0 必做）

恢复方式：改回后对关键文件做 sha256 校验，或 `git diff` 人工确认（**不执行 git 写操作**）。

| # | 变异 | 期望红 | 验证点 |
|---|---|---|---|
| M1 | 栈上 layer 先于 widget 销毁 | `TestWidgetLifecycle` 红（UAF/ASAN） | layer 生命周期 |
| M2 | axis 先于 layer 销毁，随后 collect | `TestWidgetLifecycle` 红 | axis 生命周期 |
| M3 | series 先于 layer 销毁，随后 collect | `TestWidgetLifecycle` 红 | series 生命周期 |
| M4 | widget 先于 layer 销毁，layer 随后置脏 | `TestWidgetLifecycle` 红（若 scheduleRepaint 未解绑） | 反向生命周期 |
| M5 | 在 `[FRAME]`/`[dirty]` 删一个字段 | `TestDebugObservability` 红 | 日志 schema |
| M6 | 让一个 GL 用例 QSKIP | GL job 门禁红 | SKIP 门禁 |
| M7 | 故意 qWarning | `failOnWarning` 类红；预期警告用 ignoreMessage 绿 | 警告门禁 |
| M8 | 让一个断言失败 | 产物落盘 | 失败现场 |
| M9 | 3D layer/axis 先于 3D widget 销毁，随后 paint | `TestWidget3DLifecycle` 红 | 3D 生命周期 |

### 10.8 风险、依赖与待拍板

| 项 | 风险/说明 | 处理 |
|---|---|---|
| 生产代码改动 | **仅允许加 qCDebug/qCWarning 等观测代码**；不改变行为、不新增公共结构 | 每步跑全套；默认关闭时零成本；需要新增结构时单独请示 |
| QTest 警告语义 | `-maxwarnings` 不构成失败；`failOnWarning` 需要 Qt 版本支持（6.2+ 应可用） | 用 `failOnWarning` + `ignoreMessage`；不依赖 `-maxwarnings` |
| SKIP 门禁 | QTest 的 skip 不一定返回非 0 | 用输出解析/包装脚本；最严格 job 全量、`skipped==0` |
| GL 平台 | 4.3 在 offscreen/CI 可能不可用 | GL-capable 机器跑全量并要求 0 skip；无 GL 机器用 `-test` 过滤 |
| DPR | `QT_SCALE_FACTOR` 是进程级；S0 不测 | 后置到 S1/S6 |
| 不拆库 | 单库/单目标；3D 非旧架构 | 按 §10.8.1；只在 CTest 层做 skip 门禁 |
| 产物体积 | 大图/多次运行会堆积 | 只保留最近 N 次；PNG；失败才存 |
| 范围蔓延 | S0 很容易滑进 S1/S4 | 以 §10.3 非目标为准；新增用例先问“属于哪个切片” |

#### 10.8.1 不拆库：决定与理由

**1. 3D 不是旧架构**

- 3D 也走图元收集（`QChartLayer3D` / `QChartScene` / `QChartPrimitive`）。**S0 覆盖 2D+3D 生命周期**；S7 只接 3D 绘制/GL 产品测试。
- 因此**不按“legacy 3D”拆库**；`Fixtures.h` 保持 2D/3D 同库。**S0 同时新增 2D 与 3D 生命周期用例**；S7 只接 3D 绘制/GL 产品测试。

**2. 不拆 CPU/GL 库/目标**

- **方案**：单一测试目标；最严格的一侧（GL-capable job）要求 `skipped==0`；无 GL 机器用 `-test`/标签过滤，不参与门禁。
- **理由**：拆库麻烦；而且根 `QChartWidget` 本身 `PUBLIC` 链接 `Qt6::OpenGL`/`Qt6::OpenGLWidgets`，仅拆 support 也不能让 CPU 测试彻底脱离 GL 模块。真正去 GL 需要改产品库链接可见性/拆产品库，属于构建接口变更，不在 S0 的“仅观测代码”约束内，后置。
- **代价**：无；保留单库/单目标，只在 CTest 层做 skip 门禁。

**3. 观测变量**

- 帧计数、日志字段、计数变量属于观测代码，可以加；已有生产分支/几何/输出不改。
- 需要新增公共诊断结构时，单独请示，不混进 S0。

### 10.9 明确不在 S0

- **图像正确性**：映射、刻度位置、标签文字、绘制顺序、DPR 的像素断言（S1/S2/S5/S6/S7）。
- **独立竖线/绘制链路验证**（`TestPipelineSmoke`、wireframe 调试视图）；S0 只验证 widget 能跑、生命周期正确。
- 任何 Series 收集（`QLineSeries`/`QScatterSeries`/`QBarSeries`/`QPolygonSeries`）。
- 脏表的完整契约（只重建某段、`cartValid` 失效矩阵、投影切换、二次 transform 跳过）。
- 相机/投影矩阵、轴类型矩阵、边框轴全组合。
- 交互（拖动/滚轮/悬停）、图例、主题、导出、动画、拾取。
- 3D 绘制正确性、GL 产品像素、CPU↔GL 对等（**3D 生命周期在 S0**；S7 只接 3D 绘制/GL 产品测试）。
- GL 程序变体、shader dump/override、颜色调试、wireframe 调试视图（wireframe 生成器本身已有，仅补测试）。
- 集成测试（恒绿占位保持现状，不在 S0 修）。
- 性能 bench（S8）。

### 10.10 一页回顾

```
P0 门禁（红得起来；单库/单目标 + 严格 skip）
  → P1 量具（夹具/产物/计数/GL 快照；不拆库）
    → P2 观测（QChartDebug 日志 + 帧计数；不改既有逻辑）
      → P3 生命周期（widget/layer/axis/series/renderer；不做绘制链路）
        → P4 GL 环境（自测 + skip 门禁，不做产品像素）
          → P5 文档（测量表/契约/记录）
            → P6 收口（多工具链 + 0 skip + 变异反证）

---

## 11. 测试侧命名约定与现状清单

> 目标：测试代码的命名和生产端一样有逻辑：**角色 + 动作 + 期望**，不按缩写/历史批次命名。
> 本节只盘点，不执行重命名；重命名在 S0 的 P1/P3 随文件改动一起做。

### 11.1 约定

| 类别 | 规则 | 反例 | 正例 |
|---|---|---|---|
| 测试类 | `Test<Subject>`；support 自测 `TestSupport<Module>` | `TestSupportFixturesDataProbe`（三件事混一起） | `TestSupportFixtures` / `TestSupportDataGenerators` / `TestSupportProbeRenderer` |
| 测试方法 | 新用例优先行为句：`<subject><action><expectation>`；**已稳定的旧名不强制改** | 新用例写成 `layer2DFixture()` | `fixtureCollectsAxisSegments()` |
| 断言函数 | 谓词用 `is/has`，计数用 `count`，查询用名词 | `near`（动词不明） | `isNear` / `countInk` / `inkBounds` |
| 夹具 | `<Subject><Dimension>Fixture` | `WidgetFixture` / `Prim` | `Widget2DFixture` / `PrimitiveBuilder` |
| 文件 | 产品测试 `test_<subject>.cpp`；support 自测 `test_support_<module>.cpp` | `test_test_support_pixels.cpp` | `test_support_pixels.cpp` |
| 缩写 | **不重命名现有 `Gl*`/`Fbo`**；新代码参考 Qt 的 `GL`/`gl` 约定 | — | 新类用 `GL...`，新函数用 `gl...` |
| 日志实体 | **保留** `BatchLogEntry` / `parseBatchLogs` / `dirtyLogLines`；不强制复数化 | — | — |
| 命名空间 | `qchart_test` 统一 | 混用全局/命名空间 | 全部在 `qchart_test` |

### 11.2 现状清单（构建中的测试 + support）

| 现名 | 问题 | 建议 | 决定 |
|---|---|---|---|
| `test_test_support_*.cpp` | 双 `test`，读起来像“测试测试” | `test_support_<module>.cpp` | **采纳** |
| `TestSupportFixturesDataProbe` | 一个类测夹具+数据+探针三件事 | 拆成 `TestSupportFixtures` / `TestSupportDataGenerators` / `TestSupportProbeRenderer` | **采纳** |
| `TestSupportEventsObservation` | 事件+日志两件事 | `TestSupportEvents` / `TestSupportObservation` | **采纳** |
| `TestWidgetSmoke::cpuContainerRenders` | “container”不是领域词 | `widgetRendersClientAreaWithoutCrash` | **采纳** |
| `TestSupportFixturesDataProbe::layer2DFixture` | 方法名=类型名，不表达行为 | `fixtureCollectsAxisSegments` | **采纳** |
| `...::sceneFixture` | 同上 | `rendererConsumesManualScene` | 保留原名 |
| `...::widgetFixtures` | 复数名词，不表达行为 | `widgetFixturesGrabAtDeviceSize` | 保留原名 |
| `...::primBuilders` | 名词 | `primitiveBuildersFillFields` | 保留原名 |
| `...::dataGenerators` | 名词 | `dataGeneratorsAreDeterministic` | 保留原名 |
| `...::probeRenderer` | 名词 | `probeRendererCountsFourPhases` | 保留原名 |
| `TestSupportPixels::artifacts` | 方法名=模块名 | `artifactPathsAreSanitized` | 保留原名 |
| `TestSupportGL::glError` | 与 `glErrorString()` 易混 | `contextCreatesWithoutGLError` | 保留原名 |
| `TestSupportGL::glHostProbe` | 名词 | `glHostProbeMatchesDeviceSize` | 保留原名 |
| `Prim` | 缩写、太泛 | `PrimitiveBuilder` | **采纳** |
| `GlProgramProbe` / `GlHostProbe` | `Gl` 与 `GL` / `gl` 不一致 | `GLProgramProbe` / `GLHostProbe` | 保留原名 |
| `Fbo` | 缩写 | `GLFramebuffer` | 保留原名 |
| `parseBatchLogs` | 返回 `BatchLogEntry`，名字却是 `Logs` | `parseBatchLogEntries` | 保留原名 |
| `dirtyLogLines` | 动词不明 | `filterDirtyLogLines` | 保留原名 |
| `Layer2DFixture` / `Layer3DFixture` | 维度后缀一致，好 | 保留 | 保留 |
| `WidgetFixture` / `Widget3DFixture` | 2D 没有维度后缀 | `Widget2DFixture` / `Widget3DFixture` | **采纳** |
| `ProbePainterRenderer` | 角色清楚 | 保留 | 保留 |
| `OffscreenGLContext` | 角色清楚 | 保留 | 保留 |
| `CountingProjection`（拟新增） | 角色清楚 | 保留 | 保留 |

> 除标 **采纳** 的行外，其余保持原名，不再重复提议。旧测试文件（未进构建）不在此表。

### 11.3 生产端命名参照

生产端的规律是「`QChart` + 角色/实现」：
`QChartAbstractWidget` / `QChartWidget`；`QChartAbstractLayer` / `QChartLayer`；`QChartRenderer` / `QPainterChartRenderer` / `QOpenGLChartRenderer`；`QChartAbstractCamera` / `QChartCamera` / `QChartCamera3D`；`QChartAbstractProjection` / `QChartProjection`（2D）/ `QChartProjection3D`；`QChartScene` / `QChartSegment` / `QChartPrimitive` / `QChartTextLabel`。
测试侧应沿用同一逻辑：**抽象/具体、角色、实现方式写在名字里**，不要用批次号（`t82`、`F2`）或临时缩写。

### 11.4 旧测试文件

磁盘上还有一批未进构建的旧测试（`test_axis_pipeline`、`test_qchartcamera`、`test_qchartrenderer` 等），命名也各不相同；在各自切片迁移前不重命名，避免制造无意义的 diff。S0 只整理构建中的 6 类 + support。

---

## 12. S0 首优先：构造×持有×注册×销毁×挂起事件矩阵

> S0 的产品侧核心是“widget 能运作 + 2D/3D 类生命周期正确”。
> **W9 只是次要发现**；核心 bug 更可能是设计之初的所有权/生命周期契约（裸指针 + 非拥有）没有覆盖所有用户构造方式。
> 目标不是猜某一行，而是把矩阵做全：只要覆盖用户所有构造/持有/注册/销毁/挂起事件组合，核心问题一定红。
> 运行方式：普通跑一遍 + ASAN/Application Verifier 跑一遍；任一条红，按 `test_architecture.md` §6 停下报告。

### 12.1 设计层假设（不是结论）

- 多处裸指针/非拥有：`widget.m_layer`、`widget.m_axes`、`layer.m_axisX/m_axisY`、`layer.m_series`、`scene.owner/camera/projection`、`scheduleRepaint` 捕获的 widget。
- **非对称生命周期**：文档只处理了“layer 比 widget 长寿”（解绑 `scheduleRepaint`），没有处理“widget 比 layer 长寿”（`m_layer` 悬垂）；axes/series 也没有 `QPointer`/`destroyed` 通知。
- **挂起事件**：即使析构顺序正确，layer 被销毁后 widget 仍可能有 pending paint/update；paint 会访问 `m_layer`。这比“作用域结束顺序”更广，也更像“设计之初没解决”的问题。
- 因此核心修复大概率是**统一所有权/销毁通知策略**（`QPointer`/`destroyed`/显式 detach），不是单点补丁。

### 12.2 要覆盖的维度

| 维度 | 取值 |
|---|---|
| 对象 | 2D：widget/layer/axes/series/projection/renderer；3D：widget/layer/axes/series/projection/renderer/GL host |
| 持有方式 | 栈；heap + QObject parent；heap 无 parent；`unique_ptr`；`shared_ptr`；parent 与成员双重持有 |
| 注册方式 | 未注册；`addAxis`/`addLayer`/`addSeries`；轴传给 layer vs 只 `addAxis`；series parent=layer vs parent=widget vs 无 parent |
| 操作 | show/paint/grab/resize；collect/render；切 backend；`setProjection`；`removeAxis`/`removeSeries`/`clearSeries` |
| 销毁 | 对象先/后；部分销毁；销毁后是否 `processEvents`；析构中是否触发信号 |
| 挂起事件 | 未处理的 paint/update；queued 信号；定时器/动画；GL 上下文 pending |

> 全笛卡尔太大，用 pairwise 覆盖：每个对象至少与“栈/堆无 parent/堆有 parent”×“销毁先/后”×“有无 pending paint”组合一次；2D/3D 同构。

### 12.3 矩阵

| # | 场景 | 构造/持有/销毁 | 期望 | 重点观察 |
|---|---|---|---|---|
| W1 | widget 拥有 layer/axes | widget → 子对象 | 正常析构 | 无泄漏/无二次 delete |
| W2 | 栈/无 parent layer 先于 widget 销毁 | layer → widget（析构） | 无 UAF | widget 析构是否访问已释放 layer |
| W3 | layer 先销毁，widget 仍有 pending paint | layer → `processEvents`/`grab` → widget | 无 UAF | paint 是否访问 `m_layer`（比 W2 更广） |
| W4 | axis 先于 layer 销毁，随后 collect | axis → layer | 无 UAF | `layer.m_axisX/m_axisY` 悬垂 |
| W5 | axis 先于 widget 销毁，随后 relayout | axis → widget | 不崩 | `widget.m_axes` 悬垂 |
| W6 | series 先于 layer 销毁，随后 collect | series → layer | 不崩 | `layer.m_series` / `segment.owner` 悬垂 |
| W7 | series 先销毁，layer 随后 paint | series → paint | 不崩 | 段/标签/owner 是否访问已销毁 series |
| W8 | widget 先于 layer 销毁（layer 长寿） | widget → layer | layer 置脏不再回调 widget | `scheduleRepaint` 解绑 |
| W9 | addLayer 两次（次要） | 旧 layer → 新 layer | 旧层不再驱动 widget | 旧层 `viewChanged` 是否仍连着 |
| W10 | projection 替换 + pending paint | 旧投影销毁 → paint | 不访问旧投影 | `scene.projection` 的更新窗口 |
| W11 | GL host/renderer 顺序 + pending paint | host/renderer 先/后 | 无空上下文/泄漏 | GL 资源与 context |
| W12 | 3D widget/layer/axes 析构顺序 | 各顺序 | 不崩 | 与 2D 同构 |
| W13 | 3D layer 先销毁，3D widget 仍有 pending paint | layer → paint | 无 UAF | 3D `m_layer` |
| W14 | 3D series/projection 先销毁，随后 collect/paint | series/proj → layer | 不崩 | 3D 段/owner/投影 |
| W15 | parent + 成员双重持有 | `unique_ptr` + QObject parent | 不双重释放 | 所有权规则 |
| W16 | 栈 QObject 带 parent（用户误用） | 栈对象 + parent | 不静默双重释放/有明确契约 | 文档/断言/警告 |

### 12.4 首个测试组（不是 W9）

先写 **W2 + W3**（同一 fixture，两个断言）：

```cpp
QChartWidget w;
QValueAxis ax(nullptr, Qt::AlignBottom);
QValueAxis ay(nullptr, Qt::AlignLeft);
auto* layer = new QChartLayer(&ax, &ay);   // 无 parent
w.addAxis(&ax);
w.addAxis(&ay);
w.addLayer(layer);

delete layer;             // layer 先死
w.show();
processEvents(0);         // pending paint：W3
// 再让 w 析构：W2
```

- W3 用 `processEvents`/`grab` 触发 paint；W2 用作用域结束触发析构。
- W2/W3 在 ASAN/Application Verifier 下跑；W3 也可能在普通构建下表现为随机崩溃。
- W9 仍要测，但只作为“信号连接”的次要检查，不作为核心候选。

### 12.5 通过标准

- W1–W16（2D/3D/挂起事件）全部无崩溃、无 sanitizer 报告、无 Qt 的 “deleted while still referenced” 类警告。
- W9 额外要求：旧层相机变化后，新层轴范围逐值不变（确定性断言）。
- 若某条红：记录最小复现、构造/持有方式、销毁顺序、是否有 pending paint、ASAN 栈、疑似成员；先修生命周期，再继续 S0。
- **修复需要单独批准**：这大概率是所有权/连接策略变更，不是观测代码。
```