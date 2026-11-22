# 测试架构总纲（S0–S9）

> 定位：测试与 bench 的长期口径；不记录具体用例的逐条断言（那属于各片矩阵）。
> 契约源：`docs/design/design_drawing_pipeline.md` 的已落地部分 + 当前代码。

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
- 测试暴露真缺陷：停下报告（用例、期望 vs 实际、最小复现、疑似位置、影响面），等修后再进下一片。
- 设计明确接受的差异才允许 QEXPECT_FAIL/QSKIP，并带 known issue ID。

## 7. GL 策略

多路交叉，不绑死“必须真显卡”：

1. **结构**：`QCHART_GL_DEBUG` 日志 + `parseBatchLogs` 断言批次分组/计数/类型/半透明；`GlProgramProbe` 验证 shader 编译链接。
2. **行为**：`Fbo` 离屏渲染 + 像素读回；GL vs CPU 同场景像素对等。
3. **真实 GPU 冒烟**：`GlHostProbe` + QChartWidget3D GL 后端，抓 FBO、投影切换、DPR。
4. 不读私有 `m_batches`/VBO 字节；不上私有访问 shim。

## 8. 切片路线

| 切片 | 内容 |
|---|---|
| S0 | support 全量 + 自测 + 构建接线 + 2D widget/line CPU 冒烟 |
| S1 | 相机 + 投影单元 |
| S2 | Axis + 轴类型 + 边框轴 |
| S3 | Series 收集（2D 四类 + 3D 三类） |
| S4 | Layer 脏表 + 段生命周期 |
| S5 | Renderer CPU + Axis matrix CPU |
| S6 | Widget 2D（容器/交互/更新链 CPU） |
| S7 | Widget 3D + GL（结构/离屏/真 GPU） |
| S8 | Bench（CPU B1 + GL B2） |
| S9 | 文档/脚本/索引/阶段记录收口 |

每片开工前先交该片矩阵（契约→用例→夹具→逐条断言→判别力），确认后再实现；一片真绿才进下一片。

## 9. 覆盖矩阵格式

| 契约/行为 | 用例 | 夹具/输入 | 断言 | 判别力 | 备注 |
|---|---|---|---|---|---|

矩阵行 = 用例；task = 一个测试类；每个 task 的完成定义：矩阵行全通过 + 关键断言有变异记录 + 文档更新 + 构建 0 error/0 warning。
