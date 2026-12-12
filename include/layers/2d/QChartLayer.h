// QChartLayer.h —— 二维图层（4a：迁入 layers/2d 并改继承 QChartAbstractLayer）
// 维度无关公共部分（QChartScene m_scene / plotArea·背景·通用投影注入 / 脏表 invalidateAxis·invalidateSeries /
// collectAxisPrimitives·collectSeriesPrimitives 接口）见 include/layers/QChartAbstractLayer.h。
// 本类只保留二维专属：axisX/axisY 绑定、二维相机值成员（scene.camera 指向它）、drawGrid、
// 网格样式（gridVisible/gridColor + Q_PROPERTY）；range 由轴持有（4b），需要时 numericBoundsFromAxes()
// 临时组装；Series 管理待 Series 阶段恢复。
#ifndef QCHARTLAYER_H
#define QCHARTLAYER_H
#include <QObject>
#include <QList>
#include <QPointer>
#include <QRectF>
#include <QPointF>
#include <QPainter>
#include <QColor>
#include <functional>
#include <optional>
#include "QChartAbstractLayer.h"   // 4a：抽象层（每层一个 QChartScene + 上下文注入 + 脏标记）
#include "QChartAxis.h" // DrawContext 在此定义
#include "QChartHitTester.h"   // 统一命中引擎（Phase 3 任务 0）：HitResult 定义提升于此

class QChartSeries;

class QChartLayer : public QChartAbstractLayer
{
    Q_OBJECT
    Q_PROPERTY(bool gridVisible READ isGridVisible WRITE setGridVisible NOTIFY gridChanged)
    Q_PROPERTY(QColor gridColor READ gridColor WRITE setGridColor NOTIFY gridChanged)
public:
    /// ★ 轴在构造时绑定（layer = 相机 + 两根轴 + 图元），**运行期不可更换**：
    ///   换轴会改变 Data→Numeric 映射、range 权威、相机窗口与外边距，且系列数据未必还能映射。
    explicit QChartLayer(QChartAxis* axisX, QChartAxis* axisY, QObject* parent = nullptr);
    // QChartLayer(QChartAbstractProjection* projection, QRectF plotArea, QObject* parent = nullptr);
    // ↑ 待 Widget 阶段恢复完整实现（当前仅旧声明保留，未编译引用）

    ~QChartLayer() override;

    // ===== 相机（批次 A：相机归 layer——值成员自持，scene.camera 指向它）=====
    QChartCamera* camera() { return &m_camera; }
    const QChartCamera* camera() const { return &m_camera; }
    /// 设相机窗口（widget 由 dataBounds → computeViewRect 算好后直接给；本类不做 projection 换算）。
    /// 内部置 m_rangeTriggered，使本次 viewChanged 不转发回 widget（防回环）。
    void setViewRect(const QRectF& viewRect);
    /// 按 plotArea 宽比适配相机窗口（resize 用；真·相机变化 → 转发 viewChanged）。
    void fitToPlotArea(const QRectF& plotArea);
    // 场景快照/上下文注入（setSceneProjection/setScenePlotArea/setSceneBackground/scene()）与
    // m_scene / 脏表（invalidateAxis / invalidateSeries）已上移到 QChartAbstractLayer。
    // 4b：删除 setNumericBounds(QRectF) —— 轴是范围的唯一持有者；需要范围时由本类按需组装
    // （numericBoundsFromAxes()，用完即弃），不再持有 m_dataBounds 成员。

    // ===== 轴绑定（构造时传入，只读；QPointer 兜底轴先销毁）=====
    QChartAxis* axisX() const { return m_axisX.data(); }
    QChartAxis* axisY() const { return m_axisY.data(); }
    /// 坐标帧是否完整：两根轴都还在。false 时整层空白（不收集、不渲染内容）。
    bool axesValid() const { return !m_axisX.isNull() && !m_axisY.isNull(); }
    virtual bool validateAxes() const;

    // ===== Series 管理（非持有，与 axes/layers 同约定）=====
    void addSeries(QChartSeries* s);
    void removeSeries(QChartSeries* s);
    QList<QChartSeries*> seriesList() const { return m_series; }
    void clearSeries();

    // ===== 绘制（由 QChartWidget 调用）=====

