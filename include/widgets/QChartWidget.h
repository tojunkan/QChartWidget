#ifndef QCHARTWIDGET_H
#define QCHARTWIDGET_H
#include <QList>
#include <QRectF>
#include <memory>
#include "QChartAbstractWidget.h"
#include "QChartLayer.h"
#include "QChartProjection.h"

class QChartWidget : public QChartAbstractWidget {
    Q_OBJECT
public:
    explicit QChartWidget(QWidget* parent = nullptr);
    ~QChartWidget() override;

    void setProjection(std::unique_ptr<QChartProjection> proj);

    QRectF dataBounds() const;
    QRectF viewRect() const;
    void setViewRect(const QRectF& r);
    void panViewCartesian(qreal dx, qreal dy);
    void zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY);

    static qreal wheelZoomFactor(int angleDeltaY);

    QPointF cartesianToPixel(qreal cx, qreal cy) const;
    QPointF pixelToCartesian(const QPointF& pixel) const;
    const QChartAbstractProjection* projection() const override final { return m_projection.get(); }

protected:
    void onMousePress(QMouseEvent* e) override;
    void onMouseMove(QMouseEvent* e) override;
    void onMouseRelease(QMouseEvent* e) override;
    void onWheel(QWheelEvent* e) override;

private:
    void onPlotAreaChanged(const QRectF& newPlotArea) override final;
    bool acceptsLayer(QChartAbstractLayer*) const override final;
    void endInteraction() override final { m_panning = false; }

    QChartLayer* layer2D() const;

    std::unique_ptr<QChartProjection> m_projection;

    bool m_panning = false;
    QPointF m_lastPixel;
};

#endif
