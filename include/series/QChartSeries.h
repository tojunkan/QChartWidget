#pragma once
#include "QChartAbstractSeries.h"

class QChartSeries : public QChartAbstractSeries
{
    Q_OBJECT
public:
    explicit QChartSeries(const QString& name = {}, QObject* parent = nullptr)
        : QChartAbstractSeries(ChartDimension::D2, name, parent) {}
};
