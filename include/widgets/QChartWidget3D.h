#ifndef QCHARTWIDGET3D_H
#define QCHARTWIDGET3D_H

#include "QChartAbstractWidget.h"
#include "QChartProjection3D.h"
#include "QChartLayer3D.h"
#include "QCube.h"
#include <optional>

class QChartProjection3D;
class QChartCamera3D;
class QPointF;

class QChartWidget3D : public QChartAbstractWidget {
    Q_OBJECT
public:
    explicit QChartWidget3D(QWidget* parent = nullptr);
    ~QChartWidget3D() override;
    QChartLayer3D* layer3D() const { return dynamic_cast<QChartLayer3D*>(layer()); }

    QCube dataBounds3D() const;

    void setProjection3D(std::unique_ptr<QChartProjection3D> proj);
    const QChartProjection3D* projection3D() const { return m_projection3D.get(); }

    QChartCamera3D* camera3D() { return layer3D() ? layer3D()->camera3D() : nullptr; }
    const QChartCamera3D* camera3D() const { return layer3D() ? layer3D()->camera3D() : nullptr; }

    static qreal orbitYawDelta(qreal dxPixels)   { return -dxPixels * 0.5; }

    static qreal orbitPitchDelta(qreal dyPixels) { return -dyPixels * 0.5; }
    static qreal wheelDollyFactor(int angleDeltaY);
    QPointF worldToPixel(const QVector3D& w) const;
    QCube viewCube() const;
    void setViewCube(const QCube& box);

    const QChartAbstractProjection* projection() const override final { return m_projection3D.get(); }

protected:

    void onMousePress(QMouseEvent* e) override;
    void onMouseMove(QMouseEvent* e) override;
    void onMouseRelease(QMouseEvent* e) override;
    void onWheel(QWheelEvent* e) override;

private:
    friend struct qchart_test::WidgetAccess;
    void onPlotAreaChanged(const QRectF& newPlotArea) override final;
    bool acceptsLayer(QChartAbstractLayer*) const override final;
    void endInteraction() override final { m_drag3D = Drag3D::None; }
    std::unique_ptr<QChartProjection3D> m_projection3D;

    int  m_plotAreaFitCount = 0;
    int  m_plotAreaFitChangeCount = 0;

    enum class Drag3D { None, Orbit, Pan };
    Drag3D m_drag3D = Drag3D::None;
    QPointF m_lastPixel;
    int  m_interactionFitCount = 0;

};

#endif
