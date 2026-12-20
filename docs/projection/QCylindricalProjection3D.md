# QCylindricalProjection3D

## 1. 类概述

Projection 模块 · [include/projection/3d/QCylindricalProjection3D.h](../../include/projection/3d/QCylindricalProjection3D.h) · main 声明对照目标设计。

继承 [QChartProjection3D](QChartProjection3D.md)。绘制绕 Z 轴上升的螺旋线。可直接实例化，声明未封闭继承。新增公式建议从维度分支派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QCylindricalProjection3D mapping;
const auto c = mapping.toCartesian(2, 90, 5); // 约 (0, 2, 5)
const auto numeric = mapping.fromCartesian(c);
```

示例另需包含 `QCylindricalProjection3D.h`。

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QCylindricalProjection3D();
CoordinateSystem type() const override;
QVector3D toCartesian(qreal n0, qreal n1, qreal n2 = 0.0) const override;
QVector3D fromCartesian(const QVector3D& cart) const override;
QCube computeDataBounds(const QCube& w) const override;
QString glslToCartesian() const override;
QString glslFromCartesian() const override;
```

无参构造，`type()` 返回 Cylindrical。`toCartesian` 与 `fromCartesian` 同步按以下约定换算。输入 (r, θ°, z)，r ≥ 0。令 t = θπ/180，输出 (r cos t, r sin t, z)。反算以平面距离和 [0°,360°) 方位角恢复前两项，高度不变。

沿用基类 [0,10]³，角向仅 10°。完整圆柱应显式给出第二分量的整圈范围。 两个 GLSL 方法提供对应方向的 vec3 表达式，供后端拼装。

## 4. 扩展接口 · 开发者

无新增 protected 成员。新增变体时同步更新正反算、范围与正向 GLSL。改变角度起点也需移动接缝检查。

## 5. 内部实现 · 库作者

无私有运行状态。计算用局部变量，分支判断使用 Cartesian 坐标，不能先翻转屏幕 Y。

## 6. 核心运行机制

`computeDataBounds` 对 XY 矩形求最近轴距和最远角距。包轴或跨正 X 半轴时取整圈，其他情况比较四角方位。z 直接沿用。单点反算在轴上当前返回 (NaN,0,z)，不能把第二项解释成确定方向。

## 7. 相关类与参考文档

- [QChartProjection3D](QChartProjection3D.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

暂无独立待定项。

## 9. 实现差异与待办事项（临时）

解除对旧 `type()` 枚举的依赖。以零参数槽验证现有映射在新旧点接口下的结果一致。

轴线上需保留已知半径零，标记方位无定义。当前 NaN 落在半径槽，验收时对照单点与包轴盒。
