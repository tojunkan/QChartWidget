# QChartProjection

## 1. 类概述

Projection 模块 · [include/projection/2d/QChartProjection.h](../../include/projection/2d/QChartProjection.h) · main 声明对照目标设计。

继承 [QChartAbstractProjection](QChartAbstractProjection.md)。用两个标量定义平面坐标映射，为 Layer 提供矩形取景。抽象类。开放给开发者直接派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QPolarProjection mapping;
const QChartProjection& p = mapping;
const auto b = p.defaultDataBounds();
const auto v = p.computeViewRect(b);
const auto observed = p.computeDataBounds(v); // 观察结果，避免循环拟合
```

示例另需包含 `QPolarProjection.h`。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QChartProjection(QString name0 = "x", QString name1 = "y");
virtual ~QChartProjection() = default;
virtual QPointF toCartesian(qreal num0, qreal num1) const = 0;
virtual QPointF fromCartesian(qreal x, qreal y) const = 0;
virtual QRectF computeDataBounds(const QRectF& viewRect) const = 0;
virtual QRectF computeViewRect(const QRectF& dataBounds) const = 0;
virtual QRectF defaultDataBounds() const;
QVector3D toCartesian(const QVector3D& num) const final;
QVector3D fromCartesian(const QVector3D& cart) const final;
int dimension() const final;
```

构造参数按 Numeric 顺序命名。虚析构不接管调用者。`dimension()` 固定为 2。两个标量分别表示 Numeric 分量或 Cartesian 的 x、y。`defaultDataBounds()` 默认给出两个 [0,10] 区间。默认域仅在首次缺少目标时参与取景。

## 4. 扩展接口 · 开发者

没有新增 protected 状态。通过 public 虚函数扩展。实现两组标量点映射和两组矩形范围运算。例如 Wave 按横区间的波峰与波谷计算纵区间。两个 final 向量入口忽略输入 z，输出 z 为零。 具体类同名重载可能隐藏向量入口，统一调用可经基类引用。

## 5. 内部实现 · 库作者

无新增私有成员。QPointF 进入 QVector3D 时会收窄为 float，精度敏感的二维运算优先走标量入口。

## 6. 核心运行机制

显式 Numeric 目标经 `computeViewRect` 求 Cartesian 矩形，Camera 按原策略适配。Layer 用最终视野调用 `computeDataBounds`。反算失败时跳过依赖它的网格，禁止用反算结果循环取景。

## 7. 相关类与参考文档

- [QChartAbstractProjection](QChartAbstractProjection.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

范围失败使用独立状态还是可空返回值？测试需区分缺少输入、全无效和合法退化范围。

## 9. 实现差异与待办事项（临时）

将固定维度查询与 ChartDimension 对齐，点、默认域及范围操作贯通同一实参视图。用非零参数与零槽内置类对照。
