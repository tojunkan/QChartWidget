# QInterpolatedProjection

## 1. 类概述

Projection 模块 · [include/projection/QInterpolatedProjection.h](../../include/projection/QInterpolatedProjection.h) · main 声明对照目标设计。

继承 [QChartProjection](QChartProjection.md)。供维护者复核二维切换中的前向混合。历史入口，暂缓接入。可实例化，限旧过渡路径。不建议派生。

## 2. 基本使用

复核旧动画中点时，在同一作用域声明两个端点，最后创建过渡对象，让它最先析构。仅观察前向输出。

```cpp
QCartesianProjection a;
QPolarProjection b;
QInterpolatedProjection transition(&a, &b);
transition.setBlend(0.5);
const auto c = transition.toCartesian(90, 2); // 约 (45,2)
```

## 3. 公共接口 · 用户

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QInterpolatedProjection(QChartProjection* a, QChartProjection* b);
void setBlend(qreal alpha);
qreal blend() const;
CoordinateSystem type() const override;
QPointF toCartesian(qreal num0, qreal num1) const override;
QPointF fromCartesian(qreal x, qreal y) const override;
QString glslToCartesian() const override;
QString glslFromCartesian() const override;
QRectF computeDataBounds(const QRectF& viewRect) const override;
QRectF computeViewRect(const QRectF& dataBounds) const override;
```

构造时借用两个端点。`setBlend` 立即写入原值，`blend` 返回原值，CPU 求点时才限制到 [0,1]。`type` 借用 B 的类型，缺失时返回 Cartesian。

## 4. 扩展接口 · 开发者

无新增 protected 状态。不应继承此类实现通用可逆投影。两个 GLSL 入口依赖端点表达式和 u_blendAlpha，缺任一端时返回原输入。

## 5. 内部实现 · 库作者

`QChartProjection* m_a, m_b` 初始为空，由构造参数写入，非拥有。两个端点需活到最后一次使用。`qreal m_alpha` 初值 0。见[实现](../../src/projection/QInterpolatedProjection.cpp)。

## 6. 核心运行机制

CPU 分别调用 A、B 再逐分量线性混合，空端点按恒等处理。`fromCartesian` 同样混合两次反算，一般无法逆转正算。两种范围调用只询问 B，B 为空时返回输入。

## 7. 相关类与参考文档

- [QChartProjection](QChartProjection.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

过渡期间冻结旧网格还是暂时隐藏？用相反映射在中点坍缩的情形验证，并比较中断动画后的恢复行为。

## 9. 实现差异与待办事项（临时）

实例的公式依赖两个端点，不能单靠本类 typeid 识别。留到 Animation 分离临时过渡与正式投影，验收中途无逆及结束后恢复完整配置。
