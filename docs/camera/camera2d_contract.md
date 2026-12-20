# 二维 Camera · 取景、坐标转换与 G1

模块设计专题 · [三维对照](camera3d_contract.md) · [配置提交与 G2](../design/configuration_contract.md) · [绘制管线](../design/design_drawing_pipeline.md)

## 1. 视野的含义

**配置归属。** 二维表记录 viewRect、fitMode、fitStrategy 和 scale。平移与缩放依次作用于候选矩形，布局适配还要读同轮策略。 Camera 直接持有同型 Current 与 Pending，计算仍由 Camera 执行。未挂接时操作继续复合到 Pending，坐标换算始终依据 Current。没有有效变换时报告不可用。帧首由 Widget 收集目标相机输入，计算结果进入整帧的独立 camera 栏。矩阵与系数只以发布结果为准。

[相机配置](../../include/cameras/CameraConfiguration.h)由 `configuration()` 和 `pendingConfiguration()` 按值提供。层内相机通过准入检查后编辑 Pending，独立构造的相机直接更新 Current。解绑只使变换失效，视野和未提交输入保留。

用户改变窗口比例时，时间序列通常需要保留指定区间，极坐标图则需要保持圆形。Layer 的 Camera 保存 Cartesian 视野，Layout 提供逻辑绘图区。无旋转时 viewRect 同时规定目标区域和裁剪边界。Projection 负责 Numeric 与 Cartesian 的转换。

图层第一次参与提交时优先使用已填写的目标。卸层后重新挂接保留视野，按新布局复核适配。设 P 为映射，V 为最终视野，dataBounds 的目标为原像集合 {n | P(n) ∈ V} 的轴对齐包围盒。正反包围一般不可逆，不能用上轮反算值初始化本轮视野。

## 2. G1 · 二维计算依赖

箭头表示输入变化可能要求重算下游。虚线只在首次取景或显式 Numeric 取景时成立。活动层选择决定读取哪组参数，兼容性检查属于写入前提。

```mermaid
flowchart TD
    S[窗口逻辑尺寸] --> A[plotArea]
    M[margins] --> A
    A --> H[有效长宽比]
    Vp[本层已有视野或手动请求] --> V0[本次目标矩形 V0]
    P[Projection 定义与参数] -.-> T[正向范围计算]
    B0[默认范围或显式 Numeric 请求] -.-> T
    T -.-> V0
    V0 --> V[最终 viewRect]
    H --> V
    F[fitMode / fitStrategy / scale] --> V
    V --> Z[中心与 zoom]
    V --> B[dataBounds]
    P --> B
    A --> X[Cartesian 与 Qt 双向变换及比例尺]
    V --> X
    B --> G[二维网格]
    G --> Scene[ChartScene]
    Series[普通 Numeric Series] --> Scene
    Scene --> R[Renderer]
    P --> R
    X --> R
```

1. Layout 从窗口尺寸和四边距计算逻辑绘图区。GL 宿主的整数几何由它派生。换层不改变布局。仅移动绘图区会改变屏幕变换的平移项。
2. V0 是临时输入。已有视野时单独换投影沿用该视野。仅缺少初始视野且无手动目标时才取投影默认范围。显式取景通过目标投影正算 V0，不把反算结果反馈到下一帧。
3. 手动设置合法矩形同时填写 Stretch，即使矩形未变。非等比缩放也回退，平移、等比缩放及显式 Numeric 取景保留模式。后续显式设置模式仍按调用顺序生效。
4. Stretch 保留 V0。Preserve 取目标面积 S 和有效绘图区宽高比 r，宽高为 `sqrt(S*r)`、`sqrt(S/r)`，按屏幕视觉方向保持锚点。Expand/Crop 还考虑 scale。仅在相应输入变化时适配，不能每帧重复应用 scale。
5. Camera 集中处理 Y 反向。比例尺为绘图区宽高分别除以视野宽高。相同宽高比的尺寸变化可改变比例尺而不改变视野。无有效绘图区时不做除法，保留待适配目标，布局恢复时继续。
6. Layer 根据最终视野和投影反算 Numeric 包围范围并保存。非线性采样结果可能遗漏极值，不能用作可靠的排除裁剪。反算失败只停用依赖该结果的工作。区分输入未齐、计算失败和有效结果，禁止将旧结果当成新结果。