    /// 画网格：用 axisX/axisY 的 tickValues 作为 offset，画数据主脊（轴脊 + 刻度点）；
    /// 批次2（A）起每条网格脊只出 1 个标签，且以自由标签提交（全 NaN 锚点 / refId=-1 /
    /// sourceId=本脊组号 → 由 renderer 的"同组组尾最后可见图元"机制定位），
    /// 文字取固定坐标所属值轴对该刻度的文字（水平脊 y=t → y 轴；垂直脊 x=t → x 轴）。
    /// ★ 后端差异（既定契约）：GL（纯 GPU 后端）不渲染自由标签 → 本网格脊标签在 GL 后端
    ///   不显示（已知缺陷、接受差异）；tier1/tier2 两类标签不受影响。混合后端预研旁路见
    ///   QChartRenderer::hybridResolveFreeLabelAnchor（当前不启用）。
    void drawGrid(QChartScene& scene);
    void collectAxisPrimitives() override;    // 只重建轴段（脏表 axis 行驱动）
    void collectSeriesPrimitives() override;  // 只重建脏系列段 + 按系列顺序归并
    /// 4b：临时组装本层 numeric 范围（legacy 取向：left/right=dim0、bottom/top=dim1）——
    /// 直接读 axisX/axisY 的真实范围，用完即弃（无长期持有成员）。
    QRectF numericBoundsFromAxes() const;
    /// 4a：边框轴外边距占用（axisX/axisY 的 sizeHint；算术与迁移前 calculatePlotArea 内联逻辑一致）
    void borderAxisSizeHint(const QFont& font, qreal& left, qreal& top,
                            qreal& right, qreal& bottom) const override;
    // void drawAllSeries(QChartScene& scene);   // 待 Series 阶段恢复

    // ===== 命中检测（Phase 3 任务 0：定义提升到 QChartHitTester）=====
    using HitResult = QChartHitTester::HitResult;
    // HitResult hitTest(const QPointF& pixel, const DrawContext& ctx) const;
    // ↑ S0：拾取整体后置。旧实现依赖已删除的 makeToPixel/旧 DrawContext 字段，
    //   待拾取（hitTest）随后续阶段恢复时与 QChartHitTester 一起重新接入。

    // ===== 交互 =====
    // 批次 A：默认空实现（.cpp 已有空体）；4a 起为抽象层接口的实现（override）
    void recomputeDataBounds() override;

signals:
    // seriesAdded(QChartSeries*)/seriesRemoved(QChartSeries*) 待 Series 阶段恢复
    void gridChanged();
    /// 相机窗口变化（仅当不是被 setViewRect 触发时发出；widget 据此反算轴范围）。
    void viewChanged(const QRectF& viewRect);

public:
    // ===== Grid 样式 =====
    bool isGridVisible() const { return m_gridVisible; }
    void setGridVisible(bool v);
    QColor gridColor() const { return m_gridColorOverride.value_or(m_themeGridColor); }
    void setGridColor(const QColor& c);
    /// 主题注入默认网格色（内部，Widget 推送）：仅当无显式覆盖时才真正变化
    void setThemeGridColor(const QColor& c) {
        m_themeGridColor = c;
        if (!m_gridColorOverride) emit gridChanged();
    }
    /// 清除显式覆盖，回到主题默认网格色
    void clearGridColor() {
        if (!m_gridColorOverride) return;
        m_gridColorOverride.reset();
        emit gridChanged();
    }
    std::optional<QColor> gridColorOverride() const { return m_gridColorOverride; }

protected:

    // hookSeriesDirty/unhookSeriesDirty 待 Series 阶段随 QChartSeries.cpp 恢复

    /// 网格脊标签策略（批次2 A）：图层决定哪些脊使用"单标签"模式。
    /// 当前策略 = 全部网格脊使用 LabelMode::Single（每脊 1 个自由标签；GL 后端不渲染自由标签，
    /// 该差异为既定契约）；
    /// 子类可覆写以让部分/全部脊不出标签（None）或按刻度出标签（Tickwise）。
    virtual QChartAxis::LabelMode gridSpineLabelMode() const { return QChartAxis::LabelMode::Single; }

    QPointer<QChartAxis> m_axisX;   // 非持有（构造时绑定；轴先死则置空并降级）
    QPointer<QChartAxis> m_axisY;

    // 4b：m_dataBounds 已删除（范围由 axisX/axisY 持有，需要时 numericBoundsFromAxes() 临时组装）
    QChartCamera m_camera;  // ★ 相机值成员（批次 A：相机归 layer；m_scene.camera=&m_camera 于构造注入）
    bool m_rangeTriggered = false;  // setViewRect 期间为 true → 不转发 viewChanged（防回环）
    // m_scene / 脏表（m_axisDirty + m_dirtySeries）已上移 QChartAbstractLayer。
    QList<QChartSeries*> m_series;   // 非持有（用户管理生命周期）；数据变化 → invalidateSeries(s)
    bool m_gridVisible = true;
    std::optional<QColor> m_gridColorOverride;           // 用户显式设过（setGridColor）
    QColor m_themeGridColor = QColor(220, 220, 220);     // 主题注入默认（setThemeGridColor）
};

#endif // QCHARTLAYER_H
