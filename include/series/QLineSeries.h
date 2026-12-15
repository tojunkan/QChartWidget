#pragma once
#include "QPointSeries.h"

class QLineSeries : public QPointSeries
{
    Q_OBJECT
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged)

public:
    explicit QLineSeries(const QString& name = {}, QObject* parent = nullptr);

    void collectPrimitives(QChartSegment& seg) const override;

    qreal lineWidth() const { return m_lineWidth; }
    void setLineWidth(qreal w) {
        w = qMax(0.5, w);
        if (qFuzzyCompare(m_lineWidth, w)) return;
        m_lineWidth = w;
        invalidate();
        emit lineWidthChanged();
    }
    Qt::PenStyle lineStyle() const { return m_lineStyle; }
    void setLineStyle(Qt::PenStyle s) { m_lineStyle = s; invalidate(); }

signals:
    void lineWidthChanged();

private:
    qreal m_lineWidth = 2.0;
    Qt::PenStyle m_lineStyle = Qt::SolidLine;
};
