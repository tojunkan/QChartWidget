#pragma once
#include "ChartDimension.h"
#include "QCube.h"
#include <QObject>
#include <QRectF>

class QChartAbstractLayer;
class QChartAbstractWidget;
class QChartAbstractProjection;

// Live, read-only access on the GUI thread. A Widget follows its active Layer.
// A Layer keeps its own camera even when its projection and plot area go away.
class QChartParameters final : public QObject
{
    Q_OBJECT
public:
    ChartDimension dimension() const;
    QRectF plotArea() const;
    const QChartAbstractProjection* projection() const;

    // Missing or dimensionally incompatible values are invalid rectangles/cubes.
    QRectF viewRect() const;
    QCube viewCube() const;
    QRectF dataBounds() const;
    QCube dataBounds3D() const;

signals:
    void plotAreaChanged();
    void projectionChanged();
    void viewChanged();
    void dataBoundsChanged();

private:
    friend class QChartAbstractLayer;
    friend class QChartAbstractWidget;
    explicit QChartParameters(QChartAbstractLayer* layer);
    explicit QChartParameters(QChartAbstractWidget* widget);
    const QChartAbstractLayer* layer() const;
    void bindingChanged();

    const QChartAbstractWidget* const m_widget;
    const QChartAbstractLayer* const m_layer;
};
