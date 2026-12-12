# S0 生命周期矩阵 · 2D 完成后的实测（2026-11-22）

> 2D 轴/layer/series 生命周期已改完；3D 未动。
> 测试已按新契约改写：attached 轴 heap+parent=widget；预期 QWARNING 用 `QTest::ignoreMessage` 断言。

## 结果：14 PASS / 2 SEGV / 0 SKIP

| # | 用例 | 结果 | 说明 |
|---|---|---|---|
| W1 | `widgetOwnsLayerAndAxes` | PASS | 父子持有正常析构 |
| W2 | `layerDestroyedBeforeWidget` | PASS | `m_layer` QPointer 为空，析构安全 |
| W3 | `layerDestroyedWithPendingPaint` | PASS | layer 先销毁 + pending paint 安全返回 |
| W4 | `axisDestroyedBeforeLayerCollect` | PASS | **期望 QWARNING**；layer 轴 QPointer 置空，collect 降级 |
| W5 | `axisDestroyedBeforeWidgetRelayout` | PASS | **期望 QWARNING**；relayout/paint 安全 |
| W6 | `seriesDestroyedBeforeLayerCollect` | PASS | **期望 QWARNING**（series destroyed → removeSeries）；collect 安全 |
| W7 | `seriesDestroyedWithPendingPaint` | PASS | **期望 QWARNING**；paint 安全 |
| W8 | `widgetDestroyedBeforeLayer` | PASS | teardown 静默；layer 轴 QPointer 置空 |
| W9 | `layerReplacementDisconnectsOldView` | PASS | 同轴换层；旧层 viewChanged 已断开 |
| W10 | `projectionReplacedWithPendingPaint` | PASS | 换投影 + paint |
| W11 | `glHostDestroyedWithWidget` | PASS | 真 GL 4.3 |
| W12 | `widget3DOwnsLayerAndAxes` | PASS | 3D 父子持有正常析构 |
| W13 | `widget3DLayerDestroyedBeforeWidget` | **SEGV** | 3D layer 仍是裸指针：`QChartWidget3D::renderLayers → ensureSceneCollected` |
| W14 | `widget3DSeriesDestroyedBeforeCollect` | **SEGV** | 3D series 仍是裸指针：`QChartLayer3D::collectSeriesPrimitives → QChartSeries::name` |
| W15 | `parentAndMemberDoubleOwnership` | PASS | GL host `unique_ptr` + QObject parent 单次销毁 |
| W16 | — | N/A | 栈 QObject 带 parent 是 Qt 误用；已从可执行矩阵移除 |
| W17 | `layerBoundToForeignAxes` | PASS | **期望 QWARNING**；layer 被拒绝，轴表不合并 |

## 2D 契约已验证

- 2D attached 轴必须 `parent()==widget`；违规构造被拒绝并 QWARN。
- `m_layer` QPointer：layer 先销毁 / pending paint 不崩。
- `QChartLayer::m_axisX/m_axisY` QPointer：轴先销毁 → 置空 + collect 降级。
- 2D series：destroyed → `removeSeries` + QWARNING；collect/paint 不再访问悬垂 series。
- 换层断开旧层全部连接；旧层相机不再驱动新层轴。
- 外来轴被拒绝，不 attach、不合并轴表。
- W6/W7 的 QWARNING 是**新契约的预期行为**，已用 `ignoreMessage` 显式断言，不再是“静默假绿”。

## 仍红：3D（本批未改）

- **W13**：`QChartWidget3D::m_layer3D`/基类 `m_layer` 仍为裸指针；删 3D layer 后 paint 崩在 `ensureSceneCollected`。
- **W14**：`QChartLayer3D::m_series3D` 仍是裸指针；`collectSeriesPrimitives` 读已销毁 series 的 `name()`。
  另外注意：`QCHART_DIRTY_MSG(QStringLiteral("...").arg(s->name()))` 的参数会**无条件求值**，即使日志关闭也会先解引用 `s`；3D series 修复时应把 `name()` 提前捕获或加 `isDebugEnabled()` 守卫。

## 运行

```bat
set PATH=E:\Qt\6.11.1\msvc2022_64\bin;%PATH%
QChartUnitTests.exe -test TestWidgetLifecycle <function> -o <function>.txt,txt
```

全类顺序会在 W13 崩；单跑 W1–W12、W15、W17 均为绿。

测试源码：`Test/unit/tests/test_widget_lifecycle.{h,cpp}`