# S0 生命周期矩阵 · 新契约实测（2026-11-22）

> 对照：`../s0_lifecycle_2026-11-22/` 是修复前现场（8 崩 + 2 失败）。
> 本目录是生产侧 2D 轴/m_layer 契约修复后的结果；**测试已按新契约改写**，未改生产代码。

## 新契约（本次生产修复覆盖的部分）

- 2D attached 轴必须 `parent() == widget`；否则 `addAxis/addLayer` 拒绝 + qWarning。
- `QChartWidget::addLayer`：轴表为空时采纳 layer 两轴；完全一致则通过；否则拒绝 + qWarning，不 attach。
- `QChartAbstractWidget::m_layer` 改为 `QPointer`；换层断开旧层全部连接。
- `QChartLayer::m_axisX/m_axisY` 改为 `QPointer`；轴先销毁 → 置空 + 轴段脏 + collect 空轴降级。
- 轴 destroyed：registry 移除 + 布局脏 + 重绘 + qWarning（teardown 静默）。
- **未覆盖**：2D series、3D layer/series（本批未动）。

## 结果总表（12 PASS / 4 SEGV / 0 SKIP）

| # | 用例 | 结果 | 备注 |
|---|---|---|---|
| W1 | `widgetOwnsLayerAndAxes` | PASS | 父子持有正常析构 |
| W2 | `layerDestroyedBeforeWidget` | PASS | `m_layer` QPointer 为空；析构安全 |
| W3 | `layerDestroyedWithPendingPaint` | PASS | layer 销毁后 paint 安全返回 |
| W4 | `axisDestroyedBeforeLayerCollect` | PASS | **期望 QWARNING**（`ignoreMessage`）；layer 轴 QPointer 置空，collect 降级 |
| W5 | `axisDestroyedBeforeWidgetRelayout` | PASS | **期望 QWARNING**；relayout/paint 不崩 |
| W6 | `seriesDestroyedBeforeLayerCollect` | **SEGV** | series 未纳入新契约：`collectSeriesPrimitives → QChartSeries::name` |
| W7 | `seriesDestroyedWithPendingPaint` | **SEGV** | 同 W6，经 `paintEvent → ensureSceneCollected` |
| W8 | `widgetDestroyedBeforeLayer` | PASS | teardown 静默；layer 两轴 QPointer 置空 |
| W9 | `layerReplacementDisconnectsOldView` | PASS | 同轴换层；旧层 viewChanged 已断开 |
| W10 | `projectionReplacedWithPendingPaint` | PASS | 换投影 + paint |
| W11 | `glHostDestroyedWithWidget` | PASS | 真 GL 4.3 |
| W12 | `widget3DOwnsLayerAndAxes` | PASS | 3D 父子持有正常析构 |
| W13 | `widget3DLayerDestroyedBeforeWidget` | **SEGV** | 3D 未覆盖：`QChartWidget3D::renderLayers → ensureSceneCollected` |
| W14 | `widget3DSeriesDestroyedBeforeCollect` | **SEGV** | 3D 未覆盖：`QChartLayer3D::collectSeriesPrimitives → QChartSeries::name` |
| W15 | `parentAndMemberDoubleOwnership` | PASS | GL host `unique_ptr` + QObject parent；断言 parent 正确且只销毁一次 |
| W16 | — | N/A | 栈 QObject 带 parent 是 Qt 误用；已从可执行矩阵移除 |
| W17 | `layerBoundToForeignAxes` | PASS | **期望 QWARNING**；layer 被拒绝，`widget.layer()==nullptr`，轴表不合并 |

## 假绿修正

修复前 W2–W5、W7–W10 使用栈轴/无 parent 轴，在新契约下会被 `addAxis/addLayer` 拒绝，
只留下 QWARN 而测试仍 PASS——属于假绿。现在：

- 所有 attached 轴改为 `new QValueAxis(widget, ...)`（heap + parent=widget）；
- W4/W5/W17 显式 `QTest::ignoreMessage(QtWarningMsg, ...)` 断言预期的 QWARNING；
- W15 改为真实 GL host 所有权测试；
- W16 从测试和矩阵移除，标 N/A。

## 仍红（未在本批修复范围）

- **W6/W7**：2D series 仍是裸指针；`QChartLayer::m_series` 未加 destroyed 清理。
- **W13/W14**：3D layer/series 仍是裸指针；`QChartWidget3D::m_layer3D`、`QChartLayer3D::m_series3D` 未加 QPointer。

关键栈：

- W6/W7：`QChartSeries::name()` ← `QChartLayer::collectSeriesPrimitives()`
- W13：`QSet<QChartSeries*>::size()` ← `QChartAbstractLayer::ensureSceneCollected()` ← `QChartWidget3D::renderLayers()`
- W14：`QChartSeries::name()` ← `QChartLayer3D::collectSeriesPrimitives()`

## 运行

```bat
set PATH=E:\Qt\6.11.1\msvc2022_64\bin;%PATH%
QChartUnitTests.exe -test TestWidgetLifecycle <function> -o <function>.txt,txt
```

测试源码：`Test/unit/tests/test_widget_lifecycle.{h,cpp}`