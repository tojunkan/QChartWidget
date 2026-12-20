# 三维 Camera · 绘制范围、自动适配与 G1

[配置提交与 G2](../design/configuration_contract.md) · [绘制管线](../design/design_drawing_pipeline.md) · [网格](../design/grid_series.md)

模块设计专题 · [二维对照](camera2d_contract.md)。目标设计。三维和二维共享请求、帧首提交、通知的时序。下文的 Projection 指 Numeric 与 Cartesian 的映射。Camera 的正交和透视则决定怎样观察 Cartesian 空间。

## 1. 两种边界

**配置归属。** 三维表记录 viewCube、yaw、pitch、roll、镜头模式、距离、视角、裁剪面及自动适配约束。旋转可改变矩阵而不改变盒。半径是盒的派生量。 Camera 直接持有同型 Current 与 Pending，计算仍由 Camera 执行。未挂接时操作继续复合到 Pending，坐标换算始终依据 Current。没有有效变换时报告不可用。帧首由 Widget 收集目标相机输入，计算结果进入整帧的独立 camera 栏。矩阵与系数只以发布结果为准。

[相机配置](../../include/cameras/CameraConfiguration.h)由 `configuration()` 和 `pendingConfiguration()` 按值提供。层内相机通过准入检查后编辑 Pending，独立构造的相机直接更新 Current。解绑只使变换失效，视野和未提交输入保留。

viewCube 是 Cartesian 空间的轴对齐绘制盒 V。相机始终看向盒中心 O，距离 d 沿观察方向量取。实际相机视体 F 由姿态、镜头和深度范围决定。忽略遮挡时，几何 G 的可显示部分为

$$G \cap V \cap F.$$

落在盒外的点即使投到绘图区内也不能显示。穿越边界的线段要保留交集。Manual 可将 Near、Far 拉近以观察薄层，零厚度截面仍需独立求交。

Layer 的 dataBounds 目标为 $\operatorname{AABB}(P^{-1}(V))$。这里取映射 P 下盒的原像，实际反算可为近似。只换视角、镜头或裁剪面时不重算范围，不移动网格。已有盒时单独换 P 保留盒。显式 Numeric 取景或首次缺少视野时才由 P 正算目标盒。

## 2. Camera3DConfiguration

| 分组 | 持久参数 | 契约 |
|---|---|---|
| 空间 | viewCube | 允许尚未确定。中心和半对角线长 r 由盒派生 |
| 姿态 | yaw、pitch、roll | 依次绕世界 Y、相机右轴和当前前向轴旋转。Roll 保持位置及观察方向 |
| 公共深度 | distance、nearPlane、farPlane | 有限值，d > 0，0 < n < f。手动切片也遵守此限 |
| 观察策略 | projectionMode、autoFit | Perspective / Orthographic，AutoFit / Manual |
| 透视 | 垂直 fov、固定项 | FixedFov、FixedDistance、FixedNear、FixedFar 四选一 |
| 正交尺度 | orthoHeight、尺度约束 | Auto 或 FixedHeight |
| 正交深度 | 深度约束 | FixedDistance、FixedNear、FixedFar 三选一，与尺度约束并存 |

两个镜头各自保留参数和约束，共用姿态与深度。切换时 AutoFit 按目标模式重新适配，Manual 沿用已保存参数。Camera 不设扩展栏。固定项持久化，同组最后一次合法的用户设置决定固定项。内部求解与提交不得通过用户 setter 改写它。

## 3. G1 · 三维计算依赖

实线表示可能需要重算，虚线表示条件路径。求解器的输入是请求值和持久约束，输出是本帧生效值。两条镜头分支只执行选中者。Manual 直接使用用户值。交互计算使用明确的输入视图，写入下一份目标盒，不从本轮输出回填。

```mermaid
flowchart TD
    L[窗口尺寸与边距] --> A[plotArea]
    A --> AR[有效宽高比]
    P[Numeric 映射及参数] -.-> T[首次或显式取景]
    B0[默认范围或 Numeric 请求] -.-> T
    T -.-> V[viewCube]
    U[设置盒 / 平移 / 缩放] --> V
    P --> B[dataBounds]
    V --> B
    B --> G[GridSeries]
    P --> G
    V --> O[观察中心]
    V --> R[包围球半径]
    K[模式与各组请求值及约束] -.-> PF[透视协调]
    K -.-> OH[正交尺度协调]
    K -.-> OD[正交深度协调]
    R --> PF
    AR --> PF
    R --> OH
    AR --> OH
    R --> OD
    PF --> D[生效距离]
    OD --> D
    PF --> NF[生效近远面]
    OD --> NF
    PF --> F[生效 FOV]
    OH --> H[生效正交高度]
    O --> VM[视图矩阵]
    D --> VM
    Y[Yaw / Pitch / Roll] --> VM
    NF --> PM[镜头投影矩阵]
    F -.-> PM
    H -.-> PM
    AR --> PM
    VM --> X[视体与屏幕变换]
    PM --> X
    A --> X
    X --> C[渲染与裁剪]
    V --> C
    G --> Scene[Scene]
    Scene --> C
    P --> C
```

## 4. 适配算法与冲突

设 $r=\|V_{max}-V_{min}\|/2$，$a=W/H$ 为绘图区宽高比，$b=\min(1,a)$。使用包围球保证任意旋转下盒仍完整入镜。缺少有效盒、正半径或有效绘图区时保留输入，标记依赖结果未就绪。以下公式使用弧度。

