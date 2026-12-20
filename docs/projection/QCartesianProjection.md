# QCartesianProjection

## 1. 类概述

Projection 模块 · [include/projection/2d/QCartesianProjection.h](../../include/projection/2d/QCartesianProjection.h) · main 声明对照目标设计。

继承 [QChartProjection](QChartProjection.md)。绘制保留原坐标的二维折线。可直接实例化，声明未封闭继承。新增公式建议从维度分支派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QCartesianProjection mapping;
const auto c = mapping.toCartesian(3, -2); // 约 (3, −2)
const auto numeric = mapping.fromCartesian(c.x(), c.y());
```

示例另需包含 `QCartesianProjection.h`。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QCartesianProjection();
CoordinateSystem type() const override;
bool isIdentityMapping() const override;
QPointF toCartesian(qreal num0, qreal num1) const override;
QPointF fromCartesian(qreal x, qreal y) const override;
QString glslToCartesian() const override;
QString glslFromCartesian() const override;
QRectF computeDataBounds(const QRectF& viewRect) const override;
QRectF computeViewRect(const QRectF& dataBounds) const override;
QRectF defaultDataBounds() const override;
```

无参构造，`type()` 返回 Cartesian。`toCartesian` 与 `fromCartesian` 同步按以下约定换算。x、y 原样往返。向量桥接和 GLSL 都把 z 置零。

默认域为 [0,10]²。正反矩形均原样返回。 两个 GLSL 方法提供对应方向的 vec3 表达式，供后端拼装。

## 4. 扩展接口 · 开发者

无新增 protected 成员。`isIdentityMapping()` 返回 true。派生类若改变公式，需取消恒等优化并重审继承的范围算法。

## 5. 内部实现 · 库作者

无私有运行状态。恒等优化仅覆盖 Numeric 到 Cartesian，不跳过 Camera。

## 6. 核心运行机制

用偏离原点的非正方形窗口检查范围，窗口纵横比由 Camera 处理。

## 7. 相关类与参考文档

- [QChartProjection](QChartProjection.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

暂无独立待定项。

## 9. 实现差异与待办事项（临时）

解除对旧 `type()` 枚举的依赖。以零参数槽验证现有映射在新旧点接口下的结果一致。
