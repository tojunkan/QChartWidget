# QChartProjectionFactory

## 1. 类概述

Projection 模块 · [include/projection/QChartProjectionFactory.h](../../include/projection/QChartProjectionFactory.h) · main 声明对照目标设计。

无基类。记录旧枚举如何分派内置映射。历史入口，暂缓接入。工具类只用静态方法。不建议派生。

## 2. 基本使用

为极坐标图创建映射时，直接构造 [QPolarProjection](QPolarProjection.md)。旧工具头存在实例化风险，不将其作为示例依赖。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
static std::unique_ptr<QChartAbstractProjection> create(QChartAbstractProjection::CoordinateSystem type);
static std::unique_ptr<QChartProjection> createFunctional(std::function<QPointF(qreal, qreal)> forward, std::function<QPointF(qreal, qreal)> backward = nullptr, QRectF defaultBounds = QRectF(0, 0, 10, 10), std::function<QRectF(const QRectF&)> dataToView = nullptr, std::function<QRectF(const QRectF&)> viewToData = nullptr, QString name0 = "x", QString name1 = "y");
```

`create` 为五种内置映射返回 unique_ptr，调用方接管。Functional 分支告警并返回空。Functional3D 落入默认分支，可能返回二维笛卡尔对象。`createFunctional` 尝试转交二维回调与默认域。

## 4. 扩展接口 · 开发者

没有虚扩展点。开发者可以直接提供具体定义，不必向核心注册枚举。

## 5. 内部实现 · 库作者

无注册表或私有对象。函数内创建实例，不缓存任何返回指针。

## 6. 核心运行机制

旧入口先按枚举选择类，再构造实例。调用方仍需检查空值和实际维度。目标配置直接接收定义及参数，创建方式不参与身份判断。

## 7. 相关类与参考文档

- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

是否保留仅供菜单选择的内置映射列表？取决于示例是否需要集中列举。

## 9. 实现差异与待办事项（临时）

头文件内 `createFunctional` 尝试实例化抽象的 [QFunctionalProjection](QFunctionalProjection.md)，包含头文件就可能编译失败。解除核心工厂依赖，以无需改枚举即可接入窗口的外部映射验收。
