#include "QScatterSeries.h"
#include <cmath>

QScatterSeries::QScatterSeries(const QString& name, QObject* parent)
    : QPointSeries(name, parent) {

    m_themeColor = QColor("#F44336");
}

void QScatterSeries::collectPrimitives(QChartSegment& seg) const {
    for (const QVector3D& pt : points()) {

        const qreal nx = pt.x();
        const qreal ny = pt.y();
        if (!std::isfinite(nx) || !std::isfinite(ny)) continue;

        QChartPrimitive p;
        p.type = QChartPrimitive::Type::Point;
        p.numA = QVector3D(static_cast<float>(nx), static_cast<float>(ny), pt.z());

        p.color = color();
        p.fillColor = m_fillColor;
        p.penWidth = static_cast<float>(m_pen.widthF());
        p.markerSize = static_cast<float>(m_markerSize);
        seg.prims.append(p);
    }
}
