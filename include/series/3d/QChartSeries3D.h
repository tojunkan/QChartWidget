// ★ Phase 3 双存储（design_phase3.md §9，A3 内存预算的必要条件；t51）：
//   数值型路径（append(qreal×3) 便捷重载）→ m_numericCache（float3 权威存储，12B/点，QVector<QVector3D>）；
//   QVariant 路径（append(QVariant×3)/append(QDataPoint3D)/setPoints/insert/replace）→ m_points
//   （QDataPoint3D 列表权威，Phase 2 边界不变）；首个 QVariant 路径 append 使 numericCacheActive()==false
//   回退（此前 float3 一次性物化为 QDataPoint3D）。points()/at()/count() API 语义与 Phase 2 完全一致：
//   numeric-only 时 QVariant 按需物化（points() 物化视图 / at() 单点物化），GL 渲染路径直读
//   numericCache（免 QVariant 解包）。append 增量维护；clear 失效复位；replace/insert 失效回退；
//   remove 增量维护（保持数值型）。
#ifndef QCHARTSERIES3D_H
#define QCHARTSERIES3D_H

#include "QChartAbstractSeries.h"
#include "QDataPoint3D.h"
#include "QChartCamera3D.h"   // QChartProjectedPoint（ProjectFn3D 返回类型）
#include "QChartRenderer.h"   // QChartPrimitive（§7.3）
#include <QVector>
#include <QVector3D>
#include <functional>

struct DrawContext3D;   // t11 QChartLayer3D 定义；此处仅指针参数（前向声明足够）

/// 3D 全链投影闭包：Data(QDataPoint3D) → {screen, depth}（Layer3D 组装，系列零耦合）
using ProjectFn3D = std::function<QChartProjectedPoint(const QDataPoint3D&)>;

class QChartSeries3D : public QChartAbstractSeries {
    Q_OBJECT
public:
    explicit QChartSeries3D(const QString& name = {}, QObject* parent = nullptr);

    // ===== 数据（Data 空间：QVariant 三元组）=====
    int count() const override;
    const QVector<QDataPoint3D>& points() const;
    QDataPoint3D at(int i) const;
    void append(const QDataPoint3D& pt);
    void append(qreal x, qreal y, qreal z);            // 便捷（QValueAxis 场景）
    void append(QVariant x, QVariant y, QVariant z);
    void insert(int index, const QDataPoint3D& pt);
    void remove(int index);
    void replace(int index, const QDataPoint3D& pt);
    void clear();
    void setPoints(const QVector<QDataPoint3D>& pts);

    // ===== Phase 3：数值预转换缓存（design_phase3.md §9；A3 内存预算前提）=====
    /// Numeric 三元组（float3，12B/点；仅全部数值型 append 时权威有效）
    const QVector<QVector3D>& numericCache() const { return m_numericCache; }
    /// 全部数值型 append → true（QVariant 路径/混合 → false；clear 后复位 true）
    bool numericCacheActive() const { return m_numericCacheActive; }

    // ===== Phase 3：World 缓存（VBO 源；Layer3D 渲染时填充——series 零耦合：本类不持 Axis/Projection）=====
    /// 数值型：worldCache = toWorld(numericCache)；曲面：toWorld(toNumeric(grid))；混合系列：空
    const QVector<QVector3D>& worldCache() const { return m_worldCache; }
    QVector<QVector3D>& worldCache() { return m_worldCache; }   // Layer3D 填充入口（内部）

    // ===== 图元收集（Renderer 3D 主路径：只产 Numeric 图元，不排序不绘制）=====
    /// 与 2D 同构：ax/ay/az ->toNumeric 得到 Numeric 三元组 → QChartPrimitive（numA 等）。
    /// 投影（Numeric→World）与相机（World→screen）由 renderer 统一完成。
    void collectPrimitives(QChartSegment& seg,
                           const QChartAxis* ax, const QChartAxis* ay,
                           const QChartAxis* az = nullptr) const override = 0;

signals:
    // dataChanged 统一用基类 QChartAbstractSeries::dataChanged（重复声明会遮蔽基类信号）

protected:
    /// QVariant 路径批量赋值（setPoints/setGrid 共用）：m_points 权威、numericCache 失效（不发信号）
    void setPointsInternal(const QVector<QDataPoint3D>& pts);

    /// numeric-only → m_points 权威回退：float3 一次性物化为 QDataPoint3D 列表（§9 按需物化语义）
    void materializeToQVariant();

    QVector<QDataPoint3D> m_points;       // QVariant 权威存储（QVariant/混合路径；numeric-only 保持空）
    QVector<QVector3D> m_numericCache;    // float3 权威存储（数值型路径；12B/点）
    bool m_numericCacheActive = true;     // 全部数值型 append → true；QVariant 路径回退 → false；clear 复位
    QVector<QVector3D> m_worldCache;      // World 层缓存（Layer3D 渲染时填充；VBO 源；数据变化本类自清）
    mutable QVector<QDataPoint3D> m_pointsView;  // numeric-only 按需物化视图（points() 时构建）
    mutable bool m_pointsViewValid = false;      // 物化视图是否与 m_numericCache 同步
};

#endif // QCHARTSERIES3D_H
