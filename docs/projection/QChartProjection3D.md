# QChartProjection3D

## 1. 类概述

Projection 模块 · [include/projection/3d/QChartProjection3D.h](../../include/projection/3d/QChartProjection3D.h) · main 声明对照目标设计。

继承 [QChartAbstractProjection](QChartAbstractProjection.md)。提供三维点变换和盒范围换算。抽象类。开放给开发者直接派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QCartesianProjection3D mapping;
const QChartProjection3D& p = mapping;
const auto b = p.defaultDataBounds();
const auto v = p.computeViewCube(b.first, b.second);
const auto observed = p.computeDataBounds(v); // 观察结果，避免循环拟合
```

示例另需包含 `QCartesianProjection3D.h`。

## 3. 公共接口 · 用户

`static constexpr int kSampleResolution = 17` 是默认每轴点数，包含两端与盒心。

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
QChartProjection3D(QString name0 = "x", QString name1 = "y", QString name2 = "z");
virtual ~QChartProjection3D() = default;
virtual QVector3D toCartesian(qreal n0, qreal n1, qreal n2 = 0.0) const = 0;
virtual QVector3D fromCartesian(const QVector3D& w) const = 0;
virtual QCube computeViewCube(const QVector3D& dataMin, const QVector3D& dataMax) const;
virtual std::pair<QVector3D, QVector3D> defaultDataBounds() const;
virtual QCube computeDataBounds(const QCube& worldBox) const;
QVector3D toCartesian(const QVector3D& num) const final;
int dimension() const final;
void createSurface(std::function<QVector3D(qreal u, qreal v)> dataSurface, int uSeg, int vSeg, QChartPrimitive& out) const;
```

构造参数按 Numeric 顺序命名。虚析构不接管调用者。`dimension()` 固定为 3。正算 n2 缺省为零，反算接收 Cartesian 向量。`defaultDataBounds()` 默认返回 (0,0,0) 与 (10,10,10)。默认域仅在首次缺少目标时参与取景。

## 4. 扩展接口 · 开发者

没有新增 protected 状态。通过 public 虚函数扩展。实现标量正算与向量反算，向量正算 final 桥接三个分量。可覆写 `computeViewCube` 和 `computeDataBounds`，例如柱坐标用到轴线的距离计算半径下界。 具体类同名重载可能隐藏向量入口，统一调用可经基类引用。

## 5. 内部实现 · 库作者

无新增私有成员。默认范围按 17³ 个点估计，反算对恒等映射直接返回。旧 `createSurface` 按 uSeg、vSeg 生成 Numeric 三角网格，空函数或分段不足 1 时退出。

## 6. 核心运行机制

显式 Numeric 目标经 `computeViewCube` 求 Cartesian 盒，Camera 按原策略适配。Layer 用最终视野调用 `computeDataBounds`。反算失败时跳过依赖它的网格，禁止用反算结果循环取景。

## 7. 相关类与参考文档

- [QChartAbstractProjection](QChartAbstractProjection.md) 说明继承的公共契约。
- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

范围失败使用独立状态还是可空返回值？测试需区分缺少输入、全无效和合法退化范围。

## 9. 实现差异与待办事项（临时）

将固定维度查询与 ChartDimension 对齐，点、默认域及范围操作贯通同一实参视图。用非零参数与零槽内置类对照。移出 `createSurface`，修正全无效时退回输入盒的逻辑，以无有效点的视野验证失败标记。
