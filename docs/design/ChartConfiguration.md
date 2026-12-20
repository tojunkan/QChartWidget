# ChartConfiguration

## 1. 类概述

跨模块环境快照 · [ChartConfiguration.h](../../include/scene/ChartConfiguration.h)。普通 C++ 值类型，默认构造，无继承要求。配置查询按值返回，修改副本不会改变宿主。

组织一个窗口同一轮发布的绘制环境。Widget 负责发布，Series 与 Renderer 只读消费。与 ChartScene 配对，后者保存绘制内容。

## 2. 基本使用

自定义 Series 在收集时要读取当前观察范围。先检查是否有活动层，再检查所需分支和范围的可用性。

```cpp
const auto current = widget.configuration();
if (!current.layer || !current.camera) return;
// 继续检查 current.layer->dataBounds 的可用性
```

## 3. 公共接口 · 用户

[窗口](../../include/widgets/WidgetConfiguration.h)、[层](../../include/layers/LayerConfiguration.h)和[相机](../../include/cameras/CameraConfiguration.h)分别定义自己的值表。`WidgetConfiguration widget` 始终存在。`std::optional<LayerConfiguration> layer` 在无活动层时为空。`std::optional<CameraConfiguration> camera` 与 layer 平级，两者同时存在或同时缺席。活动层存在时，身份、层和相机维度必须匹配。有层仍可能缺少布局或反算结果。普通查询返回 Current，`pendingConfiguration()` 由持有者提供，只用于观察请求。

## 4. 扩展接口 · 开发者

无 protected 修改入口。业务字段放入所属 Widget 或 Layer 的[扩展块](extension_contract.md#extensions)。自定义输出后端使用传入的同帧环境，不能重新查询 Pending 拼装场景。

## 5. 内部实现 · 库作者

没有独立调度器、信号或 QObject 所有权。快照可共享不可变定义，不得经可变别名改变旧值。层身份不延长 QObject 寿命。Renderer 通过 QChartScene 的 configuration 与 changes 取得同帧快照与 Δ。

## 6. 核心运行机制

Widget 帧首收集候选输入，领域对象完成计算，Widget 按 G1 汇总到临时 next，在通知前统一发布局部表和整帧值。通知中新请求进入下一轮。没有新提交时复用 Current，传空 Δ。

## 7. 相关类与参考文档

[读取契约与旧查询对照](configuration_contract.md#reading) · [帧首提交与测试判据](configuration_contract.md) · [消费者失效规则](../design/invalidation_contract.md)

## 8. 待讨论的问题

后续可测量高频读取的复制成本，再决定是否提供短期只读视图。
