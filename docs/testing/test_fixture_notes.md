# 早期夹具与边界条件备忘（历史资料）

当前工具选择与维护规则见 [S0 公共测试支持](S0_test_support.md)。以下备忘保留早期调试背景。

> 当前分工见[测试总纲第 8 节](test_architecture.md)。S0 负责测试基础和夹具，S1 负责[生命周期实施计划](S1_lifecycle.md)。下文早期批次中的阶段编号沿用当时的口径，不作为排期。

> 定位：**实战清单**，不是总纲。总纲见 `docs/testing/test_architecture.md`；
> 本文只回答一件事：**写夹具/断言时，哪些边界会咬人，怎么绕**。
> 依据：本项目最近几轮的调试记录（每条都标了「实测」或「推断」）。
> 用法：新增夹具或新增一片测试前扫一遍第 2 节与第 6 节。

## 1. 一个夹具必须回答的 8 个问题

夹具不写清这 8 项，用例迟早会飘。建议每个夹具结构体头部注释里按这份清单交代：

| # | 问题 | 不回答会怎样 |
|---|---|---|
| 1 | 用哪个**投影**、**维度顺序**是什么 | 断言"第几维"时全错（本项目三种 3D 顺序互不相同） |
| 2 | 用哪个**空间**：Numeric / Cartesian / logical / device | 数值差一个数量级，或断言在错误空间比较 |
| 3 | **DPR** 是多少（1 还是 >1） | 高 DPI 类 bug 永远测不出来 |
| 4 | **plotArea** 从哪来（显式设 / 由 widget 布局算） | 拿到空 QRectF，图元全被判出界 |
| 5 | **域盒**是谁的（轴范围 / 相机 viewCube / 二者互推） | 设一次以为稳定了，其实被反算改掉 |
| 6 | **脏状态**（段是否 cartValid、脏表清没清） | "再 render 一次应该重算"的期望落空 |
| 7 | **是否真 GL**（宿主就绪？已 makeCurrent？） | 拿到空图/全黑，误判为产品 bug |
| 8 | **生命周期**（谁比谁活得久） | 偶发崩溃、开了 ASAN 才现形 |

## 2. 空间与语义

### 2.1 维度顺序：三种 3D 投影互不相同（实测，本轮踩过）

| 投影 | 顺序 | 备注 |
|---|---|---|
| `QCartesianProjection3D` | (x, y, z) | 恒等 |
| `QCylindricalProjection3D` | (r, θ, z) | 最后一维 = z |
| `QSphericalProjection3D` | **(θ, φ, r)** | 本轮刚从 (r,θ,φ) 换序；**径向是最后一维** |
| 2D `QPolarProjection` | (θ, r) | 与球坐标同构 |

**约定**：全坐标系统一为"角度维在前、径向/高度维在最后"，于是"面 = 固定最后一维"。
夹具里凡是出现"第 0/1/2 维"的地方，**必须**按上表注释一句；断言里涉及角度的用 `angleEq`，不要用 `near`。

### 2.2 logical vs device（实测，这条最容易错一半）

- `plotArea`、`QChartCamera::project(..., plotArea)` 的输入输出、widget 事件坐标 —— **logical**；
- `QImage` 像素、`grabWidget`、`GlHostProbe::grabFramebuffer`、`Fbo::readPixel` —— **device**；
- `QImage::setDevicePixelRatio(dpr)` **不改变像素数**：给一张 400×300 的图设 dpr=2，`QPainterChartRenderer` 只会在左上 1/4 作画（推断自 DPR 语义，未逐像素验证）。
  ⇒ 想测 dpr=2，**图的尺寸也要 ×2**，再设 dpr。
- `grabWidget` 返回的图的 `devicePixelRatio()` 是权威值，比较前不要自己「归一化」成 1。

### 2.3 Numeric 空间的「重合 ≠ 退化」（实测，踩过一次）

θ=0 与 θ=360 投影后是同一个点，弦长为 0，但它们**不是同一个参数**。
- 判"闭环"要用「起终点在 Cartesian 重合」而非「Numeric 两端点相等」；
- 判"退化"不能只判长度 → 长度门槛会把闭环整段踢掉（曾导致 polar 网格环一条都画不出来）。

