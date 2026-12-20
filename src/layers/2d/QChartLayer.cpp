#include "QChartLayer.h"
#include "QChartWidget.h"
#include "QChartProjection.h"

QChartLayer::QChartLayer(QChartWidget* parent)
    : QChartAbstractLayer(ChartDimension::D2, parent)
{
    m_camera.m_admit = [this] { return requestChange(); };
    m_camera.m_config.pending = m_camera.configuration();
}

void QChartLayer::setViewRect(const QRectF& view)
{
    if (!view.isValid()) return;
    m_camera.setViewRect(view);
}

QRectF QChartLayer::dataBounds() const
{
    return numericRect();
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
