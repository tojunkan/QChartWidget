#include "QChartLineSeries3D.h"
#include <cmath>

QChartLineSeries3D::QChartLineSeries3D(const QString& name, QObject* parent)
    : QChartSeries3D(name, parent) {}

void QChartLineSeries3D::setLineWidth(qreal w) {
    if (w <= 0.0 || m_lineWidth == w) return;
    m_lineWidth = w;
    invalidate();
    emit lineWidthChanged();
}

void QChartLineSeries3D::setCullingEnabled(bool v) {
    if (m_cullingEnabled == v) return;
    m_cullingEnabled = v;
    invalidate();
    emit cullingChanged();
}

void QChartLineSeries3D::collectPrimitives(QChartSegment& seg) const {
    const int n = count();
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

    for (int i = 0; i < n; ++i) {

        const QVector3D d = at(i);
        const qreal nx = d.x();
        const qreal ny = d.y();
        const qreal nz = d.z();
        if (!std::isfinite(nx) || !std::isfinite(ny) || !std::isfinite(nz)) {
            flush();
            continue;
        }
        run.append(QVector3D(static_cast<float>(nx), static_cast<float>(ny),
                             static_cast<float>(nz)));
    }
    flush();
}
