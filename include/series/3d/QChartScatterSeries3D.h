#pragma once
#include "QChartSeries3D.h"

class QChartScatterSeries3D : public QChartSeries3D {
    Q_OBJECT
    Q_PROPERTY(qreal markerSize READ markerSize WRITE setMarkerSize NOTIFY markerSizeChanged)
public:
    bool supportsDimension(ChartDimension d) const override {
        return d == ChartDimension::D2 || d == ChartDimension::D3;
    }
    explicit QChartScatterSeries3D(const QString& name = {}, QObject* parent = nullptr);

    qreal markerSize() const { return m_markerSize; }
    void setMarkerSize(qreal s);

    void collectPrimitives(QChartSegment& seg) const override;

signals:
    void markerSizeChanged();

private:
    qreal m_markerSize = 4.0;
};
