#pragma once
#include "CameraConfiguration.h"
#include "LayerConfiguration.h"
#include "WidgetConfiguration.h"
#include "ConfigurationState.h"

struct ChartConfiguration {
    WidgetConfiguration widget;
    std::optional<LayerConfiguration> layer;
    std::optional<CameraConfiguration> camera;
};

namespace chart_config {
enum Change { Layer = 1, Plot = 2, Projection = 4, Cartesian = 8,
              Bounds = 16, Transform = 32, Extension = 64 };
struct Delta {
    int flags = 0;
    QVector<std::type_index> widgetBlocks, layerBlocks;
};
}
