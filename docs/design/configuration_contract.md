# 绘制环境快照与帧首提交

[架构总纲](../design/architecture.md) · [绘制管线](../design/design_drawing_pipeline.md) · [失效契约](../design/invalidation_contract.md) · [挂接契约](../design/object_lifecycle_contract.md)

本文规定单活动层的目标行为。第 2 节索引二维和三维 G1，G2 描述两者共用的 Widget 级调度器。跨对象时序用第 5 节的可观测序列验证。

## 1. 谁写入，谁读取

ChartConfiguration 替代 QChartParameters 的实时查询。Widget、Layer、Camera 分散保存自己负责的配置，Widget 在帧首集中提交。Layout 计算布局，Camera 适配视野，Projection 提供映射。配置表只记录输入、结果和可用性。协调入口为 QChartAbstractWidget 私有的 commit()。

| 数据 | 写入时机 | 读取规则 |
|---|---|---|
| 对象运行状态 | 发布时由所属对象同步 | Camera 等对象保留独立运算所需的成员 |
| Current | 整轮协调完成后统一发布 | 普通查询、Series 和 Renderer 读取同一次发布的只读值，读取不触发提交 |
| Pending | 对象 API 按调用顺序填写 | 以上轮下发的 Current 初始化，首次使用构造默认值和未确定标记。派生栏由提交过程填写 |

Widget 记录维度、目标层身份、投影定义及参数、窗口尺寸和布局。Layer 记录维度、Camera 状态和 dataBounds。无活动层时仍可发布窗口布局与投影。卸层保留本层视野，撤销对窗口环境的借用。旧快照不能通过可变指针读到未来的 Camera 或投影参数。

请求先检查提交阶段的写权限，再校验数值、归属、维度和 **Pending 中的配对**。拒绝一次调用时保留此前全部合法修改。例如先选 Q 再选 B，若 A/Q 合法而 B/Q 不合法，就保留 A/Q。若两种换序都不合法，可依次解绑、换投影、选层。只有最终发布的关系产生挂接通知。

非活动层的局部修改留在自己的 Pending。若它已是待挂接目标，已有的换层请求负责排帧。提交只收集窗口及最终目标层，不遍历 QObject 子树。旧层退出时清理活动关系，不消费它尚未提交的局部请求。

### 状态归属与快照结构

每个对象直接持有其负责的 Current 和 Pending。两者可用相同的值类型，普通 getter 和坐标换算始终使用本地 Current。非活动层也遵守此规则。对象不另存一套可独立写入的同义成员。资源、订阅、调度阶段及对象寿命仍由对象管理。

| 状态持有者 | 局部判断与计算 | 提交时提供的部分 |
|---|---|---|
| [Widget](../widgets/QChartAbstractWidget.md) | 根据候选组合检查选层和投影请求，Layout 根据几何计算绘图区 | 维度、活动身份、布局、只读映射定义与实数参数、窗口扩展 |
| [Layer](../layer/QChartAbstractLayer.md) | 管理本层扩展和反算范围的可用性 | 维度、dataBounds、层扩展 |
| [二维 Camera](../camera/camera2d_contract.md) 或 [三维 Camera](../camera/camera3d_contract.md) | 在本地 Pending 上顺序复合合法操作，按绘图区适配 | 同维视野、取景策略、姿态及有效变换 |

对象树决定收集路径。窗口从最终选中的层取得其 Camera，按 ChartDimension 核对三者，填入[整帧快照](ChartConfiguration.md)的平级字段。层表不嵌套相机表。窗口保留上一份完整发布值用于变化比较和同帧消费，不能把它作为另一个写入口。

[ConfigurationState<T>](../../include/utils/ConfigurationState.h) 作为两张局部表的内部封装。它不负责排帧、计算依赖或通知。发布完成时，整帧的每一部分必须等于对应参与者的 Current。非参与者不重置 Pending。扩展权限见[扩展契约](extension_contract.md)。

## 2. G1 · 按维度选择计算依赖

[二维 G1](../camera/camera2d_contract.md) 从目标矩形和布局求最终视野。[三维 G1](../camera/camera3d_contract.md) 分别计算绘制盒对应的 Numeric 范围和观察参数。两条路径共用下文的调度器。计算依赖只决定哪些结果需要复核，挂接合法性在请求阶段检查。

## 3. G2 · Widget 级调度器 M1

定义 M1 = (S, Σ, O, f, g)。配置阶段在绘制内容收集前结束。绘制期间配置处于 I，帧入口另行禁止递归绘制。

