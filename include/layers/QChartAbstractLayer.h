#pragma once
#include "ChartDimension.h"
#include "QChartScene.h"
#include "QChartParameters.h"
#include <QHash>

class QChartAbstractWidget;
class QChartAbstractSeries;

// Membership is independent of QObject ownership. Everything runs on the GUI thread.
class QChartAbstractLayer : public QObject
{
    Q_OBJECT
public:
    ChartDimension dimension() const { return m_dimension; }
    const QChartParameters* parameters() const { return &m_parameters; }
    const QChartAbstractProjection* projection() const { return m_projection; }

    bool addSeries(QChartAbstractSeries* series);
    void removeSeries(QChartAbstractSeries* series);
    void clearSeries();
    QList<QChartAbstractSeries*> seriesList() const { return m_series; }

signals:
    void invalidated();

protected:
    explicit QChartAbstractLayer(ChartDimension dimension, QChartAbstractWidget* parent);
    virtual bool acceptsProjection(const QChartAbstractProjection&) const { return true; }

private:
    friend class QChartAbstractWidget;
    virtual const QChartAbstractCamera* sceneCamera() const = 0;
    QChartScene collect(const QRectF& area, const QColor& background) const;
    void unregisterSeries(QChartAbstractSeries* series);
    bool busy() const { return m_rendering; }

    struct Subscription {
        QMetaObject::Connection changed;
        QMetaObject::Connection destroyed;
    };
    const ChartDimension m_dimension;
    QChartParameters m_parameters{this};
    const QChartAbstractProjection* m_projection = nullptr;
    QList<QChartAbstractSeries*> m_series;
    QHash<QChartAbstractSeries*, Subscription> m_connections;
    bool m_rendering = false;
};
