#pragma once
#include "QChartSeries3D.h"

class QChartLineSeries3D : public QChartSeries3D {
    Q_OBJECT
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged)
    Q_PROPERTY(bool cullingEnabled READ isCullingEnabled WRITE setCullingEnabled NOTIFY cullingChanged)
public:
    bool supportsDimension(ChartDimension d) const override {
        return d == ChartDimension::D2 || d == ChartDimension::D3;
    }
    explicit QChartLineSeries3D(const QString& name = {}, QObject* parent = nullptr);

    qreal lineWidth() const { return m_lineWidth; }
    void setLineWidth(qreal w);
    bool isCullingEnabled() const { return m_cullingEnabled; }
    void setCullingEnabled(bool v);

    void collectPrimitives(QChartSegment& seg) const override;

signals:
    void lineWidthChanged();
    void cullingChanged();

private:
    qreal m_lineWidth = 2.0;
    bool m_cullingEnabled = true;
};
