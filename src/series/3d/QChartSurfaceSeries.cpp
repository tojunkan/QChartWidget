#include "QChartSurfaceSeries.h"
#include <QDebug>
#include <cmath>

QChartSurfaceSeries::QChartSurfaceSeries(const QString& name, QObject* parent)
    : QChartSeries3D(name, parent) {}

void QChartSurfaceSeries::setGrid(int rows, int cols, const QVector<QVector3D>& pts) {
    if (rows < 0 || cols < 0 || pts.size() != rows * cols) {
        qWarning() << "QChartSurfaceSeries::setGrid: pts.size() 必须等于 rows*cols，忽略"
                   << "rows=" << rows << "cols=" << cols << "pts.size=" << pts.size();
        return;
    }
    m_rows = rows;
    m_cols = cols;
    setPoints(pts);
    emit gridChanged();
}

QVector3D QChartSurfaceSeries::gridAt(int row, int col) const {
    const auto& verts = points();
    if (verts.size() != m_rows * m_cols || row < 0 || row >= m_rows || col < 0 || col >= m_cols) return QVector3D();
    return verts.at(row * m_cols + col);
}

void QChartSurfaceSeries::setParametricGrid(int rows, int cols,
                                            qreal u0, qreal u1, qreal v0, qreal v1) {
    QVector<QVector3D> pts;
    pts.reserve(rows * cols);
    for (int r = 0; r < rows; ++r) {
        const qreal v = (rows > 1) ? v0 + (v1 - v0) * r / (rows - 1) : v0;
        for (int c = 0; c < cols; ++c) {
            const qreal u = (cols > 1) ? u0 + (u1 - u0) * c / (cols - 1) : u0;
            pts.append(QVector3D(u, v, 0));
        }
    }
    setGrid(rows, cols, pts);
}

void QChartSurfaceSeries::collectPrimitives(QChartSegment& seg) const {

    if (m_rows < 2 || m_cols < 2) return;

    const auto& verts = points();
    if (verts.size() != m_rows * m_cols) return;
    const QChartPrimitive grid =
        generatePrimitive(QChartPrimitive::Type::Grid, verts, color(), m_rows, m_cols);

    if (m_renderMode != RenderMode::GridOnly) seg.prims.append(grid);

    if (m_renderMode != RenderMode::Surface) {

        QColor lineColor = color().darker(170);
        lineColor.setAlpha(200);
        for (const QChartPrimitive& p : generateWireframe(grid, lineColor))
            seg.prims.append(p);
    }
}
