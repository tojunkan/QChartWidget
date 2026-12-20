# QSphericalProjection3D

## 1. 类概述

Projection 模块 · [include/projection/3d/QSphericalProjection3D.h](../../include/projection/3d/QSphericalProjection3D.h) · main 声明对照目标设计。

继承 [QChartProjection3D](QChartProjection3D.md)。在球面上定位经纬线的交点。可直接实例化，声明未封闭继承。新增公式建议从维度分支派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QSphericalProjection3D mapping;
const auto c = mapping.toCartesian(90, 30, 2); // 约 (0, √3, 1)
const auto numeric = mapping.fromCartesian(c);
```

示例另需包含 `QSphericalProjection3D.h`。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QSphericalProjection3D();
CoordinateSystem type() const override;
QVector3D toCartesian(qreal n0, qreal n1, qreal n2 = 0.0) const override;
QVector3D fromCartesian(const QVector3D& cart) const override;
QCube computeDataBounds(const QCube& w) const override;
std::pair<QVector3D, QVector3D> defaultDataBounds() const override;
QString glslToCartesian() const override;
QString glslFromCartesian() const override;
```

无参构造，`type()` 返回 Spherical。`toCartesian` 与 `fromCartesian` 同步按以下约定换算。输入 (θ°, φ°, r)，φ 为仰角，r ≥ 0。令 t、f 为两角的弧度值，ρ = r cos f，输出 (ρ cos t, ρ sin t, r sin f)。反算用 atan2(y,x)、asin(z/r) 和三维距离，角度转回度。原点返回 (NaN,NaN,0)，两极的方位不唯一。

默认域为 [0°,360°] × [−90°,90°] × [0,10]。 两个 GLSL 方法提供对应方向的 vec3 表达式，供后端拼装。

## 4. 扩展接口 · 开发者

无新增 protected 成员。新增变体时同步更新正反算、范围与正向 GLSL。若改用余纬，默认角域与两极值也需同步变化。

## 5. 内部实现 · 库作者

无私有运行状态。计算用局部变量，分支判断使用 Cartesian 坐标，不能先翻转屏幕 Y。

## 6. 核心运行机制

`computeDataBounds` 以盒到原点的最近与最远距离求半径。方位取 XY 足迹，含轴或跨接缝时覆盖整圈。仰角可写为 atan2(z,ρ)，固定 z > 0 时随 ρ 递减，z < 0 时递增。上下界分别在两个 z 端面选择合适的径向极值。

## 7. 相关类与参考文档

- [QChartProjection3D](QChartProjection3D.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

暂无独立待定项。

## 9. 实现差异与待办事项（临时）

解除对旧 `type()` 枚举的依赖。以零参数槽验证现有映射在新旧点接口下的结果一致。

当前仰角上下界都使用最近水平距离。对 x ∈ [1,2]、y ∈ [0,1]、z ∈ [1,2]，下界算成 45°，但点 (2,1,1) 的仰角约 24.09°。应覆盖该点并复核负半空间的对称情形，避免网格漏线。