- **S** 为 I0、I1、C0、N0、N1。I 表示空闲，C 表示提交，N 表示通知。下标 1 表示窗口有待提交修改。初始 I1，首次帧负责初始化。C1 不可达。
- **Σ** 仅含 u 和 p。u 表示请求修改参与调度的配置，表中假定业务校验可通过。p 表示帧入口请求最新配置。普通 getter、`configuration()` 和 `pendingConfiguration()` 均不产生 p，详见[读取契约](configuration_contract.md#reading)。
- **O** 为下表可观察动作组成的有限序列，允许空输出。接受只表示已写入 Pending。预约表示保证后续重绘机会，复用现有排帧机制。
- **f、g** 分别取下表的后继状态与输出。内部边 τ 仅在相应同步过程结束时启用，不属于外部输入。未列出的 τ 不可执行。业务校验失败保持原状态并拒绝。

| 当前 | 触发 | f 后继 | g 输出 |
|---|---|---|---|
| I0 | u | I1 | 接受、预约 |
| I1 | u | I1 | 接受 |
| I0 | p | I0 | 返回 Current |
| I1 | p | C0 | 空 |
| C0 | u | C0 | 拒绝，禁止写入 |
| C0、N0、N1 | p | 原状态 | 拒绝递归提交 |
| C0 | τ | N0 | 发布，按实际差异通知 |
| N0 | u | N1 | 接受、预约 |
| N1 | u | N1 | 接受 |
| N0 | τ | I0 | 返回本帧 Current |
| N1 | τ | I1 | 返回本帧 Current |

```mermaid
stateDiagram-v2
    [*] --> I1
    I0 --> I1 : u 接受并预约
    I1 --> I1 : u 接受
    I0 --> I0 : p 返回
    I1 --> C0 : p 消费标记
    C0 --> C0 : u 或 p 拒绝
    C0 --> N0 : τ 发布
    N0 --> N0 : p 拒绝
    N0 --> N1 : u 接受并预约
    N1 --> N1 : u 接受
    N1 --> N1 : p 拒绝
    N0 --> I0 : τ 返回
    N1 --> I1 : τ 返回
```

## 4. C 内部的同步计算

`(Current′, Δ) = Commit(Current, Pending, E)`，E 包含实际窗口几何、对象存活和归属。Widget 只在 C0 内建立完整的临时 `ChartConfiguration next`，以最终参与者的候选输入填表。局部 Pending 跨帧存在。Δ 记录最终值及可用性的变化。

1. 帧首消费待提交标记，冻结参与者的输入。复核目标存活、归属和兼容性。对象销毁遵守[生命周期契约](../design/object_lifecycle_contract.md)，候选销毁时保留仍合法的原活动层，重新检查候选投影。兼容则采用，不兼容则恢复原投影。边距等独立请求照常提交。
2. 按 G1 调用领域对象，将每一步的结果写入 next，供下游继续计算。不能通过普通 getter 读取尚未发布的中间值。比较新旧输入决定是否重算，结果未变可停止传播。无活动层、布局未就绪或反算失败均允许发布带有未确定项的快照。
3. 在不可重入区内将 next 的各部分发布到组件 Current，同步挂接关系并保留完整帧快照，按下发值重置参与者的 Pending，按 Δ 处理内部失效。内部观测钩子仅查询，禁止改配置、发出对外变化通知或主动处理嵌套事件。
4. 进入 N 后由持有者通知。新请求进入下一轮。返回 I 后本帧以已发布快照收集并绘制。隐藏窗口可以一直等待首帧。

### 4.1 消费者拿到什么

Widget 级的 `configurationDirty` 对应 G2 的下标，只决定帧首是否需要提交。提交期间按 G1 比较输入、复用结果或直接重算廉价派生量，无需给每一项长期维护 dirty。Camera 计算并发布[二维变换系数](../camera/camera2d_contract.md)或[三维基向量与矩阵](../camera/camera3d_contract.md)。Layer 统一反算并保存 dataBounds，网格、查询和后端直接读取同一结果。

Renderer 除 Scene 外获得两项环境输入，即本帧完整的 Current 和本次发布的变化集合 Δ。下表规定接口语义，由 QChartScene 的 configuration 和 changes 携带，变化类型见 chart_config::Delta。核心项比较上一次发布和本次最终结果，包含可用性变化。中间写入后又撤回的值不产生对应标记。

| 标记 | 比较依据 |
|---|---|
| LayerChanged | 活动层身份，含挂接、切换、解绑 |
| PlotAreaChanged | 逻辑绘图区的位置和尺寸 |
| ProjectionChanged | 具体映射类型或有序参数向量改变。同族同值更换实例不触发 |
| CartesianBoundsChanged | 二维 viewRect 或三维 viewCube |
| DataBoundsChanged | 已发布的 Numeric 范围或其可用性 |
| CameraTransformChanged | 二维最终坐标变换或三维相机变换结果。三维视口位置另看 PlotAreaChanged |
| ExtensionChanged | 按所属对象列出更新的[扩展块类型](../design/extension_contract.md)，无等值比较时允许按成功写入报告 |

例如仅切换固定项且最终变换相同，配置查询仍反映新策略，Renderer 不收到虚假的相机变换变化。只改投影参数时，即使反算范围未变也要报告 ProjectionChanged。

首次发布将已建立的环境项视为新增。没有配置提交的帧传空变化集，不重放上次 Δ。Δ 不记录消费者历史，不引入配置版本号。首次使用、错过提交或失去缓存时的处理见[失效契约](../design/invalidation_contract.md)。

## 5. 不变量与测试判据

以下是目标断言，尚非测试运行结果。观察提交次数、实际挂接、回调读取值和帧输入即可验证时序。

| 编号 | 场景或输入序列 | 必须观察到的结果 |
|---|---|---|
| INV-1 | C 内计算钩子尝试修改 Camera 或递归取帧 | 两次均拒绝，Pending 不变，C1 不可达 |
| INV-2 | 同帧前连续修改三次边距 | 至多一次提交，Layout 使用最终边距。仅内容变化的下一帧零次提交 |
| INV-3 | 通知回调读取视野和范围并再次平移 | 回调看到同轮结果。平移基于新下发值。I1 → C0 → N0 → N1 → I1 |
| INV-4 | 收集期间调用 setLayer(B) | 本帧仍使用原层和原快照。配置由 I0 进入 I1，帧尾不清除新请求 |
| INV-5 | 首帧前选 A、修改 A、再选 B | 只发布 B，不通知 A 曾挂接。随后选 A 仍能提交此前修改 |
| INV-6 | 已挂接 A，修改 A 后同轮改选 B | A 退出时保留自己的 Pending，B 不继承 A 的视野 |
| INV-7 | 先改投影再选不兼容层，反序再试 | 各自保留第一项合法修改，拒绝第二项。未发布的切换不推进挂接代次 |
| INV-8 | 无有效绘图区，随后恢复布局 | 不用零尺寸适配，恢复后按保留目标计算，不以旧 dataBounds 反复取景 |
| INV-9 | 只移动绘图区或在 Stretch 下改变长宽比 | 更新屏幕变换，投影与视野不变时复用 dataBounds |
| INV-10 | Preserve 下手动设置同一矩形，再对照 Numeric 取景 | 前者发布 Stretch 且仅通知模式变化，后者保留原模式 |
| INV-11 | 同轮修改后还原映射，下一帧仅修改内容 | 最终映射相同则无 ProjectionChanged，下一帧 Δ 为空 |
| INV-12 | 只旋转三维相机，网格与后端同时读取范围 | 变换改变，盒与映射不变，不反算 dataBounds |
| INV-13 | 修改边距后反复查询 Current、Pending 和 plotArea | 候选边距可见，普通查询仍与旧布局一致。查询不增加提交、布局或反算次数 |
| INV-14 | 发布 B 的通知中请求 C，随后读取两张表 | Current 为 B，Pending 保留 C，本帧仍按 B 收集 |

<a id="reading"></a>

## 6. 配置读取与旧查询对照

### 6.1 先选要回答的问题

| 要知道什么 | 入口 | 可以依赖什么 |
|---|---|---|
| 现在生效的值 | 普通 getter 或 `configuration()` | 最近一次完整发布的 Current |
| 刚才的修改有没有保留 | 对相应持有者调用 `pendingConfiguration()` | 该对象已接受的候选输入，包括尚未发布的修改 |
| 这次发布影响哪些计算 | 消费者接收 Current 和 Δ | [变化判据](configuration_contract.md)与[缓存失效](../design/invalidation_contract.md) |

三种读取都不推动事件循环、不预约帧、不触发提交或领域计算。无需等窗口显示即可查询已接受的请求。没有发布过的结果按初始可用性读取。此设计不提供强制提交入口。

```cpp
// 目标行为示意，假设已发布边距为 8
widget.setMargins(20, 20, 20, 20);
auto active = widget.configuration();         // 生效边距仍为 8
auto requested = widget.pendingConfiguration(); // 请求边距为 20
auto area = widget.plotArea();                // 仍与 8 对应
```

重复读取不能让 20 提前生效。下一次帧首提交由 Layout 算出实际绘图区。若空间不足，边距可以已经生效而绘图区不可用。需要最终结果的代码在发布通知中重新读取 Current。

### 6.2 Pending 的可见边界

Pending 按上次下发的 Current 初始化。只读查询回答候选输入，不能用它预测最终结果。某字段与 Current 相同，无法据此推断用户是否调用过 setter。

- **直接输入**。边距、候选层、投影参数可查最后一次合法请求。失败的写入不覆盖先前值。
- **请求和结果同名**。手动设置 viewRect 可查看请求矩形。若只请求 Numeric 取景，尚无新的最终矩形可读。相对操作也不要求查询时提前模拟适配。
- **派生结果**。plotArea、反算 dataBounds、观察矩阵以 Current 为准。Pending 的读取接口不能把沿用的旧结果呈现为新请求的计算结果。同型存储允许内部保留旧值，公开查询应省略或标明不可用。
- **对象边界**。Widget 能查看候选层身份。相机请求从目标层的 Camera 查看。切换 A → B 期间，禁止将 A 的 Current 视野解释成 B 的候选视野。读取不改变挂接关系。

### 6.3 一次通知中的两次访问

设已发布视野为 A，本轮提交 B。进入通知前，Camera 的局部 Current、整帧 Current 及参与者下一轮 Pending 的基准都已对齐 B。

| 时点 | 普通 getter | 相机 Pending | 本帧消费者 |
|---|---|---|---|
| 提交前已请求 B | A | B | 尚未取帧 |
| 发布 B 后进入通知 | B | B | 使用 B |
| 回调又请求 C | B | C | 继续使用 B |
| 下一轮发布 C | C | C | 使用 C |

提交内部拒绝配置写入与递归取帧，不公开中途候选结果。通知中接受的新请求在帧尾保留。此处沿用 [G2](configuration_contract.md)，读取没有新增状态转移。

### 6.4 替代 QChartParameters 的查询

| 旧查询 | 目标读取位置 | 无有效结果时 |
|---|---|---|
| `dimension()` | [Widget](../widgets/QChartAbstractWidget.md) 或 [Layer](../layer/QChartAbstractLayer.md) 的固定维度 | 无须活动层 |
| `plotArea()` | Widget 的布局结果 | 未布局或退化时不可用 |
| `projection()` | Widget 的[只读定义和参数](../projection/projection_parameters_contract.md) | 脱离窗口的层不借用别的层的环境 |
| `viewRect()`、`viewCube()` | 当前层的 Camera 对应维度分支 | 无活动层时窗口没有对应视野。卸层可保留自身视野 |
| `dataBounds()`、`dataBounds3D()` | Layer 的 Numeric 反算结果 | 缺少环境或反算失败时不可用 |

[ChartConfiguration](ChartConfiguration.md) 组织本帧输入。[ConfigurationExtensions](extension_contract.md#extensions) 提供按类型扩展的入口。配置不持有绘制内容。计算规则由[二维 Camera](../camera/camera2d_contract.md)、[三维 Camera](../camera/camera3d_contract.md)及[Projection](../projection/projection_contract.md)维护。

### 6.5 S2 判据与未决问题

1. 同轮连续读取两种配置，观察提交、布局与反算次数均不增加。隐藏窗口也适用。
2. 保存旧快照后修改投影参数与扩展块，旧值保持不变。非活动层的读取不唤醒 Widget。
3. 在通知内复现 B → C，检查本帧 Series、网格和 Renderer 仍使用 B。下一帧只发布一次 C。
4. 无效范围恢复时，即使数值与上次有效范围相同，也要观察到可用性变化。

Pending 按值返回，Widget 隐去 plotArea，Layer 返回维度和扩展块，省略反算范围。Camera 的 `pendingConfiguration()` 提供候选视野，transformValid 为假。Numeric 取景仍沿用现有的同步目标换算，未决请求的表达留待 S3。

## 7. 尚待决定

- 同轮混合 Numeric 取景、投影切换和相对操作时，如何保存依赖尚未求出的目标的操作顺序。
- 后端选择、设备像素比、背景及导出选项分别由窗口配置还是具体输出任务承载。