### 2.4 极值与退化输入

夹具应能构造：`min == max`、`min > max`、单点数据、全 NaN 段、极点（球 `r=0`）、缝（θ 跨 0/360）。
注意 `tickInterval`：显式 interval 会绕过 `niceStep`；**不能整除 360 的 step 会让角度轴环不闭合**（demo 里专门为此设 45°）。

## 3. 时序与耦合

### 3.1 plotArea 什么时候才有效（实测）

`WidgetFixture` 构造里只 `resize()`、**不 `show()`**；`grabWidget` 走 `widget->grab()`，不跑事件循环。
- 结论：**不要假设"构造完 plotArea 就有值"**。要么显式 `setPlotArea`（`Layer2DFixture::setPlotArea` 已提供），要么在 `grab()` 之后从 widget 取当前值再断言，**不要缓存构造期的值**。
- `waitForWindowExposed` 在 offscreen 平台可能永远 false（`Events.h:19` 已注明）⇒ 别用它当同步手段。

### 3.2 域盒 ↔ 相机是双向的（实测，本轮裁剪就靠它）

- `setDataBounds3D(box)` 实际是**写三轴范围**（`QChartLayer3D::setDataBounds`）；
- 相机 `viewCube` 一变 → `QChartWidget3D::updateAxes` 用 `projection->computeDataBounds(viewCube)` **反算并覆盖三轴范围**；
- 滚轮路径 = `dolly` +（`autoFit` 时）`fitCameraConfig(..., FixedFov)`。

⇒ 夹具如果调了 `fitWorld()` / 模拟滚轮 / `resize()`，**构造时给的域盒已经不代表当前域**。断言域相关量前先读当前轴 `min/max`，或断言"反算结果"而不是"我设进去的值"。
⇒ 反过来：测"数值域裁剪"这类依赖相机的东西，必须**显式**设一次 viewCube，否则盒是全屏范围（= 不裁）。

### 3.3 脏表与 cartValid（实测）

- 新建段 `cartValid = false`；渲染后置 true；**第二次 render 不会重算**（除非置脏）；
- 投影变化要把**所有段**置 false（历史上 3D 漏过这一步）；
- 想断言"重算次数"必须用 `ProbePainterRenderer` 的计数 + 显式 `invalidate*`，不要用"多 render 几次"来间接推断。

## 4. 渲染状态（GL 侧尤其）

### 4.1 开日志会改画面（实测）

`src/axes/QChartAxis.cpp:236-238`：`logAxis().isDebugEnabled()` 时给每个边框轴标签画**红框**。
⇒ 出图取基准那一次必须**全关日志**（`QT_LOGGING_RULES='chart.*=false'`），读日志另跑一次。若一个用例里既要日志又要像素，先 `LogCapture::clear()`，并接受"这帧像素不可作基准"。

### 4.2 2D 与 3D 的深度语义不同（实测）

- 2D：**关**深度测试，叠放 100% 由段序决定 → 断言"谁压谁"是在断段序；
- 3D：**开** `GL_LEQUAL` + 深度写，2D 那套"后画赢"只在等深度时成立。
⇒ 同一个楔形夹具在 2D/3D 下"遮挡"期望完全不同，别用同一份断言跨维度复用。

### 4.3 3D 半透明是两趟 + 批次分组是按 key（实测）

- 先画全不透明批次，再画"含 alpha<255"的批次且 `glDepthMask(GL_FALSE)`；
- 组内顺序 = 首图元出现顺序，**分组键 = `(ShaderKind, markerSize, penWidth)`**。

⇒ 断言"辅助线压在面上"这类**顺序**契约时，夹具必须构造**键不同**的两个图元（例如辅助线 penWidth 1.25 vs 网格线 1.0），否则会被合批、顺序被拉平，断言随机飘。

### 4.4 GL 上下文是全局状态（推断 + 实测现象）

- shader 程序按 `(kind, projectionHash)` 缓存；`QOpenGLContext::currentContext()` 是线程全局。
- 夹具里**同一时刻只留一个 current context**；GL host 用完 `doneCurrent()`。
- `Fbo::readPixel` / `glReadPixels` 读的是**当前绑定的 FBO**；没 bind 就读默认帧缓冲（可能是宿主的、可能尺寸不同）。

