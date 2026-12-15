#pragma once
#include "QXYSeries.h"
#include <QPen>

class QScatterSeries : public QXYSeries
{
    Q_OBJECT
    Q_PROPERTY(int markerSize READ markerSize WRITE setMarkerSize NOTIFY markerSizeChanged)
    Q_PROPERTY(QColor fillColor READ fillColor WRITE setFillColor NOTIFY fillColorChanged)
public:
    bool supportsDimension(ChartDimension d) const override {
        return d == ChartDimension::D2 || d == ChartDimension::D3;
    }

    enum class MarkerShape { Circle, Square, Triangle, Diamond, Plus, Cross };

    explicit QScatterSeries(const QString& name = {}, QObject* parent = nullptr);

    void collectPrimitives(QChartSegment& seg) const override;

    MarkerShape markerShape() const { return m_markerShape; }
    void setMarkerShape(MarkerShape s) { m_markerShape = s; invalidate(); }

    int markerSize() const { return m_markerSize; }
    void setMarkerSize(int size) {
        size = qMax(1, size);
        if (m_markerSize == size) return;
        m_markerSize = size;
        invalidate();
        emit markerSizeChanged();
    }

    QPen pen() const { return m_pen; }
    void setPen(const QPen& p) { m_pen = p; invalidate(); }
    QColor fillColor() const { return m_fillColor; }
    void setFillColor(const QColor& c) {
        if (m_fillColor == c) return;
        m_fillColor = c;
        invalidate();
        emit fillColorChanged();
    }

signals:
    void markerSizeChanged();
    void fillColorChanged();

private:
    MarkerShape m_markerShape = MarkerShape::Circle;
    int m_markerSize = 8;
    QPen m_pen = Qt::NoPen;
    QColor m_fillColor = Qt::transparent;
};
