// QChartSeries3D.cpp —— 点集系列实现
#include "QChartSeries3D.h"
#include <QDebug>

QChartSeries3D::QChartSeries3D(const QString& name, QObject* parent)
    : QChartAbstractSeries(ChartDimension::D3, name, parent) {}

// ===== 数据操作 =====

void QChartSeries3D::append(const QVector3D& pt) {
    if (!canEditData()) return;
    m_points.append(pt);
    emit dataChanged();
}

void QChartSeries3D::insert(int index, const QVector3D& pt) {
    if (!canEditData()) return;
    if (index < 0 || index > m_points.size()) {
        qWarning() << "QChartSeries3D::insert: index out of range" << index;
        return;
    }
    m_points.insert(index, pt);
    emit dataChanged();
}

void QChartSeries3D::remove(int index) {
    if (!canEditData()) return;
    if (index < 0 || index >= m_points.size()) {
        qWarning() << "QChartSeries3D::remove: index out of range" << index;
        return;
    }
    m_points.removeAt(index);
    emit dataChanged();
}

void QChartSeries3D::replace(int index, const QVector3D& pt) {
    if (!canEditData()) return;
    if (index < 0 || index >= m_points.size()) {
        qWarning() << "QChartSeries3D::replace: index out of range" << index;
        return;
    }
    m_points[index] = pt;
    emit dataChanged();
}

void QChartSeries3D::clear() {
    if (m_points.isEmpty() && !hasDataProvider()) return;
    resetProvider();
    m_points.clear();
    emit dataChanged();
}

void QChartSeries3D::setPoints(const QVector<QVector3D>& pts) {
    resetProvider();
    m_points = pts;
    emit dataChanged();
}