两种镜头都要求 $0<n\le d-r$ 且 $f\ge d+r$。紧贴球的深度解为 $n=d-r,\ f=d+r$。实际实现应检查有限性、精度余量和允许的镜头范围。

### 透视

垂直视场角为 $\theta$，窄边半视角 $\alpha=\arctan(b\tan(\theta/2))$。完整取景要求 $d\sin\alpha\ge r$。

| 固定项 | 紧贴球的协调结果 |
|---|---|
| FOV | $d=r/\sin\alpha$，再求近远面 |
| Distance | 要求 $d>r$，反求 FOV 和近远面 |
| Near | $d=n+r$，反求 FOV 和 Far |
| Far | 要求 $f>2r$，取 $d=f-r$，反求 FOV 和 Near |

反求垂直视场角用 $\theta=2\arctan(\tan(\arcsin(r/d))/b)$。窄窗口必须考虑水平限制。若紧贴解超出允许区间，先检验是否仍有满足不等式的合法解，不能仅凭角度截断宣称完整可见。

### 正交

观察高度 h 独立于距离，宽度为 ah。Auto 取 $h=2r/b$，FixedHeight 保留满足 $h\ge 2r/b$ 的指定高度。深度组按上述固定 Distance、Near 或 Far 的关系求解，不反算 FOV。改变距离不改变正交画面尺度。

### 请求与提交

非法数值在写 Pending 前拒绝。合法的用户镜头请求若与完整取景无解，保留用户指定值，提示并回退 Manual。内部适配只提交协调后的结果，不触发用户设置语义。Manual 只维护基本合法性，改变盒或窗口均不自动重置镜头和裁剪面。

### 4.1 发布可复用的相机结果

Camera 在本轮协调完成后按最终参数生成下列结果，随 Current 只读发布。相同输入可沿用，失去必要输入时标记对应结果不可用。

| 结果 | 输入与用途 |
|---|---|
| forward、right、up | 从同一姿态一次构造正交基，位置、平移和视图矩阵共享 |
| position | O − d·forward。Roll 不移动相机 |
| 视图矩阵 Vmat | 由位置、观察中心和 up 构造，供相机空间深度等计算使用 |
| 镜头矩阵 Pmat | 当前镜头、宽高比、近远面，区别于 Numeric 映射 P |
| VP = Pmat · Vmat | 复用已有两矩阵，供 CPU 顶点、文字锚点和 GL 批次投影 |

每组输入只需准备一次。单点投影仍执行矩阵乘向量和屏幕映射，不得逐顶点重新构造相机基、视图矩阵或 VP。只平移绘图区时复用矩阵，使用新的视口原点。消费者通过 [CameraTransformChanged](../design/configuration_contract.md) 获知最终变换变化。反投影可共享同一 VP 的逆矩阵，是否预先求逆留待 Ray 接口确定。

## 5. 默认交互与失效

左键拖动环绕中心，右键拖动平移盒，滚轮缩放盒。无独立 viewOffset。观察平面过 O 且垂直于前向轴，单次拖动只有两个自由度，旋转后可沿新的观察平面继续移动。无需拾取深度。

设逻辑像素位移为 $(\Delta x,\Delta y)$，观察平面每像素长度透视时为 $s=2d\tan(\theta/2)/H$，正交时为 $s=h/H$。盒两端同时加上 $s(-\Delta x\,\mathbf{right}+\Delta y\,\mathbf{up})$。相机位置和观察中心随盒同移，Y 方向转换由 Camera 处理。

| 操作 | 需要检查的变化 | 可复用 |
|---|---|---|
| 平移盒 | 中心、视图矩阵、盒裁剪、dataBounds | 半径、镜头适配、近远面 |
| 围绕中心按正因子缩放盒 | 半径、盒裁剪、dataBounds，AutoFit 复核约束 | Manual 的距离、镜头和近远面，画面中物体大小可以不变 |
| 仅旋转 | 相机基向量、视图矩阵及下游 | 盒、半径、适配结果、Numeric 网格 |
| 仅调整镜头或切片 | 视体及后端可见性，距离变化还影响位置 | 盒与 dataBounds |
| 窗口比例变化 | 当前镜头、屏幕变换及必要适配 | 盒与 dataBounds |

## 6. 验收判据与待讨论项

- 固定环境下增加顶点、标签和批次数量，相机基和矩阵的构造次数不随之增加。只转动相机时复用镜头矩阵和范围，使用新的视图矩阵和 VP。
- 窄窗口取 r=5、d=10、a=0.5，紧贴球的垂直 FOV 约为 98.21°，正交自动高度为 20。旋转含 Roll 后仍完整容纳球。
- 正交下先固定足够的高度，再固定距离。两项同时保留。切换镜头后检查各自的参数和约束。
- Manual 设置薄层后连续平移、缩放、resize，近远面不被重置。仅改裁剪面时网格不重新取数。
- 同一盒外点即使位于视体内也应剔除。穿盒线段两端可都在盒外，CPU 和 GPU 应保留盒内部分。

尚待决定的是，已有固定项因扩大盒或 resize 变得不可行时，如何放宽约束或切换模式。此情形与用户直接设置冲突镜头参数分开处理。Manual 首次切入尚无有效高度的正交镜头时，初始高度策略也待定。
