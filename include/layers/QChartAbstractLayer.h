#pragma once
#include "ChartDimension.h"
#include "QChartScene.h"
#include "QChartParameters.h"
#include <QHash>
#include <functional>
#include <memory>
namespace qchart_test { struct LayerAccess; }

class QChartAbstractWidget;
class QChartAbstractSeries;
class QGridSeries;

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
    ~QChartAbstractLayer() override;
    using GridTickRule = std::function<QVector<qreal>(qreal, qreal, int)>;
    bool isGridVisible() const;
    void setGridVisible(bool visible);
    QColor gridColor() const;
    void setGridColor(const QColor& color);
    qreal gridLineWidth() const;
    void setGridLineWidth(qreal width);
    void setGridTickRule(GridTickRule rule);

signals:
    void invalidated();

protected:
    virtual bool acceptsProjection(const QChartAbstractProjection&) const { return true; }

private:
    friend class QChartAbstractWidget;
    friend class QChartLayer;
    friend class QChartLayer3D;
    friend struct qchart_test::LayerAccess;

    explicit QChartAbstractLayer(ChartDimension dimension, QChartAbstractWidget* parent);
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
    std::unique_ptr<QGridSeries> m_grid;
    QList<QChartAbstractSeries*> m_series;
    QHash<QChartAbstractSeries*, Subscription> m_connections;
    bool m_rendering = false;
};
