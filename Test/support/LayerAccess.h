#pragma once
#include "QChartAbstractLayer.h"
#include "../../src/series/QGridSeries.h"

namespace qchart_test {
struct LayerAccess final
{
    static const QGridSeries* grid(const QChartAbstractLayer& layer) { return layer.m_grid.get(); }
    static QChartScene collect(const QChartAbstractLayer& layer)
    {
        return layer.collect(layer.parameters()->plotArea(), Qt::white);
    }
};
}
