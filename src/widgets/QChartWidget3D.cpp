#include "QChartWidget3D.h"
#include "QCartesianProjection3D.h"
#include "QChartCamera3D.h"
#include "QChartProjection3D.h"
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>


QChartWidget3D::QChartWidget3D(QWidget* parent)
    : QChartAbstractWidget(ChartDimension::D3, parent)
{
}

QChartWidget3D::~QChartWidget3D() { detach(); }

bool QChartWidget3D::acceptsLayer(QChartAbstractLayer* candidate) const
{
    return dynamic_cast<QChartLayer3D*>(candidate) != nullptr;
}

void QChartWidget3D::setProjection3D(std::unique_ptr<QChartProjection3D> proj)
{
    replaceProjection(std::move(proj));
}

QCube QChartWidget3D::dataBounds3D() const
{
    return layer3D() ? layer3D()->dataBounds() : QCube();
}

void QChartWidget3D::resolveCamera(CameraConfiguration& camera, const QRectF& newPlotArea, bool fit)
{
    bool notify = false;
    if (fit && camera.autoFit) {
        ++m_plotAreaFitCount;
        if (QChartCamera3D::computeFitCameraConfig(camera, notify, newPlotArea, FitConstraint::FixedFov))
            ++m_plotAreaFitChangeCount;
    }
    camera.view = QChartCamera3D::computeViewMatrix(camera);
    camera.projection = QChartCamera3D::computeProjectionMatrix(camera, newPlotArea.width() / newPlotArea.height());
    camera.transformValid = true;
}

qreal QChartWidget3D::wheelDollyFactor(int angleDeltaY)
{
    if (angleDeltaY == 0) return 1.0;
    return qPow(1.10, -qreal(angleDeltaY) / 120.0);
}

void QChartWidget3D::onMousePress(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton)                       m_drag3D = Drag3D::Orbit;
    else if (e->button() == Qt::MiddleButton || e->button() == Qt::RightButton) m_drag3D = Drag3D::Pan;
    else return;
    m_lastPixel = e->position();
}

void QChartWidget3D::onMouseMove(QMouseEvent* e)
{
    QChartCamera3D* cam = camera3D();
    if (!cam || m_drag3D == Drag3D::None) return;
    const QPointF pos = e->position();
    const QPointF d = pos - m_lastPixel;
    m_lastPixel = pos;
    if (qFuzzyIsNull(d.x()) && qFuzzyIsNull(d.y())) return;

    if (m_drag3D == Drag3D::Orbit) {
        cam->orbit(orbitYawDelta(d.x()), orbitPitchDelta(d.y()));
        scheduleRepaint();
        return;
    }

    const QRectF pa = plotArea();
    if (pa.width() <= 0.0 || pa.height() <= 0.0) return;
    const QVector3D size = cam->viewCubeSize();
    const qreal kx = size.x() / pa.width();
    const qreal ky = size.y() / pa.height();
    if (qFuzzyIsNull(kx) && qFuzzyIsNull(ky)) return;
    cam->panViewCube(-d.x() * kx, d.y() * ky);
    scheduleRepaint();
}

void QChartWidget3D::onMouseRelease(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton || e->button() == Qt::RightButton)
        m_drag3D = Drag3D::None;
}

void QChartWidget3D::onWheel(QWheelEvent* e)
{
    QChartCamera3D* cam = camera3D();
    if (!cam) return;
    const qreal f = wheelDollyFactor(e->angleDelta().y());
    if (qFuzzyCompare(f, 1.0)) return;
    const QCube before = cam->viewCube();

    cam->dolly(f);
    if (cam->viewCube().min == before.min && cam->viewCube().max == before.max) return;

    if (cam->autoFit()) {
        ++m_interactionFitCount;
        cam->fitCameraConfig(plotArea(), FitConstraint::FixedFov);
    }
    scheduleRepaint();
}

QPointF QChartWidget3D::worldToPixel(const QVector3D& w) const
{
    const QChartCamera3D* cam = layer3D() ? layer3D()->camera3D() : nullptr;
    if (!cam) return QPointF(qQNaN(), qQNaN());
    return cam->project(w, plotArea()).screen;
}

QCube QChartWidget3D::viewCube() const
{
    const QChartCamera3D* cam = layer3D() ? layer3D()->camera3D() : nullptr;
    return cam ? cam->viewCube() : QCube();
}

void QChartWidget3D::setViewCube(const QCube& box)
{
    if (auto* l = dynamic_cast<QChartLayer3D*>(m_target.data())) l->setViewCube(box);
}
