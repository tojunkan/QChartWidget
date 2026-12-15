#include "QXYSeries.h"
#include <QDebug>

QXYSeries::QXYSeries(const QString& name, QObject* parent)
    : QChartSeries(name, parent) {}

void QXYSeries::append(qreal x, qreal y) {
    if (!canEditData()) return;
    m_points.append(QVector3D(x, y, 0));
    emit dataChanged();
}

void QXYSeries::append(const QVector3D& pt) {
    if (!canEditData()) return;
    m_points.append(pt);
    emit dataChanged();
}

void QXYSeries::insert(int index, const QVector3D& pt) {
    if (!canEditData()) return;
    if (index < 0 || index > m_points.size()) {
        qWarning() << "QXYSeries::insert: index out of range" << index;
        return;
    }
    m_points.insert(index, pt);
    emit dataChanged();
}

void QXYSeries::remove(int index) {
    if (!canEditData()) return;
    if (index < 0 || index >= m_points.size()) {
        qWarning() << "QXYSeries::remove: index out of range" << index;
        return;
    }
    m_points.removeAt(index);
    emit dataChanged();
}

void QXYSeries::replace(int index, const QVector3D& pt) {
    if (!canEditData()) return;
    if (index < 0 || index >= m_points.size()) {
        qWarning() << "QXYSeries::replace: index out of range" << index;
        return;
    }
    m_points[index] = pt;
    emit dataChanged();
}

void QXYSeries::clear() {
    if (m_points.isEmpty() && !hasDataProvider()) return;
    resetProvider();
    m_points.clear();
    emit dataChanged();
}

void QXYSeries::setPoints(const QVector<QVector3D>& pts) {
    resetProvider();
    m_points = pts;
    emit dataChanged();
}
