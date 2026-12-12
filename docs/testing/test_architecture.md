# 测试架构总纲（S0–S9）

> 阶段规划 · S0 建立测试工具和夹具，S1 验证[对象生命周期](S1_widget_lifecycle.md)。第 8 节给出后续顺序。旧记录保留原有编号。

> 定位：测试与 bench 的长期口径；不记录具体用例的逐条断言（那属于各片矩阵）。
> 生命周期以[对象生命周期契约](../design/object_lifecycle_contract.md)为准，绘制行为参考[绘制管线](../design/design_drawing_pipeline.md)。当前实现与目标分开记录。

## 1. 三层职责

| 层 | 驱动方式 | 判据 | 跑在哪 |
|---|---|---|---|
| 单元 | 边界数据表 | 纯数学/契约/段内结构 | offscreen，快 |
| 集成 | 操作序列与控制流 | 每步应有反馈，查到像素 | CPU + 真实 GL |
| 端到端 | demo 场景命令 | 目验产物 + 基线 | `QChartDemo` + 出图 |

## 2. `Test/support`：测试专用静态库

只被 `QChartUnitTests` / `QChartIntegrationTests` / 以后的 `QChartBench` 链接；不进产品库、不安装、无 Q_OBJECT/moc。

按功能分类（不是按 CPU/GPU 分）：

```
Test/support/
  Assertions.*      相等/角度/颜色/图像差/toString
  Pixels.*          ink/bounds/DPR/logical↔device/grab
  Artifacts.*       产物/临时目录
  Events.*          鼠标/滚轮/键/等待/RepaintCounter
  Observation.*     LogCapture/BatchLogParser/dirty lines
  Fixtures.*        Prim/Layer2D/Layer3D/Widget/Widget3D/Scene
  DataGenerators.*  sine/NaN/scatter/spherical/surface
  ProbeRenderer.*   ProbePainterRenderer
  GL.*              context/FBO/program/GL host/error
```

**放 support**：通用夹具、断言、观察钩子、测试数据、GL 上下文/FBO/日志解析。
**不放 support**：产品数学的替代实现、某个测试的期望/魔数、核心类 mock、私有成员访问 shim、新核心钩子。

## 3. 相等语义

```cpp
absEq(a,b,eps);              // |a-b| <= eps
relEq(a,b,relEps);           // |a-b| <= relEps * max(|a|,|b|)
near(a,b,absEps,relEps);     // 组合容差
fuzzyEq                     // near 的类型化别名
angleEq(a,b,epsDeg)          // 最短角差
pixelEq(a,b,epsPx)           // 屏幕位置绝对像素容差
```

- qreal 默认 1e-9/1e-9；QVector3D 默认 1e-6/1e-6；QPointF/QRectF 分量逐项。
- NaN 一律不相等；Inf 只与同号 Inf 相等。
- 颜色/图像用逐通道整数绝对容差，不走浮点相对容差。
- 每条测试矩阵断言必须注明用哪一档。

## 4. 像素语义

| 空间 | 谁用 | 约定 |
|---|---|---|
| logical | QWidget 坐标、`plotArea`、`QChartCamera::project`（传 logical plotArea 时） | 与 DPR 无关 |
| device | QImage 存储、`grabWidget`、`grabFramebuffer`、`Fbo::readPixel` | 物理像素 |

- `dprRect`：`floor(left/top)`、`ceil(right/bottom)`，覆盖被部分碰到的像素。
- `inkIn`/`diffInRect` 收 device QRect；`inkInLogical`/`diffInLogicalRect` 收 logical QRectF。
- `QRect` 的 `right()/bottom()` 含端点；越界 clamp。
- `grabWidget` 返回 device image，`devicePixelRatio()` 权威；`Fbo` 返回 DPR=1 raw image。
- `compareImages` 要求 device 尺寸一致；rect 是 device QRect；DPR 不参与比较。
- `plotArea` 一律 logical；`camera.project(cart, plotArea)` 的返回值与传入 plotArea 同一空间。

## 5. Ink / 图像比较

- `isInk(color, background=white, threshold=25)`：先 source-over 合成到背景，再取最大通道差。
- `inkIn`/`inkAll`/`inkBounds` 同样先合成背景。
- `compareImages` 两图合成到同一背景后逐通道比较；可选 alpha。
- `colorNear` 默认忽略 alpha；GL 回读需要时显式打开。

## 6. 运行面与纪律

- 每个测试类登记进构建；未登记文件的断言不算覆盖。
- `ctest` 追加 `-maxwarnings 0`；Windows 补 Qt `PATH`，非 Windows 用 offscreen。
- CPU 类排在 GL/QSKIP 类之前；GL 类放最后。
- 产物写 `applicationDirPath()/test_artifacts`，不污染源码树。
- 关键契约做变异反证：临时改核心 → 确认红 → 按原文恢复 → sha256 校验 → 复跑绿。
- 先记录失败并继续运行相互独立的用例。产品修复与测试变更分开，保留失败证据，修复后原样复跑。
- 设计明确接受的差异才允许 QEXPECT_FAIL/QSKIP，并带 known issue ID。

