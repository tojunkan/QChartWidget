#include "QLineSeries.h"
#include <cmath>

QLineSeries::QLineSeries(const QString& name, QObject* parent)
    : QPointSeries(name, parent) {
    m_themeColor = QColor("#1E88E5");
}

void QLineSeries::collectPrimitives(QChartSegment& seg) const {

    QVector<QVector3D> run;
    auto flush = [&]() {
        if (run.isEmpty()) return;
        QChartPrimitive p;

        p.type = QChartPrimitive::Type::Path;
        p.numVerts = run;
        p.color = color();
        p.penWidth = static_cast<float>(m_lineWidth);
        seg.prims.append(p);
        run.clear();
    };

    for (const QVector3D& pt : points()) {

        const qreal nx = pt.x();
        const qreal ny = pt.y();
        if (!std::isfinite(nx) || !std::isfinite(ny)) {
            flush();
            continue;
        }
        run.append(QVector3D(static_cast<float>(nx), static_cast<float>(ny), pt.z()));
    }
    flush();
}