网格规则、样式、可见性和模式属于内容。环境相关 Series 读取 Current，普通 Numeric 图元无需因取景重建。Renderer 同时读取同帧的 Configuration 和 Scene。后端缓存比较上次实际消费的输入。

## 3. 请求、适配与发布

Camera 独占视野和适配模式的写入权。请求的语义决定是否保留模式。同一个用户既可能要求严格显示指定矩形，也可能要求按已有模式适配一片数据。只看调用者身份或新旧矩形无法区分这两种请求。

| 入口 | Camera 如何处理 |
|---|---|
| 手动 `setViewRect(rect)` | 合法请求一律采用指定的 Cartesian 矩形并进入 Stretch，即使与旧矩形同比例或完全相同。实际退出 Preserve 时提示调用者。此规则与 plotArea 是否就绪无关 |
| 平移、设置中心、等比缩放 | 保留模式，直接计算新视野 |
| 主动非等比缩放 | 采用用户指定的两个缩放因子，从 Preserve 回退到 Stretch 并提示 |
| `fitToNumericBounds()` 或首次无视野时的默认取景 | Layer 通过目标 Projection 得到 Cartesian 目标矩形，交给 Camera 按原模式适配。不得转调手动设置入口 |
| 布局变化 | Widget 提供有效 plotArea，Camera 以当前视野为目标，按原模式适配 |

Stretch 保留目标矩形。Preserve 按绘图区长宽比调整目标矩形，保持其面积及所选视觉锚点，可能裁掉部分目标。锚点的上、下指屏幕方向。缺少有效 plotArea 时不得用零尺寸计算比例，待布局有效后再适配。

**内部提交。** 建议 Camera 的各入口先计算候选矩形和目标模式，再由私有提交方法统一检查坐标、尺寸及端点有限、宽高为正。失败保留原状态，不发通知。分别判断矩形和模式是否改变，先同步两个字段，待整轮 Current 发布并初始化 Pending 后再按变化项发送 `fitModeChanged(mode)` 和 `viewChanged()`。仅模式变化也必须可观察。Layer 通过取景接口传入目标和绘图区，无需直接写相机字段。一次适配只提交最终矩形，避免中间视野触发重复失效。

**提交边界。** 私有 `commitViewRect(rect, mode)` 不读取 plotArea。调用方负责选择模式，在有有效绘图区且需要适配时算好目标视野。Widget 和 Layer 转发手动设置时遵守同一契约。S3 应验证首次布局前后行为一致、Preserve 下设置相同矩形只通知模式变化、Stretch 下重复设置完全静默，以及无效请求不退出 Preserve。

## 4. 矩形适配与九个视觉锚点

设目标宽高为 w、h，绘图区宽高比为 a。尺寸均为有限正数。以下先求适配尺寸，最后放置矩形。

| 模式 | 最终宽高 | 使用场景 |
|---|---|---|
| Stretch | w、h | 横轴以毫秒计、纵轴以百分比计，保留两个独立跨度 |
| Preserve | √(wha)、√(wh/a) | 默认模式。圆保持为圆，横纵单位等长，resize 不引起面积累积漂移 |
| Expand | s·max(w,ah)、s·max(h,w/a) | s=1 时完整容纳目标，必要时扩大一侧 |
| Crop | s·min(w,ah)、s·min(h,w/a) | s=1 时在目标内截取等比例矩形 |

额外倍率 s 默认为 1，仅用于 Expand 和 Crop。相同输入重复排帧不得反复乘 s。Preserve 保持 Cartesian 面积，窗口尺寸变化仍可改变每单位对应的像素数。

