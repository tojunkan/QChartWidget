// test_widget_smoke.cpp —— S0 竖线冒烟：CPU widget→layer→axis→renderer→像素
#include "../../support/WidgetAccess.h"
#include "test_widget_smoke.h"

#include <QtTest>
#include <QImage>
#include <QtMath>

#include "QPainterChartRenderer.h"
#include "QPolarProjection.h"
#include "QCartesianProjection.h"
#include "QScatterSeries.h"
#include "Events.h"
#include "Pixels.h"
#include "QChartLayer.h"
#include "QChartWidget.h"
#include "QValueAxis.h"

using namespace qchart_test;

void TestWidgetSmoke::cpuContainerRenders()
{
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    axisX->setRange(-10.0, 10.0);
    axisX->setTickCount(5);
    axisX->setColor(Qt::black);
    axisY->setRange(-10.0, 10.0);
    axisY->setTickCount(5);
    axisY->setColor(Qt::black);

    auto* layer = new QChartLayer(axisX, axisY, &widget);
    layer->setGridVisible(true);

    widget.setLayer(layer);
    widget.resize(400, 300);
    widget.show();
    processEvents(100);

    QVERIFY(widget.isVisible());
    const QRectF plotArea = widget.plotArea();
    QVERIFY(!plotArea.isEmpty());
    QVERIFY(QRectF(widget.rect()).contains(plotArea));

    const qreal dpr = widget.devicePixelRatioF();
    const QImage image = grabWidget(&widget);
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(),
             QSize(qRound(widget.width() * dpr), qRound(widget.height() * dpr)));

    // plotArea 内必须有墨（网格/轴脊）
    QVERIFY(inkIn(image, dprRect(plotArea, dpr)) > 0);

    // 左边框轴带、下边框轴带必须有墨（外层 drawExternalContent 绘制）
    const QRectF leftBand(0.0, plotArea.top(), plotArea.left(), plotArea.height());
    const QRectF bottomBand(plotArea.left(), plotArea.bottom(),
                            plotArea.width(), widget.height() - plotArea.bottom());
    QVERIFY(inkIn(image, dprRect(leftBand, dpr)) > 0);
    QVERIFY(inkIn(image, dprRect(bottomBand, dpr)) > 0);

    // 右下 5×5 logical 角落应保持纯背景（无边框轴墨迹）
    const QRectF corner(widget.width() - 5.0, widget.height() - 5.0, 5.0, 5.0);
    QCOMPARE(inkIn(image, dprRect(corner, dpr)), 0);

    QCOMPARE(widget.renderBackend(), QChartAbstractWidget::RenderBackend::QPainter);
    QVERIFY(qchart_test::WidgetAccess::glHostWidget(widget) == nullptr);
    QVERIFY(layer->collectCount() >= 1);
}

void TestWidgetSmoke::projectionRoundTrip()
{
    struct Probe : QPainterChartRenderer {
        using QPainterChartRenderer::transformNumericToCartesian;
    } renderer;
    QChartScene scene;
    QCartesianProjection cart;
    QPolarProjection polar;
    auto& segment = scene.seriesSegments.emplaceBack();
    for (auto type : {QChartPrimitive::Type::Rect, QChartPrimitive::Type::Ellipse}) {
        auto& p = segment.prims.emplaceBack();
        p.type = type;
        p.numRect = QRectF(0, 2, 180, 3);
    }
    const auto original = segment.prims;
    for (auto* projection : QList<const QChartAbstractProjection*>{&cart, &polar, &cart}) {
        segment.cartValid = false;
        scene.projection = projection;
        renderer.transformNumericToCartesian(scene);
        QVERIFY(segment.cartValid);
        QCOMPARE(segment.prims.size(), original.size());
        for (int i = 0; i < original.size(); ++i) {
            const auto& p = segment.prims.at(i);
            QCOMPARE(p.type, original[i].type);
            QCOMPARE(p.numRect, original[i].numRect);
            QVERIFY(p.numVerts.isEmpty());
            if (projection == &polar) {
                QCOMPARE(p.cartType, QChartPrimitive::Type::Polygon);
                QVERIFY(p.cartVerts.size() > 4);
            } else {
                QCOMPARE(p.cartType, p.type);
                QCOMPARE(p.cartRect, p.numRect);
            }
        }
    }
}

void TestWidgetSmoke::deferredInvalidation()
{
    struct Counter : QScatterSeries {
        mutable int calls = 0;
        mutable std::function<void()> once;
        void collectPrimitives(QChartSegment& seg, const QChartAxis* x,
                               const QChartAxis* y, const QChartAxis* z) const override
        {
            ++calls;
            if (once) std::exchange(once, {})();
            QScatterSeries::collectPrimitives(seg, x, y, z);
        }
    } a, b;
    QChartWidget widget;
    QValueAxis x(&widget, Qt::AlignBottom), y(&widget, Qt::AlignLeft);
    x.setRange(-1, 1);
    y.setRange(-1, 1);
    QChartLayer layer(&x, &y, &widget);
    layer.addSeries(&a);
    layer.addSeries(&b);
    widget.setLayer(&layer);
    widget.show();
    QTRY_COMPARE(a.calls, 1);
    QCOMPARE(b.calls, 1);
    a.once = [&] {
        layer.invalidateSeries(&a);
        layer.invalidateSeries(&a);
        layer.invalidateSeries(&b);
        QVERIFY(!layer.ensureSceneCollected());
    };
    layer.invalidateSeries(&a);
    QTRY_COMPARE(a.calls, 3);
    QCOMPARE(b.calls, 2);
    widget.grab();
    QCOMPARE(a.calls, 3);
    QCOMPARE(b.calls, 2);
}

namespace {
template<class Widget>
class CustomWidget : public Widget
{
public:
    int paints = 0;
    void refresh() { this->scheduleRepaint(); }
protected:
    void onWheel(QWheelEvent* e) override { Widget::onWheel(e); }
    void drawExternalContent(QPainter& painter) override
    {
        Widget::drawExternalContent(painter);
        ++paints;
    }
};
}

void TestWidgetSmoke::widgetExtensions()
{
    CustomWidget<QChartWidget> flat;
    CustomWidget<QChartWidget3D> spatial;
    QVERIFY(flat.projection());
    QCOMPARE(spatial.projection(), spatial.projection3D());
    flat.show();
    spatial.show();
    QTRY_VERIFY(flat.paints && spatial.paints);
    const int a = flat.paints, b = spatial.paints;
    flat.refresh();
    spatial.refresh();
    QTRY_VERIFY(flat.paints > a && spatial.paints > b);
    WidgetAccess::resetDriveCounters(spatial);
    spatial.resize(300, 600);
    WidgetAccess::relayout(spatial);
    QVERIFY(WidgetAccess::plotAreaFitCount(spatial) > 0);
}
