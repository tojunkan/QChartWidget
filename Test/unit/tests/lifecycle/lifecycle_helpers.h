#pragma once

// S1 fixtures for the current single-layer drawing core. These helpers only
// use public APIs; assertions stay in the test classes.
#include <QtTest>
#include <QImage>
#include <QPointer>
#include <QSignalSpy>
#include <functional>
#include <memory>

#include "Events.h"
#include "GL.h"
#include "Pixels.h"

#include "ChartDimension.h"
#include "QChartAbstractLayer.h"
#include "QChartAbstractSeries.h"
#include "QChartCamera.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include "QChartParameters.h"
#include "QChartSegment.h"
#include "QChartSeries.h"
#include "QChartSurfaceSeries.h"
#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QCartesianProjection.h"
#include "QLineSeries.h"
#include "QPolarProjection.h"
#include "QScatterSeries.h"

namespace lifecycle {

using Backend = QChartAbstractWidget::RenderBackend;

struct Chart {
    QChartWidget widget;
    QChartLayer* layer = nullptr;

    Chart() : layer(candidate()) {}

    QChartLayer* candidate()
    {
        auto* layer = new QChartLayer(&widget);
        layer->camera()->setFitMode(ViewRectFitMode::Stretch);
        return layer;
    }

    bool attach()
    {
        widget.setLayer(layer);
        return widget.layer() == layer;
    }
};

struct Chart3D {
    QChartWidget3D widget;
    QChartLayer3D* layer = nullptr;

    Chart3D() : layer(candidate()) {}

    QChartLayer3D* candidate()
    {
        return new QChartLayer3D(&widget);
    }

    bool attach()
    {
        widget.setLayer(layer);
        return widget.layer() == layer;
    }
};

inline bool firstFrame(QWidget& widget)
{
    widget.resize(400, 300);
    widget.show();
    qchart_test::processEvents(50);
    return !qchart_test::grabWidget(&widget).isNull();
}

inline int coloredPixels(const QImage& image, const QColor& color, int tolerance = 60)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            if (qAbs(c.red() - color.red()) <= tolerance
                && qAbs(c.green() - color.green()) <= tolerance
                && qAbs(c.blue() - color.blue()) <= tolerance)
                ++count;
        }
    return count;
}

inline QLineSeries* makeLine(QObject* parent = nullptr, const QColor& color = Qt::blue,
                             const QVector<QVector3D>& points =
                                 QVector<QVector3D>{{-2, -2, 0}, {2, 2, 0}})
{
    auto* line = new QLineSeries(QStringLiteral("line"), parent);
    line->setPoints(points);
    line->setColor(color);
    line->setLineWidth(3);
    return line;
}

inline QScatterSeries* makePoint(QObject* parent = nullptr)
{
    auto* point = new QScatterSeries(QStringLiteral("point"), parent);
    point->append(0., 0.);
    return point;
}

// Current default series are 2D-only; S1 W38 expects the new default capability
// (D2 + D3), so this class intentionally does not override supportsDimension.
class DefaultSeries final : public QChartSeries
{
public:
    explicit DefaultSeries(QObject* parent = nullptr)
        : QChartSeries(QStringLiteral("default"), parent) {}
    int count() const override { return 0; }

protected:
    void collectPrimitives(QChartSegment&) const override {}
};

class HookSeries final : public QScatterSeries
{
public:
    explicit HookSeries(const QString& name = QStringLiteral("hook"), QObject* parent = nullptr)
        : QScatterSeries(name, parent) {}

    mutable int collects = 0;
    mutable std::function<void()> hook;

    void collectPrimitives(QChartSegment& seg) const override
    {
        ++collects;
        if (hook) hook();
        QScatterSeries::collectPrimitives(seg);
    }
};

class InvalidWindowProjection final : public QCartesianProjection
{
public:
    QRectF computeDataBounds(const QRectF&) const override { return {}; }
    QRectF computeViewRect(const QRectF&) const override { return {}; }
};

class SelectiveLayer final : public QChartLayer
{
public:
    explicit SelectiveLayer(QChartWidget* parent) : QChartLayer(parent) {}
    std::function<bool(const QChartAbstractProjection&)> predicate;

protected:
    bool acceptsProjection(const QChartAbstractProjection& projection) const override
    {
        return predicate ? predicate(projection) : true;
    }
};

// A non-QChartLayer with the right dimension: widget admission must reject it.
class BareLayer final : public QChartAbstractLayer
{
public:
    BareLayer(ChartDimension dimension, QChartAbstractWidget* parent)
        : QChartAbstractLayer(dimension, parent) {}

private:
    QChartCamera m_camera;
    const QChartAbstractCamera* sceneCamera() const override { return &m_camera; }
};

} // namespace lifecycle