## 7. GL 策略

多路交叉，不绑死“必须真显卡”：

1. **结构**：`QCHART_GL_DEBUG` 日志 + `parseBatchLogs` 断言批次分组/计数/类型/半透明；`GlProgramProbe` 验证 shader 编译链接。
2. **行为**：`Fbo` 离屏渲染 + 像素读回；GL vs CPU 同场景像素对等。
3. **真实 GPU 冒烟**：`GlHostProbe` + QChartWidget3D GL 后端，抓 FBO、投影切换、DPR。
4. 不读私有 `m_batches`/VBO 字节；不上私有访问 shim。

## 8. 阶段路线

### 目录归属

| 阶段 | 主目录 | 归类依据 |
|---|---|---|
| S0 | `Test/support/` | 公共夹具、断言、探测器。工具自测暂由现有 unit 目标执行，支持库本身不引入测试入口 |
| S1–S4 | `Test/unit/tests/` | 按契约分目录，S1 用 `lifecycle/`，后续建议用 `axes/`、`geometry/`、`series/` |
| S5–S8 | `Test/integration/` | 依次覆盖增量收集、CPU 绘制、GL 绘制和端到端操作链 |
| S9 | `Test/bench/` | 性能基线和回归 |

按验收对象归类。S1 即使用真实 GL 宿主也只检查对象生命周期，后端绘制正确性放到 S7。既有文件随所属阶段迁移，不在本轮移动无关用例。

### 各阶段交付

共十个阶段。S0 是可持续补充的公共基础，S1 是首个产品契约。生命周期先验证“对象还能不能用”，S2–S5 验证“计算结果是否有效”，S6–S8 验证“用户实际看到什么”，最后才测性能。文档、脚本、证据和缺口清单随阶段交付。

| 阶段 | 负责的问题 | 进入下一阶段前应有的证据 |
|---|---|---|
| S0 测试基础与夹具 | 构建接线、断言、数据生成、事件推进、像素读回、GL 探测和夹具自测 | 用已知输入和反例验证所用工具。Widget 冒烟只确认环境可运行 |
| S1 对象生命周期 | 2D/3D 所有权、挂接、换层、提前销毁、延迟回调及 GL 宿主释放 | [生命周期计划](S1_widget_lifecycle.md)逐行回填，拒绝后原场景可用，销毁后旧关系失效 |
| S2 Axis | Data 与 Numeric 翻译、类别和时间边界、范围、刻度、边框占位 | 固定输入得到预期数值、标签和尺寸，覆盖不可逆及无效值 |
| S3 Projection 与 Camera | Numeric、Cartesian、像素的正反变换，观察窗口、fit 和交互数学 | 已知点、奇点、往返误差和非等比窗口的数值断言 |
| S4 Series 与图元 | 二维三维系列收集、过滤、标签绑定和段归属 | 单独收集时逐项检查 Numeric 产物，无需绘制设备 |
| S5 Layer 与增量更新 | 轴段、系列段、成员归并、失效传播、收集重入 | [脏变量契约](../design/invalidation_contract.md)中 T1–T8 的结构与计数部分，证明哪些结果复用 |
| S6 CPU 绘制 | 变换、细分、裁剪、轴与网格、标签及像素 | 固定 Scene 在 QPainter 上的几何和像素判据，投影往返不污染输入 |
| S7 GL 绘制 | 程序、批次、离屏与真实设备、DPR、CPU/GL 对等 | 同场景分后端记录结果、容差和缺失的硬件覆盖 |
| S8 Widget 集成 | 二维三维布局、交互、换层、后端切换、完整更新链 | 从用户操作到帧结果，补齐 T1–T8 的屏幕证据。拾取和动画待各自契约确定后接入 |
| S9 性能与回归 | CPU B1、GL B2、交互场景及版本比较 | 固定数据量、环境和操作序列，报告基线、波动及回归判断 |

S1 可直接复用已验证的 S0 工具，未用到的夹具不阻塞首批测试。S8 的 CPU 路径可在 S6 后开始，GL 部分依赖 S7。缺少 GL 环境时明确标出待补项。旧版 S1 的相机与投影移到 S3，原 S4 的段生命周期归 S5，和 S1 的对象生命周期分开。

## 9. 各阶段的实施计划格式

动手前列出要新增、修改或复用的文件，以及每个文件负责和不负责的内容。每项用例指定文件、稳定编号、契约、触发方式和可判定的预期。最后一列只供实测回填。

| 编号 | 目标文件或槽 | 契约 | 前置条件与操作 | 预期及反例 | 实测结果 |
|---|---|---|---|---|---|
| | | | | | |

结果为空表示尚未按本轮计划验证。实施后记录环境、结论和证据路径。阶段完成要核对构建登记、用例清单、关键断言的判别力和未覆盖项。历史运行数据保存在独立证据目录。
