#include "QChartScatterSeries3D.h"
#include <cmath>

QChartScatterSeries3D::QChartScatterSeries3D(const QString& name, QObject* parent)
    : QChartSeries3D(name, parent) {}

void QChartScatterSeries3D::setMarkerSize(qreal s) {
    if (s <= 0.0 || m_markerSize == s) return;
    m_markerSize = s;
    invalidate();
    emit markerSizeChanged();
}

void QChartScatterSeries3D::collectPrimitives(QChartSegment& seg) const {
    const int n = count();
    for (int i = 0; i < n; ++i) {
        const QVector3D d = at(i);
        const qreal nx = d.x();
        const qreal ny = d.y();
        const qreal nz = d.z();
        if (!std::isfinite(nx) || !std::isfinite(ny) || !std::isfinite(nz)) continue;

        QChartPrimitive p;
        p.type = QChartPrimitive::Type::Point;
        p.numA = QVector3D(static_cast<float>(nx), static_cast<float>(ny),
                           static_cast<float>(nz));

        p.color = color();
        p.markerSize = static_cast<float>(m_markerSize);
        seg.prims.append(p);
    }
}
