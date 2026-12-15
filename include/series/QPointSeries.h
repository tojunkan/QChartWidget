#pragma once
#include "QChartSeries.h"
#include <QVector3D>
#include <QVector>

class QPointSeries : public QChartSeries
{
    Q_OBJECT
public:
    explicit QPointSeries(const QString& name = {}, QObject* parent = nullptr);

    using DataProvider = std::function<QVector<QVector3D>()>;
    void setDataProvider(DataProvider provider, const QObject* context = nullptr)
    {
        bindData(m_points, std::move(provider), context);
    }
    int count() const override { return points().size(); }
    const QVector<QVector3D>& points() const { return readData(m_points); }
    QVector3D at(int i) const { return points().at(i); }

    void append(qreal x, qreal y);
    void append(qreal x, qreal y, qreal z) { append(QVector3D(x, y, z)); }
    void append(const QVector3D& pt);
    void insert(int index, const QVector3D& pt);
    void remove(int index);
    void replace(int index, const QVector3D& pt);
    void clear();
    void setPoints(const QVector<QVector3D>& pts);

protected:
    QVector<QVector3D> m_points;

};
