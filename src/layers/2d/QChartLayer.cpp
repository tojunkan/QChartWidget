#include "QChartLayer.h"
#include "QChartWidget.h"
#include "QChartProjection.h"

QChartLayer::QChartLayer(QChartWidget* parent)
    : QChartAbstractLayer(ChartDimension::D2, parent)
{
    connect(&m_camera, &QChartAbstractCamera::viewChanged, parameters(), &QChartParameters::viewChanged);
    connect(&m_camera, &QChartAbstractCamera::viewChanged, this, &QChartAbstractLayer::invalidated);
}

void QChartLayer::setViewRect(const QRectF& view)
{
    if (!view.isValid()) return;
    m_camera.setViewRect(view);
}

QRectF QChartLayer::dataBounds() const
{
    const auto* mapping = dynamic_cast<const QChartProjection*>(projection());
    return mapping ? mapping->computeDataBounds(viewRect()) : QRectF();
}

bool QChartLayer::fitToNumericBounds(const QRectF& bounds)
{
    const auto* mapping = dynamic_cast<const QChartProjection*>(projection());
    if (!mapping || !bounds.isValid()) return false;
    const auto view = mapping->computeViewRect(bounds);
    if (!view.isValid() || !qIsFinite(view.left()) || !qIsFinite(view.top()) ||
        !qIsFinite(view.width()) || !qIsFinite(view.height())) return false;
    setViewRect(view);
    return true;
}
