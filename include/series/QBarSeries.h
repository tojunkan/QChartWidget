#pragma once
#include "QChartSeries.h"
#include <QRectF>
#include <QVector>
#include <QPen>

class QBarSeries : public QChartSeries
{
    Q_OBJECT
public:
    bool supportsDimension(ChartDimension d) const override
    {
        return d == ChartDimension::D2;
    }
    explicit QBarSeries(const QString& name = {}, QObject* parent = nullptr);

    using DataProvider = std::function<QVector<QRectF>()>;
    void setDataProvider(DataProvider provider, const QObject* context = nullptr)
    {
        bindData(m_rects, std::move(provider), context);
    }
    int count() const override { return rectangles().size(); }
    void append(qreal left, qreal top, qreal right, qreal bottom);
    void append(const QRectF& rect);
    void replace(int i, const QRectF& rect);
    void remove(int i);
    void clear();
    QRectF at(int i) const { return rectangles().at(i); }
    const QVector<QRectF>& rectangles() const { return readData(m_rects); }

    void collectPrimitives(QChartSegment& seg) const override;

    QColor fillColor() const { return m_fillColor; }
    void setFillColor(const QColor& c) { m_fillColor = c; invalidate(); }
    QPen pen() const { return m_pen; }
    void setPen(const QPen& p) { m_pen = p; invalidate(); }

private:
    QVector<QRectF> m_rects;
    QColor m_fillColor;
    QPen m_pen = Qt::NoPen;
};
