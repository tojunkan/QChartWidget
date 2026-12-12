#pragma once
// S1 fixtures. Construction deliberately leaves the layer unattached.
#include <QtTest>
#include <memory>
#include "Events.h"
#include "GL.h"
#include "Pixels.h"
#include "QChartCamera.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QChartScatterSeries3D.h"
#include "QScatterSeries.h"
#include "QValueAxis.h"
#include "QPolarProjection.h"

namespace lifecycle {
inline QValueAxis* axis(QObject* owner, Qt::Alignment edge = Qt::AlignBottom)
{
    auto* a = new QValueAxis(owner, edge);
    a->setRange(-10, 10);
    a->setTickCount(5);
    return a;
}

struct Chart {
    QChartWidget widget;
    QValueAxis* x = axis(&widget);
    QValueAxis* y = axis(&widget, Qt::AlignLeft);
    QChartLayer* layer = candidate();

    QChartLayer* candidate()
    {
        auto* l = new QChartLayer(x, y, &widget);
        l->camera()->setFitMode(ViewRectFitMode::Stretch);
        return l;
    }
    bool attach()
    {
        widget.addLayer(layer);
        return widget.layer() == layer && widget.axes().contains(x)
            && widget.axes().contains(y) && widget.axes().size() == 2;
    }
    bool canPan()
    {
        const auto old = layer->numericBoundsFromAxes();
        layer->camera()->panViewCartesian(1, 0);
        return layer->numericBoundsFromAxes() == old.translated(1, 0);
    }
};

inline bool firstFrame(QWidget& widget)
{
    widget.resize(400, 300);
    widget.show();
    qchart_test::processEvents(50);
    return !qchart_test::grabWidget(&widget).isNull();
}

inline QScatterSeries* point(QObject* owner)
{
    auto* s = new QScatterSeries(QStringLiteral("point"), owner);
    s->append(0., 0.);
    return s;
}
} // namespace lifecycle
