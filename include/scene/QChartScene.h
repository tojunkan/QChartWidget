#pragma once
#include "QChartSegment.h"
#include "QChartCamera.h"
#include "QChartAbstractProjection.h"

// Camera and projection are borrowed only for synchronous submission.
struct QChartScene {
    QVector<QChartSegment> batches;
    const QChartAbstractCamera* camera = nullptr;
    const QChartAbstractProjection* projection = nullptr;
    QRectF plotArea;
    QColor backgroundColor;
    bool exportMode = false;
};
