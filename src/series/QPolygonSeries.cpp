#include "QPolygonSeries.h"
#include <cmath>

QPolygonSeries::QPolygonSeries(const QString& name, QObject* parent)
    : QPointSeries(name, parent) {
    m_themeColor = QColor("#42A5F5");
}

void QPolygonSeries::setFillColor(const QColor& c) {
    if (m_fillColor == c) return;
    m_fillColor = c;
    invalidate();
    emit fillColorChanged();
}

void QPolygonSeries::setStrokeVisible(bool v) {
    if (m_strokeVisible == v) return;
    m_strokeVisible = v;
    invalidate();
    emit strokeChanged();
}

void QPolygonSeries::collectPrimitives(QChartSegment& seg) const {

    QVector<QVector3D> run;
    auto flush = [&]() {
        if (run.size() < 3) { run.clear(); return; }

        QColor fill = m_fillColor;
        if (fill.alpha() == 0) {
            fill = color();
            fill.setAlpha(120);
        }

        QChartPrimitive poly;
        poly.type = QChartPrimitive::Type::Polygon;
        poly.numVerts = run;
        poly.fillColor = fill;
        poly.color = fill;
        seg.prims.append(poly);

        if (m_strokeVisible) {
            QChartPrimitive stroke;
            stroke.type = QChartPrimitive::Type::Path;
            stroke.numVerts = run;
            stroke.numVerts.append(run.first());
            stroke.color = color();
            stroke.penWidth = 1.0f;
            seg.prims.append(stroke);
        }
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
