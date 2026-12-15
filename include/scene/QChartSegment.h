#pragma once
#include <QPointer>
#include <QVector>
#include "QChartPrimitive.h"
#include "QChartTextLabel.h"

// Value snapshots share Qt container storage until written. The producer's
// destruction must never leave an owning or dangling raw pointer in a frame.
struct QChartSegment {
    QPointer<QObject> owner;
    QVector<QChartPrimitive> prims;
    QVector<QChartTextLabel> labels;
};
