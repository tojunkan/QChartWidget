#include "QChartWidget.h"
#include "QChartCamera.h"
#include "QCartesianProjection.h"
#include <QPainter>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include <cmath>

Q_LOGGING_CATEGORY(logWidget, "chart.widget")

QChartWidget::QChartWidget(QWidget* parent)
    : QChartAbstractWidget(ChartDimension::D2, parent)
{


}

QChartWidget::~QChartWidget() { detach(); }

bool QChartWidget::acceptsLayer(QChartAbstractLayer* candidate) const
{
    return dynamic_cast<QChartLayer*>(candidate) != nullptr;
}

QChartLayer* QChartWidget::layer2D() const
{
    return dynamic_cast<QChartLayer*>(layer());
}

void QChartWidget::setProjection(std::unique_ptr<QChartProjection> proj)
{
    replaceProjection(std::move(proj));
}

QRectF QChartWidget::dataBounds() const
{
    return layer2D() ? layer2D()->dataBounds() : QRectF();
}

QRectF QChartWidget::viewRect() const
{
    return layer2D() ? layer2D()->viewRect() : QRectF();
}

void QChartWidget::setViewRect(const QRectF& r)
{
    if (auto* l = dynamic_cast<QChartLayer*>(m_target.data())) l->setViewRect(r);
}

void QChartWidget::panViewCartesian(qreal dx, qreal dy)
{
    if (QChartLayer* l = layer2D())
        l->camera()->panViewCartesian(dx, dy);
    scheduleRepaint();
}

void QChartWidget::zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY)
{
    if (QChartLayer* l = layer2D())
        l->camera()->zoomViewCartesian(cx, cy, factorX, factorY);
    scheduleRepaint();
}

qreal QChartWidget::wheelZoomFactor(int angleDeltaY)
{
    if (angleDeltaY == 0) return 1.0;
    return qPow(1.15, -qreal(angleDeltaY) / 120.0);
}

void QChartWidget::onMousePress(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    m_panning = true;
    m_lastPixel = e->position();
}

void QChartWidget::onMouseMove(QMouseEvent* e)
{
    if (!m_panning) return;
    const QPointF pos = e->position();
    const QPointF delta = pos - m_lastPixel;
    m_lastPixel = pos;
    if (delta.isNull()) return;
    if (QChartLayer* l = layer2D())
        l->camera()->panByPixels(delta, plotArea());
}

void QChartWidget::onMouseRelease(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) m_panning = false;
}

void QChartWidget::onWheel(QWheelEvent* e)
{
    const qreal f = wheelZoomFactor(e->angleDelta().y());
    if (qFuzzyCompare(f, 1.0)) return;
    if (QChartLayer* l = layer2D())
        l->camera()->zoomAtPixel(e->position(), f, plotArea());
}

QPointF QChartWidget::cartesianToPixel(qreal cx, qreal cy) const
{
    if (QChartLayer* l = layer2D()) {
        if (l->camera()) {
            const QChartProjectedPoint pp =
                l->camera()->project(QVector3D(cx, cy, 0.0f), plotArea());
            return pp.screen;
        }
    }
    return QPointF(qQNaN(), qQNaN());
}

QPointF QChartWidget::pixelToCartesian(const QPointF& pixel) const
{
    if (QChartLayer* l = layer2D()) {
        if (l->camera()) {
            const Ray ray = l->camera()->unproject(pixel, plotArea());
            return QPointF(ray.origin.x(), ray.origin.y());
        }
    }
    return QPointF(qQNaN(), qQNaN());
}

void QChartWidget::resolveCamera(CameraConfiguration& camera, const QRectF& newPlotArea, bool fit)
{
    bool notify = false;
    if (fit) QChartCamera::computeFitToPlotArea(camera, notify, newPlotArea);
    camera.view = QChartCamera::computeViewMatrix(camera);
    camera.projection = QChartCamera::computeProjectionMatrix(camera, newPlotArea.width() / newPlotArea.height());
    camera.transformValid = true;
}
