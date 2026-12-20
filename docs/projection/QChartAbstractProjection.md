# QChartAbstractProjection

## 1. 类概述

Projection 模块 · [include/projection/QChartAbstractProjection.h](../../include/projection/QChartAbstractProjection.h) · main 声明对照目标设计。

无基类。给 Renderer 提供统一向量映射和 shader 入口。抽象类。开发者从具体维度分支派生。

## 2. 基本使用

在已链接本库的函数体内使用。栈对象离开作用域自动释放，返回值可以独立保存。

```cpp
QPolarProjection mapping;
const QChartAbstractProjection& p = mapping;
const auto c = p.toCartesian(QVector3D(90, 2, 7)); // 约 (0,2,0)
const auto label = p.dimensionName(0); // θ
```

示例另需包含 `QPolarProjection.h`。

## 3. 公共接口 · 用户

`enum class CoordinateSystem` 现含 Cartesian、Polar、Functional、Cartesian3D、Spherical、Cylindrical、Functional3D。

以下为 main 的 public 声明，带参设计见[实参数传递](projection_parameters_contract.md)。

```cpp
explicit QChartAbstractProjection(const QStringList& dimNames);
virtual ~QChartAbstractProjection() = default;
virtual CoordinateSystem type() const = 0;
virtual QVector3D toCartesian(const QVector3D& num) const = 0;
virtual QString glslToCartesian() const = 0;
virtual QVector3D fromCartesian(const QVector3D& cart) const = 0;
virtual QString glslFromCartesian() const = 0;
virtual int dimension() const = 0;
QString dimensionName(int dim) const;
virtual bool isIdentityMapping() const;
virtual int samplingSegmentsHint() const;
void createPath(std::function<QVector3D(qreal t)> dataCurve, int segments, QVector<QChartPrimitive>& out) const;
```

构造时复制维名，虚析构支持经基类释放。`dimension()` 查询分量数，`dimensionName(dim)` 从零编号，越界返回空串。`type()` 仅用于旧分类。

`toCartesian` 把 Numeric 顶点映入 Cartesian，`fromCartesian` 在可逆分支恢复坐标。两者同步返回值，不保留输入。两个 GLSL 方法分别返回以 num 和 cart 为输入的表达式，由后端组装。正向必需，反向目标可选。

## 4. 扩展接口 · 开发者

`protected QStringList m_dimNames` 来自构造参数，顺序与 Numeric 分量一致，发布后保持不变。

通过[二维](QChartProjection.md)或[三维](QChartProjection3D.md)分支实现点变换。`isIdentityMapping()` 默认 false，只有全域恒等才能承诺跳过映射。`samplingSegmentsHint()` 默认 32，供后端参考，不保证像素误差。

## 5. 内部实现 · 库作者

无私有配置。历史 `createPath` 按分段求值并向 out 追加路径，空函数不操作。新代码由 Series 声明几何，Renderer 处理绘制细分。

## 6. 核心运行机制

后端在批次开始取得具体类型和实参，选择 CPU 点映射或组装正向 shader。无效点须断开路径。维名不参与公式选择。

## 7. 相关类与参考文档

- [空间映射](projection_contract.md)给出分量顺序、失败语义和跨类判例。
- [参数与身份](projection_parameters_contract.md)说明同族判定和 CPU、GLSL 的分工。
- [测试体系](../testing/test_architecture.md)说明 S3 范围。本文示例不代表验收结果。

## 8. 待讨论的问题

保留采样建议还是让后端决定初始密度？用急弯路径比较漏采与额外顶点。

## 9. 实现差异与待办事项（临时）

当前 `type()` 和反向 GLSL 都是纯虚要求。解除枚举依赖、放宽逆向 shader 并清理 `createPath`。接入参数视图后以仅提供正向 GLSL 的 Wave 验证可实例化与双向 CPU。QChartGL 现用类型名哈希与维度组合，应验证碰撞时仍比较完整类型。
