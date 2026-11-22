# S0 生命周期矩阵实测现场（2026-11-22）

> 用途：保存 W1–W17 的实测结果与崩溃栈，供后续修复生命周期契约时对照。
> 状态：**未修改生产代码**。生命周期修复由用户本人负责；本目录只保留现场。

## 构建/运行

- 构建：`build-msvc/build_unit_tests.bat`（MSVC + Qt 6.11.1，Debug，Ninja）
- 单个用例：
  ```bat
  set PATH=E:\Qt\6.11.1\msvc2022_64\bin;%PATH%
  QChartUnitTests.exe -test TestWidgetLifecycle <function> -o <function>.txt,txt
  ```
- 测试源码：`Test/unit/tests/test_widget_lifecycle.{h,cpp}`

## 结果总表

| # | 用例 | 结果 | 关键证据 |
|---|---|---|---|
| W1 | `widgetOwnsLayerAndAxes` | PASS | 父子持有正常析构 |
| W2 | `layerDestroyedBeforeWidget` | **SEGV (139)** | `~QChartAbstractWidget` → `std::function::operator=` → `_Tidy` |
| W3 | `layerDestroyedWithPendingPaint` | **SEGV (139)** | `paintEvent → renderLayers → ensureSceneCollected`（悬垂 `m_layer`） |
| W4 | `axisDestroyedBeforeLayerCollect` | **SEGV (139)** | `QChartLayer::drawGrid` 访问悬垂 `m_axisX` |
| W5 | `axisDestroyedBeforeWidgetRelayout` | **SEGV (139)** | `camera.viewChanged → updateAxes → QChartAxis::setRange`（悬垂轴） |
| W6 | `seriesDestroyedBeforeLayerCollect` | **SEGV (139)** | `collectSeriesPrimitives → QChartSeries::name`（悬垂 series） |
| W7 | `seriesDestroyedWithPendingPaint` | **SEGV (139)** | 同 W6，经 `paintEvent → ensureSceneCollected` |
| W8 | `widgetDestroyedBeforeLayer` | PASS | `scheduleRepaint` 已解绑，layer 置脏不回调 widget |
| W9 | `layerReplacementDisconnectsOldView` | **FAIL** | 旧层相机平移后，新层轴范围从 `(-5,-5 10x10)` 变成 `(-9,-10 20x20)` |
| W10 | `projectionReplacedWithPendingPaint` | PASS | 换投影后 paint 正常 |
| W11 | `glHostDestroyedWithWidget` | PASS | 真 GL 4.3；host/renderer 随 widget 析构 |
| W12 | `widget3DOwnsLayerAndAxes` | PASS | 3D 父子持有正常析构 |
| W13 | `widget3DLayerDestroyedBeforeWidget` | **SEGV (139)** | `QChartWidget3D::renderLayers → ensureSceneCollected`（悬垂 3D layer） |
| W14 | `widget3DSeriesDestroyedBeforeCollect` | **SEGV (139)** | `QChartLayer3D::collectSeriesPrimitives → QChartSeries::name` |
| W15 | `parentAndMemberDoubleOwnership` | SKIP | 由 W11 覆盖（GL host 的 unique_ptr + QObject parent） |
| W16 | `stackObjectWithParentIsDocumentedHazard` | SKIP | 栈 QObject 带 parent 是 Qt 误用；当前 API 无守卫 |
| W17 | `layerBoundToForeignAxes` | **FAIL** | widget 登记 Axis1/2，layer 绑定 Axis3/4；`widget.axes()` 不含 layer 的轴 |

统计：**8 个崩溃、2 个断言失败、5 个通过、2 个跳过**（通过含 W8/W10/W11/W12/W1）。

## 现场结论

这不是单点笔误，而是**非拥有裸指针 + 异步重绘**的系统性契约缺口：

1. `QChartAbstractWidget::m_layer` 裸指针；layer 先销毁后：
   - 析构期写 `m_layer->scheduleRepaint` → W2；
   - pending paint 走 `renderLayers → ensureSceneCollected` → W3。
2. `QChartLayer::m_axisX/m_axisY` 裸指针；轴先销毁后 `drawGrid` → W4；
   `QChartWidget::m_axes` 裸指针；`viewChanged → updateAxes` 写悬垂轴 → W5。
3. `QChartLayer::m_series`、`QChartLayer3D::m_series3D`、`QChartSegment::owner` 裸指针；
   series 先销毁后 collect → W6/W7/W14。
4. `QChartWidget3D::m_layer3D`/基类 `m_layer` 裸指针；3D layer 先销毁后 paint → W13。
5. 换层只解绑旧层 `scheduleRepaint`，没有断开旧层 `viewChanged` → W9。
6. `addLayer` 对“widget 轴 ≠ layer 轴”只 `qWarning`，不建立一致性 → W17。

修复方向（供参考，未实施）：统一 `QPointer`/`destroyed` 通知策略；换层时断开旧层全部连接；明确“轴必须由 layer 构造绑定并登记到 widget”的契约，违反时拒绝而不是只警告。

## 文件

- `<case>.txt`：QTest 结果（PASS/FAIL/SKIP）
- `<case>.stdout.txt`：stdout + 崩溃栈
- `W2_crash_*` / `W3_crash_*`：最早两次手工复现的原始日志