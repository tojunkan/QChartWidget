#pragma once
#include "QCube.h"
#include <QMatrix4x4>
#include <QRectF>
#include <optional>

enum class ViewRectFitMode {
    Stretch,
    Expand,
    Crop,
    Preserve
};

enum class FitStrategy {
    KeepCenter,
    KeepTopLeft,
    KeepTopRight,
    KeepBottomLeft,
    KeepBottomRight,
    KeepTop,
    KeepBottom,
    KeepLeft,
    KeepRight
};

struct CameraConfiguration {
    std::optional<QRectF> viewRect;
    std::optional<QCube> viewCube;
    QMatrix4x4 view, projection;
    bool transformValid = false;
    ViewRectFitMode fitMode = ViewRectFitMode::Preserve;
    FitStrategy strategy = FitStrategy::KeepCenter;
    qreal radius = 0;
    qreal scale = 1;
    qreal yaw = 0, pitch = 0, roll = 0, distance = 0, fov = 0;
    qreal nearPlane = 0, farPlane = 0;
    bool autoFit = false, orthographic = false, overridePlanes = false;
};