### 4.5 `QCHART_GL_DEBUG=1` 的边界

它会给每个批次打 `[BATCH]` 行并 `glReadPixels` 画布中心像素。
- `[BATCH]` 的**格式被 `Test/support/Observation.cpp:parseBatchLogs` 解析**：字段是 `kind= / primitive=0x / verts= / idx= / transl= / lineWidth= / prims=`。改字段名必须同步改 parser。
- 该日志在**每次 render** 输出；连续渲染的用例要靠 `LogCapture::clear()` 分段。

## 5. 生命周期

| 对象 | 规则 | 现状风险 |
|---|---|---|
| 投影与相机 | Layer 内置相机，外借投影要覆盖所有使用期 | 独立 Scene 的外借相机和投影先于 Scene 声明 |
| series vs scene/段 | 普通夹具让 owner 存活至最后一次读取 | E4 专测提前销毁，先查列表，再查归并结果，禁止解引用旧 owner |
| `SceneFixture` | camera/projection 先声明、scene 后声明 | ✅ 顺序正确，可作范例 |
| QObject 父子 | 挂接不改变 parent。合法挂接夹具用 Widget 直接拥有的层和轴 | 无 parent 层仅用于独立收集或 R3 拒绝测试 |

## 6. 断言与判别力

1. **选对档**：绝对量用 `absEq/pixelEq`，跨数量级用 `relEq`，角度用 `angleEq`，颜色用 `colorNear`（整数通道）。
2. **哈希 ≠ 像素**（实测）：PNG 的 SHA 会因编码不同而变。先比哈希做粗筛，**必须**再 `compareImages` 并报 `differing + bounds`。
3. **变异反证挑常量**：改 `SUBDIV_RATIO`、`SUBDIV_MAX_SEGMENTS`、alpha 值这类常量比改逻辑更容易复现"红→绿"，且好还原（改回 + sha256 校验）。
4. **SKIP 不算绿**（实测）：`QT_QPA_PLATFORM=offscreen` 下 GL 用例会静默 SKIP（`This plugin does not support createPlatformOpenGLContext!`）。GL 片收口时必须断言 `skipped == 0`，否则整条 GL 链长期假绿。
5. **超时不要用固定 sleep**：软件渲染（llvmpipe）下 GL 极慢；用 `waitFor(predicate, timeout)` / `GlHostProbe::waitReady`。

## 7. 建议补的夹具能力（仅建议，未实现）

| 需求 | 理由 |
|---|---|
| `setDpr(qreal)` 并同步尺寸 | 现夹具默认 dpr=1，高 DPI 分支等于无覆盖 |
| `setViewCube(QCube)` / `zoom(factor)` | 测裁剪、fit、域反算必须显式控相机 |
| `disableLogs()` 作用域守卫 | 出图与读日志必须分开，靠人记容易漏 |
| `SimulateWheel(delta)` | demo 里已有 SIM 投递；测试侧也需要，且要能断言"fit 被调了一次" |
| 帧级 `renderCount`（CPU/GL 都要） | 现在只有 CPU 的 Probe 计数；GL 侧要靠日志条数间接数 |
| `expectInkIn(rect)` 组合断言 | 现在要手写 `inkIn(...) >= n`，易写松 |

## 8. 新夹具提交前自检（贴到 PR 模板）

- [ ] 头部注释写清第 1 节的 8 项
- [ ] 投影的维度顺序写进注释；角度断言用 `angleEq`
- [ ] 不依赖 `show()`；需要 plotArea 就显式设
- [ ] 若调用了 fit/dolly/resize，断言前重读轴范围
- [ ] 出图的用例全关日志；读日志的用例不产出基准图
- [ ] GL 用例：一次一个 current context，`doneCurrent()` 收尾
- [ ] 顺序类契约：构造**键不同**的图元
- [ ] 生命周期：裸指针持有者最后声明
- [ ] 断言注明用的哪一档容差；像素差异必须报 `bounds`
- [ ] 本片结束时 `skipped == 0`（GL 片）
