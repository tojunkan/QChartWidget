# 测试架构总纲（S0–S10）

> 阶段规划 · [S0](S0_test_support.md) 随各专题维护公共测试工具，S1 验证[对象生命周期](S1_lifecycle.md)。第 8 节给出后续顺序。旧记录保留原有编号。

> 定位：测试与 bench 的长期口径；不记录具体用例的逐条断言（那属于各片矩阵）。
> 生命周期以[对象生命周期契约](../design/object_lifecycle_contract.md)为准，绘制行为参考[绘制管线](../design/design_drawing_pipeline.md)。当前实现与目标分开记录。

## 1. 三层职责

| 层 | 驱动方式 | 判据 | 跑在哪 |
|---|---|---|---|
| 单元 | 边界数据表 | 纯数学/契约/图元与标签结构 | offscreen，快 |
| 集成 | 操作序列与控制流 | 每步应有反馈，查到像素 | CPU + 真实 GL |
| 端到端 | demo 场景命令 | 目验产物 + 基线 | `QChartDemo` + 出图 |

## 2. `Test/support`：测试专用静态库

只被 `QChartUnitTests` / `QChartIntegrationTests` / 以后的 `QChartBench` 链接；不进产品库、不安装、无 Q_OBJECT/moc。

[S0 公共测试支持](S0_test_support.md)列出工具选择、事件等待、寿命检查和旧夹具退役规则。专题专用的对象组合与故障注入留在对应测试目录。必要的内部观测通过受限的测试访问入口完成，产品的继承权限由产品契约决定。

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
| S1–S5 | `Test/unit/tests/` | 按契约分目录，S1 用 `lifecycle/`，S2 用 `configuration/`，后续建议用 `geometry/`、`series/`、`grid/` |
| S6–S9 | `Test/integration/` | 依次覆盖增量收集、CPU 绘制、GL 绘制和端到端操作链 |
| S10 | `Test/bench/` | 性能基线和回归 |

按验收对象归类。S1 即使用真实 GL 宿主也只检查对象生命周期，后端绘制正确性放到 S8。既有文件随所属阶段迁移，不在本轮移动无关用例。

### 各阶段交付

S0 贯穿后续十个阶段，S1 是首个产品契约。生命周期先验证“对象还能不能用”，S2 验证配置何时生效，S3–S6 验证“计算结果是否有效”，S7–S9 验证“用户实际看到什么”，最后才测性能。文档、脚本、证据和缺口清单随阶段交付。

| 阶段 | 负责的问题 | 进入下一阶段前应有的证据 |
|---|---|---|
| [S0 公共测试支持](S0_test_support.md) | 构建接线、断言、数据生成、事件推进、像素读回、GL 探测和夹具自测 | 用已知输入和反例验证所用工具。Widget 冒烟只确认环境可运行 |
| S1 对象生命周期 | 2D/3D 所有权、挂接、换层、提前销毁、延迟回调及 GL 宿主释放 | [生命周期计划](S1_lifecycle.md)逐行回填，拒绝后原场景可用，销毁后旧关系失效 |
| [S2 Configuration](S2_configuration.md) | 请求、帧首提交、通知、快照和扩展块 | 对照 G2 验证准入与重入，按 G1 检查计算次数和最终变化集合 |
| S3 Projection 与 Camera | Numeric 到 Cartesian 的映射、取景与像素坐标、可见范围、fit 和交互数学 | 用已知点检查正向结果，在可逆域检查往返。覆盖奇点、非等比窗口及三维正交和透视取景 |
| S4 Series 与 Numeric 图元 | 固定输入或 DataProvider 提供数据，Series 生成图元与标签，声明支持的维度 | 检查指令类型、顺序、坐标及标签绑定。二维输入补零，二维消费忽略第三分量且保留原数据，受限类型按 supportsDimension 拒绝不支持的维度 |
| S5 环境消费者与 GridSeries | 读取已发布的 Current，依赖视窗的 Series 如何生成参考几何 | 给定可见范围检查二维两族线和三维 Box、FaceLine、Lattice 的 Numeric 几何及特判。两个环境分别取值，通过层配置和收集结果验证私有网格 |
| S6 Layer 与增量更新 | Scene 批次归并、共享 Series、参数订阅、缓存复用与收集重入 | 按[失效契约](../design/invalidation_contract.md)记录取数、生成和收集次数。平移仅更新依赖范围的内容，共享输入的两个消费者都获更新，帧内再次置脏不丢失 |
| S7 CPU 绘制 | 变换、细分、裁剪、网格和标签 | 固定 Scene，检查 QPainter 输出的几何与像素。切换投影再切回，原始指令保持不变 |
| S8 GL 绘制 | 程序、批次、离屏与真实设备、DPR、CPU/GL 对等 | 同场景分后端记录结果、容差和缺失的硬件覆盖 |
| S9 Widget 集成 | 二维三维布局、交互、换层、后端切换、完整更新链 | 从用户操作到帧结果，验证末项移除后旧像素清除、保留可见网格及静止后停止排帧。拾取和动画待各自契约确定后接入 |
| S10 性能与回归 | CPU B1、GL B2、交互场景及版本比较 | 固定数据量、环境和操作序列，报告基线、波动及回归判断 |

S1 可直接复用已验证的 S0 工具，未用到的夹具不阻塞首批测试。S9 的 CPU 路径可在 S7 后开始，GL 部分依赖 S8。缺少 GL 环境时明确标出待补项。

### 如何给跨阶段场景归类

按[核心架构](../design/architecture.md)划分测试边界。时间、类别等业务数据如何解释，由相应扩展自行验收。核心从约定的输入与 Numeric 指令开始验证。未来边框组件的布局归 S9，无需预设 Axis 对象。

以平移海岸线地图为例，S2 检查配置提交，S3 算出新范围，S4 用固定数据验证海岸线指令，S5 检查新范围对应的网格位置。S6 统计网格是否更新、海岸线是否复用。S7 和 S8 检查两个后端的画面，S9 从真实拖动验证整条链路。若在拖动后换层或销毁窗口，旧订阅能否断开归 S1。

现有 [TestGridSeries](../../Test/unit/tests/test_grid_series.cpp) 的投影就绪条件和几何断言归 S5，网格对象寿命仍归 S1。阶段归属按断言确定，无需为调整编号移动已有文件。

## 9. 各阶段的实施计划格式

动手前列出要新增、修改或复用的文件，以及每个文件负责和不负责的内容。每项用例指定文件、稳定编号、契约、触发方式和可判定的预期。最后一列只供实测回填。

| 编号 | 目标文件或槽 | 契约 | 前置条件与操作 | 预期及反例 | 实测结果 |
|---|---|---|---|---|---|
| | | | | | |

结果为空表示尚未按本轮计划验证。实施后记录环境、结论和证据路径。阶段完成要核对构建登记、用例清单、关键断言的判别力和未覆盖项。历史运行数据保存在独立证据目录。
