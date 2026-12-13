// QChartAbstractLayer.cpp —— 图层抽象基类实现（4a：维度无关公共部分）
#include "QChartAbstractLayer.h"
#include "QChartAbstractSeries.h"
#include "QChartAxis.h"
#include <QPointer>
#include <QScopedValueRollback>
#include <utility>

QChartAbstractLayer::QChartAbstractLayer(ChartDimension dimension, QObject* parent)
    : QObject(parent), m_dimension(dimension)
{
}

QChartAbstractLayer::~QChartAbstractLayer()
{
    for (const auto& handles : std::as_const(m_connections))
        for (const auto& handle : handles) disconnect(handle);
}

void QChartAbstractLayer::watchAxes()
{
    for (auto* axis : boundAxes()) {
        if (!axis) continue;
        connect(axis, &QChartAxis::rangeChanged, this, &QChartAbstractLayer::invalidateAxis);
        connect(axis, &QChartAxis::visibleChanged, this, &QChartAbstractLayer::invalidateAxis);
        connect(axis, &QChartAxis::styleChanged, this, &QChartAbstractLayer::invalidateAxis);
        connect(axis, &QChartAxis::tickCountChanged, this, &QChartAbstractLayer::invalidateAxis);
        connect(axis, &QChartAxis::subTickCountChanged, this, &QChartAbstractLayer::invalidateAxis);
        connect(axis, &QChartAxis::alignmentChanged, this, &QChartAbstractLayer::invalidateAxis);
        connect(axis, &QObject::destroyed, this, [this] {
            m_scene.axisSegments.clear();
            m_scene.seriesSegments.clear();
            invalidateAxis();
        });
    }
}

bool QChartAbstractLayer::hasCompleteAxes() const
{
    const auto axes = boundAxes();
    return axes.size() == (dimension() == ChartDimension::D2 ? 2 : 3)
        && !axes.contains(nullptr);
}

void QChartAbstractLayer::addSeries(QChartAbstractSeries* s)
{
    if (busy()) return qWarning("Series membership cannot change during rendering");
    if (!s || s->dimension() != dimension()) {
        qWarning("addSeries: null series or incompatible dimension");
        return;
    }
    if (m_connections.contains(s)) return;
    m_series.append(s);
    auto changed = [this, weak = QPointer<QChartAbstractSeries>(s)] {
        if (weak) invalidateSeries(weak);
    };
    m_connections.insert(s, {
        connect(s, &QChartAbstractSeries::dataChanged, this, changed),
        connect(s, &QChartAbstractSeries::visibleChanged, this, changed),
        connect(s, &QChartAbstractSeries::opacityChanged, this, changed),
        connect(s, &QChartAbstractSeries::colorChanged, this, changed),
        connect(s, &QObject::destroyed, this, [this, s, name = s->name()] {
            removeSeries(s);
            qWarning() << "QChartLayer: series" << name
                       << "destroyed while attached; removed from layer";
        })
    });
    m_seriesListDirty = true;
    invalidateSeries(s);
}

void QChartAbstractLayer::removeSeries(QChartAbstractSeries* s)
{
    if (busy()) return qWarning("Series membership cannot change during rendering");
    if (!m_series.removeOne(s)) return;
    for (const auto& handle : m_connections.take(s)) disconnect(handle);
    m_dirtySeries.remove(s);
    for (auto& seg : m_scene.seriesSegments)
        if (seg.owner == s) seg.owner = nullptr;
    m_seriesListDirty = true;
    if (scheduleRepaint) scheduleRepaint();
}

void QChartAbstractLayer::clearSeries()
{
    if (busy()) return qWarning("Series membership cannot change during rendering");
    while (!m_series.isEmpty()) removeSeries(m_series.last());
}

bool QChartAbstractLayer::ensureSceneCollected()
{
    return !busy() && collectPending();
}

bool QChartAbstractLayer::collectPending()
{
    if (m_collecting || (!m_axisDirty && !m_seriesListDirty && m_dirtySeries.isEmpty()))
        return false;
    if (!hasCompleteAxes()) {
        m_scene.axisSegments.clear();
        m_scene.seriesSegments.clear();
        return false;
    }
    QScopedValueRollback<bool> guard(m_collecting, true);
    // Take the whole batch before invoking any extension. New requests stay live.
    const bool axis = std::exchange(m_axisDirty, false);
    const bool list = std::exchange(m_seriesListDirty, false);
    QSet<QChartAbstractSeries*> dirty;
    dirty.swap(m_dirtySeries);
    if (axis) collectAxisPrimitives();
    if (list || !dirty.isEmpty()) collectSeriesPrimitives(dirty);
    ++m_collectCount;
    return true;
}

void QChartAbstractLayer::collectSeriesPrimitives(const QSet<QChartAbstractSeries*>& dirty)
{
    if (!hasCompleteAxes()) {
        m_scene.seriesSegments.clear();
        return;
    }
    const auto axes = boundAxes();
    auto& segments = m_scene.seriesSegments;
    QHash<QObject*, qsizetype> index;
    for (qsizetype i = 0; i < segments.size(); ++i)
        index.insert(segments.at(i).owner, i);
    QVector<QChartSegment> ordered;
    ordered.reserve(m_series.size());
    for (auto* s : std::as_const(m_series)) {
        if (!dirty.contains(s)) {
            auto old = index.constFind(s);
            if (old != index.cend()) ordered.append(std::move(segments[*old]));
            continue;
        }
        if (!s->isVisible()) continue;
        QChartSegment seg;
        seg.owner = s;
        s->collectPrimitives(seg, axes[0], axes[1], axes.value(2));
        if (!seg.prims.isEmpty() || !seg.labels.isEmpty())
            ordered.append(std::move(seg));
    }
    segments.swap(ordered);
}

// 默认不占边距（维度无关空实现；二维/三维层按自身轴绑定覆写）
void QChartAbstractLayer::borderAxisSizeHint(const QFont& font, qreal& left, qreal& top,
                                             qreal& right, qreal& bottom) const
{
    Q_UNUSED(font);
    Q_UNUSED(left);
    Q_UNUSED(top);
    Q_UNUSED(right);
    Q_UNUSED(bottom);
}
