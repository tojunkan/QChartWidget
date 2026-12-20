# QFunctionalProjection3D

## 1. 类概述

Projection 模块 · [include/projection/3d/QFunctionalProjection3D.h](../../include/projection/3d/QFunctionalProjection3D.h) · main 声明对照目标设计。

继承 [QChartProjection3D](QChartProjection3D.md)。记录将外部回调包装成三维投影的早期方案。历史入口，暂缓接入。仍为抽象类。不建议派生。

## 2. 基本使用

需要自定义空间扭转时，从 [QChartProjection3D](QChartProjection3D.md) 开始。本类缺少完整 shader 实现，不能直接构造。不要向旧构造函数传入捕获短生命周期对象的回调。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QFunctionalProjection3D(std::function<QVector3D(qreal n0, qreal n1, qreal n2)> forward, std::function<QVector3D(qreal x, qreal y, qreal z)> backward = nullptr, QVector3D defaultDataMin = QVector3D(0, 0, 0), QVector3D defaultDataMax = QVector3D(1, 1, 1), std::function<QCube(const QVector3D&, const QVector3D&)> boundsFn = nullptr, QString name0 = "u", QString name1 = "v", QString name2 = "w");
CoordinateSystem type() const override;
QVector3D toCartesian(qreal n0, qreal n1, qreal n2 = 0.0) const override;
QVector3D fromCartesian(const QVector3D& cart) const override;
QCube computeViewCube(const QVector3D& dataMin, const QVector3D& dataMax) const override;
std::pair<QVector3D, QVector3D> defaultDataBounds() const override;
```

构造时接收函数、默认域和维名。`toCartesian` 调用 forward，`fromCartesian` 调用 backward，缺少对应函数时返回 NaN 分量。`type()` 仅标记函数包装类别。

## 4. 扩展接口 · 开发者

无新增 protected 状态。旧接口允许省略 backward，正式映射必须提供反算。开发者目前应从维度基类实现具名类型，显式给出正向 GLSL。

## 5. 内部实现 · 库作者

`m_forward`、`m_backward` 按上述 std::function 类型保存构造回调，捕获引用的寿命由提供者保证。`QVector3D m_defaultDataMin, m_defaultDataMax` 默认全零与全一。`m_boundsFn` 保存可空的 boundsFn。

## 6. 核心运行机制

`defaultDataBounds` 返回保存的域。`computeViewCube` 优先使用 boundsFn，否则走基类采样。反算范围继承基类。

## 7. 相关类与参考文档

- [QChartProjection3D](QChartProjection3D.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

采用保留闭包类型的模板，还是等待数学表达式工具统一生成？比较生成代码体积、定义身份及双端一致性。

## 9. 实现差异与待办事项（临时）

尚未实现两个纯虚 GLSL 接口，无法直接构造。若恢复入口，需同时验证必需的反算、正向 shader、同包装不同公式的区分及无效域。
