#include "QChartAbstractSeries.h"
#include <QScopeGuard>

QChartAbstractSeries::QChartAbstractSeries(ChartDimension dimension, const QString& n, QObject* p)
    : QObject(p), m_defaultDimension(dimension), m_name(n) {
    connect(this, &QChartAbstractSeries::dataChanged, this, &QChartAbstractSeries::invalidate);
    connect(this, &QChartAbstractSeries::colorChanged, this, &QChartAbstractSeries::invalidate);
    connect(this, &QChartAbstractSeries::opacityChanged, this, &QChartAbstractSeries::invalidate);
    connect(this, &QChartAbstractSeries::nameChanged, this, &QChartAbstractSeries::invalidate);
    connect(this, &QChartAbstractSeries::visibleChanged, this, &QChartAbstractSeries::invalidated);
}

void QChartAbstractSeries::invalidate()
{
    m_dirty = true;
    emit invalidated();
}

void QChartAbstractSeries::resetProvider()
{
    disconnect(m_sourceDestroyed);
    m_sourceDestroyed = {};
    m_fetch.reset();
    m_dataDirty = false;
}

bool QChartAbstractSeries::canEditData() const
{
    if (!hasDataProvider()) return true;
    qWarning("Cannot edit provider data in place. Use clear() or replace the dataset first.");
    return false;
}

void QChartAbstractSeries::invalidateData()
{
    if (!hasDataProvider() || m_dataDirty) return;
    m_dataDirty = true;
    emit dataChanged();
}

void QChartAbstractSeries::fetchData() const
{
    if (!m_dataDirty || m_fetching) return;
    const auto fetch = m_fetch; // Keep a running callback alive across replacement.
    QPointer<const QChartAbstractSeries> guard(this);
    m_fetching = true;
    m_dataDirty = false;
    bool done = false;
    auto finish = qScopeGuard([&] {
        if (!guard) return;
        m_fetching = false;
        if (!done && fetch == m_fetch) m_dataDirty = true;
    });
    (*fetch)();
    done = true;
}

QChartSegment QChartAbstractSeries::snapshot() const
{
    if (!m_dirty || m_collecting || m_fetching) return m_cache;
    QPointer<const QChartAbstractSeries> guard(this);
    m_collecting = true;
    bool published = false;
    auto finish = qScopeGuard([&] {
        if (guard) {
            m_collecting = false;
            if (!published) m_dirty = true;
        }
    });
    // Consume only this request. Invalidation inside the hook survives publication.
    m_dirty = false;
    fetchData();
    if (!guard) return {};
    QChartSegment next;
    collectPrimitives(next);
    if (!guard) return {};
    next.owner = const_cast<QChartAbstractSeries*>(this);
    if (m_opacity < 1.0) {
        auto fade = [this](QColor& c) {
            if (c.isValid()) c.setAlphaF(c.alphaF() * m_opacity);
        };
        for (auto& p : next.prims) { fade(p.color); fade(p.fillColor); }
        for (auto& label : next.labels) fade(label.color);
    }
    m_cache = std::move(next);
    published = true;
    return m_cache;
}

void QChartAbstractSeries::setName(const QString& n) {
    if (m_name == n) return;
    m_name = n;
    emit nameChanged(n);
}

void QChartAbstractSeries::setVisible(bool v) {
    if (m_visible == v) return;
    m_visible = v;
    emit visibleChanged();
}

void QChartAbstractSeries::setOpacity(qreal o) {
    o = qBound(0.0, o, 1.0);
    if (qFuzzyCompare(m_opacity, o)) return;
    m_opacity = o;
    emit opacityChanged();
}
