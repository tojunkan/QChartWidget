#ifndef QCHARTWIDGET_H
#define QCHARTWIDGET_H
#include <QList>
#include <QRectF>
#include <memory>
#include "QChartAbstractWidget.h"
#include "QChartLayer.h"
#include "QChartProjection.h"

class QChartAxis;

class QChartWidget : public QChartAbstractWidget {
    Q_OBJECT
public:
    explicit QChartWidget(QWidget* parent = nullptr);
    ~QChartWidget() override;

    // Projection
    void setProjection(std::unique_ptr<QChartProjection> proj);

    // ===== 数据范围 / 视窗驱动链（轴 ↔ 相机，双向由信号/直接调用协调）=====
    /// 按需从层/轴临时组装（正常 QRectF：left/right=dim0 轴范围、top/bottom=dim1 轴范围；无层/轴→空）。
    QRectF dataBounds() const;
    QRectF viewRect() const;                    // 二维层相机 viewRect（无层返回空）
    void setViewRect(const QRectF& r);          // 相机侧操作：设窗口并反算轴
    void panViewCartesian(qreal dx, qreal dy);
    void zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY);

    // ===== 4f：鼠标交互（事件 → 相机像素级操作；开关见基类 setInteractionEnabled）=====
    /// 左键拖动 = panByPixels；滚轮 = zoomAtPixel（中心处数据坐标不变）。
    static qreal wheelZoomFactor(int angleDeltaY);                    // 纯计算（120/格 → 1.15 倍）

    // ===== 坐标转换（View Cartesian ↔ Pixel，转发层相机 + 本 widget plotArea）=====
    QPointF cartesianToPixel(qreal cx, qreal cy) const;
    QPointF pixelToCartesian(const QPointF& pixel) const;
    const QChartAbstractProjection* projection() const override final { return m_projection.get(); }

protected:
    void onMousePress(QMouseEvent* e) override;
    void onMouseMove(QMouseEvent* e) override;
    void onMouseRelease(QMouseEvent* e) override;
    void onWheel(QWheelEvent* e) override;
    void drawExternalContent(QPainter& painter) override;   // plotArea 外边框轴 drawAtEdge

private:
    void onPlotAreaChanged(const QRectF& newPlotArea) override final;
    Attachment prepareAttachment(QChartAbstractLayer*) override final;
    void endInteraction() override final { m_panning = false; }
    /// 轴范围变化 → 算 viewRect 交给 layer（m_cameraTriggered 期间忽略：那是本类写轴引起的）
    void onAxisRangeChanged(qreal min, qreal max);
    /// 接 layer 的 viewChanged：computeDataBounds(viewRect) → 写轴（m_cameraTriggered 防回环）
    void updateAxes(const QRectF& viewRect);
    /// 唯一二维层（单层：m_layer 即二维层；非二维层时返回 nullptr）。
    QChartLayer* layer2D() const;

    std::unique_ptr<QChartProjection> m_projection;  // 唯一投影（2D；容器持有，默认 Cartesian）
    // 4b：m_dataBounds 成员已删除（范围由各轴持有；dataBounds() 按需从层/轴组装）

    // ===== 驱动防回环（唯一守卫）=====
    //  true 表示本类正在写轴（由相机 viewChanged 引起）→ onAxisRangeChanged 忽略本次 rangeChanged。
    bool m_cameraTriggered = false;
    bool m_panning = false;                           // 4f：左键拖动中
    QPointF m_lastPixel;                              // 4f：上次鼠标位置（widget 坐标）
};

#endif // QCHARTWIDGET_H
