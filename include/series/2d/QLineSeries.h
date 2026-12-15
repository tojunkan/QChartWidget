#pragma once
#include "QXYSeries.h"

class QLineSeries : public QXYSeries
{
    Q_OBJECT
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged)
    Q_PROPERTY(bool smooth READ smooth WRITE setSmooth NOTIFY smoothChanged)

public:
    bool supportsDimension(ChartDimension d) const override {
        return d == ChartDimension::D2 || d == ChartDimension::D3;
    }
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
    bool smooth() const { return m_smooth; }
    void setSmooth(bool s) {
        if (m_smooth == s) return;
        m_smooth = s;
        invalidate();
        emit smoothChanged();
    }
    bool isCullingEnabled() const { return m_cullingEnabled; }
    void setCullingEnabled(bool v) { m_cullingEnabled = v; invalidate(); }

signals:
    void lineWidthChanged();
    void smoothChanged();

private:
    qreal m_lineWidth = 2.0;
    Qt::PenStyle m_lineStyle = Qt::SolidLine;
    bool m_smooth = false;
    bool m_cullingEnabled = true;
};
