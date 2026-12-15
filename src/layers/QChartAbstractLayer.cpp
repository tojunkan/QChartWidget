#include "QChartAbstractLayer.h"
#include <utility>
#include "QChartAbstractWidget.h"
#include "QChartAbstractSeries.h"

QChartAbstractLayer::QChartAbstractLayer(ChartDimension d, QChartAbstractWidget* parent)
    : QObject(parent), m_dimension(d)
{
}

bool QChartAbstractLayer::addSeries(QChartAbstractSeries* s)
{
    if (busy() || !s || s->thread() != thread() || !s->supportsDimension(dimension()))
        return false;
    if (m_connections.contains(s)) return true;
    m_series.append(s);
    Subscription sub;
    sub.changed = connect(s, &QChartAbstractSeries::invalidated, this, &QChartAbstractLayer::invalidated);
    sub.destroyed = connect(s, &QObject::destroyed, this, [this, s] {
        // Never dereference the destroyed sender. Its address is only a membership key.
        unregisterSeries(s);
        emit invalidated();
    });
    m_connections.insert(s, sub);
    emit invalidated();
    return true;
}

void QChartAbstractLayer::unregisterSeries(QChartAbstractSeries* s)
{
    const auto sub = m_connections.take(s);
    disconnect(sub.changed);
    disconnect(sub.destroyed);
    m_series.removeOne(s);
}

void QChartAbstractLayer::removeSeries(QChartAbstractSeries* s)
{
    if (busy() || !m_connections.contains(s)) return;
    unregisterSeries(s);
    emit invalidated();
}

void QChartAbstractLayer::clearSeries()
{
    if (busy() || m_series.isEmpty()) return;
    for (const auto& sub : std::as_const(m_connections)) {
        disconnect(sub.changed);
        disconnect(sub.destroyed);
    }
    m_connections.clear();
    m_series.clear();
    emit invalidated();
}

QChartScene QChartAbstractLayer::collect(const QRectF& area, const QColor& background) const
{
    QChartScene scene;
    scene.camera = sceneCamera();
    scene.projection = m_projection;
    scene.plotArea = area;
    scene.backgroundColor = background;

    // A producer may destroy another registered object while generating its result.
    QList<QPointer<QChartAbstractSeries>> sources;
    sources.reserve(m_series.size());
    for (auto* series : m_series) sources.append(series);
    scene.batches.reserve(sources.size());
    for (const auto& source : sources) {
        if (source && source->isVisible())
            scene.batches.append(source->snapshot());
    }
    scene.batches.removeIf([](const QChartSegment& batch) { return !batch.owner; });
    return scene;
}
