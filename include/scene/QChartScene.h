#pragma once
#include "QChartSegment.h"
#include "QChartCamera.h"
#include "QChartAbstractProjection.h"

// Camera and projection are borrowed only for synchronous submission.
#include "ChartConfiguration.h"

struct QChartScene {
    ChartConfiguration configuration;
    chart_config::Delta changes;
    QVector<QChartSegment> batches;
    const QChartAbstractCamera* camera = nullptr;
    const QChartAbstractProjection* projection = nullptr;
    QRectF plotArea;
    QColor backgroundColor;
    bool exportMode = false;
};
