# QPolarProjection

## 1. 类概述

Projection 模块 · [include/projection/2d/QPolarProjection.h](../../include/projection/2d/QPolarProjection.h) · main 声明对照目标设计。

继承 [QChartProjection](QChartProjection.md)。把等半径线绘成圆弧。可直接实例化，声明未封闭继承。新增公式建议从维度分支派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QPolarProjection mapping;
const auto c = mapping.toCartesian(90, 2); // 约 (0, 2)
const auto numeric = mapping.fromCartesian(c.x(), c.y());
```

示例另需包含 `QPolarProjection.h`。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QPolarProjection();
CoordinateSystem type() const override;
QPointF toCartesian(qreal num0, qreal num1) const override;
QPointF fromCartesian(qreal x, qreal y) const override;
QString glslToCartesian() const override;
QString glslFromCartesian() const override;
QRectF computeDataBounds(const QRectF& viewRect) const override;
QRectF computeViewRect(const QRectF& dataBounds) const override;
QRectF defaultDataBounds() const override;
```

无参构造，`type()` 返回 Polar。`toCartesian` 与 `fromCartesian` 同步按以下约定换算。输入 (θ°, r)，r ≥ 0。令 t = θπ/180，输出 (r cos t, r sin t)。反算取 atan2(y,x) 的 [0°,360°) 代表及到原点距离。原点附近按 qFuzzyIsNull 判定，返回 (NaN,0)。

默认域为 [0°,360°] × [0,10]。 两个 GLSL 方法提供对应方向的 vec3 表达式，供后端拼装。

## 4. 扩展接口 · 开发者

无新增 protected 成员。新增变体时同步更新正反算、范围与正向 GLSL。改变角度起点也需移动接缝检查。

## 5. 内部实现 · 库作者

无私有运行状态。计算用局部变量，分支判断使用 Cartesian 坐标，不能先翻转屏幕 Y。

## 6. 核心运行机制

`computeViewRect` 采样内外弧，角向分 32 段。`computeDataBounds` 使用 33×33 个位置，单独检查矩形包含原点以保留 r = 0。接缝或角跨度过大时扩到整圈，右端取小于 360 的相邻值。采样半径下界仍可能偏高。

## 7. 相关类与参考文档

- [QChartProjection](QChartProjection.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

暂无独立待定项。

## 9. 实现差异与待办事项（临时）

解除对旧 `type()` 枚举的依赖。以零参数槽验证现有映射在新旧点接口下的结果一致。
