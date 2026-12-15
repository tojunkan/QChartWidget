#include "QPointSeries.h"
#include <QDebug>

QPointSeries::QPointSeries(const QString& name, QObject* parent)
    : QChartSeries(name, parent) {}

void QPointSeries::append(qreal x, qreal y) {
    if (!canEditData()) return;
    m_points.append(QVector3D(x, y, 0));
    emit dataChanged();
}

void QPointSeries::append(const QVector3D& pt) {
    if (!canEditData()) return;
    m_points.append(pt);
    emit dataChanged();
}

void QPointSeries::insert(int index, const QVector3D& pt) {
    if (!canEditData()) return;
    if (index < 0 || index > m_points.size()) {
        qWarning() << "QPointSeries::insert: index out of range" << index;
        return;
    }
    m_points.insert(index, pt);
    emit dataChanged();
}

void QPointSeries::remove(int index) {
    if (!canEditData()) return;
    if (index < 0 || index >= m_points.size()) {
        qWarning() << "QPointSeries::remove: index out of range" << index;
        return;
    }
    m_points.removeAt(index);
    emit dataChanged();
}

void QPointSeries::replace(int index, const QVector3D& pt) {
    if (!canEditData()) return;
    if (index < 0 || index >= m_points.size()) {
        qWarning() << "QPointSeries::replace: index out of range" << index;
        return;
    }
    m_points[index] = pt;
    emit dataChanged();
}

void QPointSeries::clear() {
    if (m_points.isEmpty() && !hasDataProvider()) return;
    resetProvider();
    m_points.clear();
    emit dataChanged();
}

void QPointSeries::setPoints(const QVector<QVector3D>& pts) {
    resetProvider();
    m_points = pts;
    emit dataChanged();
}
