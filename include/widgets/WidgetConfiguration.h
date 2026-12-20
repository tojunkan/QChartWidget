#pragma once
#include "ChartDimension.h"
#include "ConfigurationExtensions.h"
#include <QMargins>
#include <QRectF>
#include <optional>

class QChartAbstractProjection;

struct ProjectionConfiguration {
    std::shared_ptr<const QChartAbstractProjection> mapping;
    QVector<double> parameters;
};

struct LayoutConfiguration {
    QMarginsF margins{20,20,20,20};
    QSize windowSize;
    std::optional<QRectF> plotArea;
};

struct WidgetConfiguration {
    ChartDimension dimension = ChartDimension::D2;
    std::optional<quint64> activeLayer;
    LayoutConfiguration layout;
    ProjectionConfiguration projection;
    ConfigurationExtensions extensions;
};
