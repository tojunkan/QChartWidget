#pragma once
#include "QPointSeries.h"

class QChartSurfaceSeries : public QPointSeries {
    Q_OBJECT
public:
    bool supportsDimension(ChartDimension d) const override {
        return d == ChartDimension::D3;
    }

    enum class RenderMode {
        Surface,
        SurfaceWithGrid,
        GridOnly
    };

    explicit QChartSurfaceSeries(const QString& name = {}, QObject* parent = nullptr);

    RenderMode renderMode() const { return m_renderMode; }
    void setRenderMode(RenderMode m) {
        if (m_renderMode == m) return;
        m_renderMode = m;
        emit dataChanged();
    }

    void setGrid(int rows, int cols, const QVector<QVector3D>& pts);
    int rows() const { return m_rows; }
    int cols() const { return m_cols; }
    QVector3D gridAt(int row, int col) const;

    void setParametricGrid(int rows, int cols,
                           qreal u0, qreal u1, qreal v0, qreal v1);

    void collectPrimitives(QChartSegment& seg) const override;

signals:
    void gridChanged();

private:
    int m_rows = 0, m_cols = 0;
    RenderMode m_renderMode = RenderMode::Surface;
};
