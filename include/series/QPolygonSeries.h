#pragma once
#include "QPointSeries.h"

class QPolygonSeries : public QPointSeries
{
    Q_OBJECT
    Q_PROPERTY(QColor fillColor READ fillColor WRITE setFillColor NOTIFY fillColorChanged)
    Q_PROPERTY(bool strokeVisible READ strokeVisible WRITE setStrokeVisible NOTIFY strokeChanged)
public:
    explicit QPolygonSeries(const QString& name = {}, QObject* parent = nullptr);

    void collectPrimitives(QChartSegment& seg) const override;

    QColor fillColor() const { return m_fillColor; }
    void setFillColor(const QColor& c);
    bool strokeVisible() const { return m_strokeVisible; }
    void setStrokeVisible(bool v);

signals:
    void fillColorChanged();
    void strokeChanged();

private:
    QColor m_fillColor;
    bool m_strokeVisible = false;
};