锚点的水平份额 u 从左到右取 0、1/2、1，垂直份额 v 从视觉底部到顶部取 0、1/2、1。两两组合覆盖四角、四边中点和中心，默认居中。新尺寸为 w′、h′ 时，新的数值下界为

```text
xMin′ = xMin + u (w − w′)
yMin′ = yMin + v (h − h′)
```

KeepTop 保持 yMax，KeepBottom 保持 yMin。正高度 Cartesian QRectF 的 top() 给出 yMin，不能直接用它指代视觉上边。

## 5. Cartesian 与 Qt 点互算

按 ChartDimension 选择二维路径。Camera 提供 `cartesianToPixel(point, plotArea)` 和 `pixelToCartesian(pixel, plotArea)`，点的输入输出均用 QPointF，往返不经过 QVector3D 或 Ray。调用方从同一份 Current 取得视野和有效绘图区，显式传入 plotArea。未就绪时跳过依赖该变换的工作。

Pixel 使用 Widget 局部逻辑像素，包含绘图区左上角偏移。Cartesian 的 Y 正向朝上，Camera 在与 Qt 互算时统一反向。当前 GL 的 NDC 正 Y 同样朝上，矩阵不再翻转。设备像素比和宿主原点由后端处理。

S3 用非零绘图区偏移、非等比缩放和偏离原点的视野验证四角、中心及双向往返。再用横坐标 10⁹ 和 10⁹ + 1 检查窄视野下的点互算，单独验证 Camera 精度。

设绘图区左上角为 (l,t)，宽高为 W、H。令 rx=W/w、ry=H/h，w、h 取最终视野尺寸。点与位移要分别处理。

```text
px = l + (x − xMin) rx         x = xMin + (px − l) / rx
py = t + H − (y − yMin) ry     y = yMin + (t + H − py) / ry
```

抓住画面拖动 (dx,dy) 时，视野平移 (−dx/rx,+dy/ry)。绕光标缩放时先反算锚点 c，再将视野每个端点 q 变为 c + k(q − c)，k 是正的跨度倍率。等比缩放后锚点应回到原像素。使用同一对视野与绘图区，避免混读新旧值。

### 5.1 发布可复用的变换

Camera 用最终 viewRect 和有效 plotArea 一次生成双精度变换结果。Current 保存 Cartesian 原点 (xMin,yMin)、对应的逻辑像素 (l,t+H)、正向比例 (rx,ry) 及反向比例 (1/rx,1/ry)。保留局部原点，先求差再缩放。Y 反向按上式处理一次。

同一环境的所有点、文字锚点与交互换算复用系数。显式传入不同绘图区时不能沿用旧系数。仅平移绘图区时更新像素原点，比例不变。输入无效时将变换标为不可用，不能返回上一轮系数。最终变换变化通过 [CameraTransformChanged](../design/configuration_contract.md) 报告。

## 6. 验收判据

- 同帧批量正反算复用同组系数。仅平移绘图区后，像素位移与绘图区位移一致，反算同一 Cartesian 点仍能往返。
- 视野 (0,0,10,10)、绘图区 (20,30,800,600) 时，原点映射到 (20,630)，右上角映射到 (820,30)，中心映射到 (420,330)。独立检查角点，避免正反两次同向错误抵消。
- Preserve 下将 10×10 目标适配到 4:1，得到 20×5。KeepTop 保持原上界 10，故新下界为 5。切回原比例检查面积和锚点。
- 同一视野仅移动绘图区，复用 dataBounds。初始布局无效后恢复时按保留目标适配。其余跨帧判据见[配置契约](../design/configuration_contract.md)。

## 7. 待讨论的问题

HitTester 阶段再确定是否公开位移互算。位移忽略原点平移，Stretch 下圆形像素容差在 Cartesian 中可能对应椭圆。大坐标偏置方案另议，必须在首次单精度量化前保留局部差值，并区分 Numeric 与 Cartesian 空间，非线性投影一般不能直接交换平移与投影的顺序。
