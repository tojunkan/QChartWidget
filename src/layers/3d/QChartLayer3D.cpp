#include "QChartLayer3D.h"
#include "../../series/QGridSeries.h"
#include "QChartWidget3D.h"
#include "QChartProjection3D.h"

QChartLayer3D::QChartLayer3D(QChartWidget3D* parent)
    : QChartAbstractLayer(ChartDimension::D3, parent)
{
    connect(&m_camera, &QChartAbstractCamera::viewChanged, parameters(), &QChartParameters::viewChanged);
    connect(&m_camera, &QChartAbstractCamera::viewChanged, this, &QChartAbstractLayer::invalidated);
}

void QChartLayer3D::setGridMode(GridMode mode) { m_grid->setMode(mode); }
QChartLayer3D::GridMode QChartLayer3D::gridMode() const { return m_grid->mode(); }
QChartLayer3D::GridMode QChartLayer3D::effectiveGridMode() const { return m_grid->effectiveMode(); }

void QChartLayer3D::setViewCube(const QCube& view)
{
    if (!view.isValid()) return;
    m_camera.setViewCube(view);
    if (m_camera.autoFit()) {
        const auto* widget = qobject_cast<const QChartWidget3D*>(parent());
        m_camera.fitToPlotArea(widget ? widget->plotArea() : QRectF());
    } else {
        m_camera.resetNearFar();
    }
}

QCube QChartLayer3D::dataBounds() const
{
    const auto* mapping = dynamic_cast<const QChartProjection3D*>(projection());
    return mapping ? mapping->computeDataBounds(viewCube()) : QCube();
}

bool QChartLayer3D::fitToNumericBounds(const QCube& bounds)
{
    const auto* mapping = dynamic_cast<const QChartProjection3D*>(projection());
    if (!mapping || !bounds.isValid()) return false;
    const auto view = mapping->computeViewCube(bounds.min, bounds.max);
    if (!view.isValid()) return false;
    setViewCube(view);
    return true;
}
