#pragma once
#include "ChartDimension.h"
#include "ConfigurationExtensions.h"
#include "QCube.h"
#include <QRectF>
#include <optional>
#include <variant>

struct NumericBounds {
    std::variant<QRectF, QCube> value;
    QRectF rect() const { return std::get<QRectF>(value); }
    QCube cube() const { return std::get<QCube>(value); }
    bool operator==(const NumericBounds& b) const { return value == b.value; }
};

struct LayerConfiguration {
    ChartDimension dimension = ChartDimension::D2;
    std::optional<NumericBounds> dataBounds;
    ConfigurationExtensions extensions;
};
