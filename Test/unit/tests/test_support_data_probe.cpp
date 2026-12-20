// test_support_data_probe.cpp —— support 自测：数据/探针渲染器
#include "test_support_data_probe.h"

#include <QtTest>
#include <QImage>
#include <cmath>

#include "Assertions.h"
#include "DataGenerators.h"
#include "QChartWidget.h"
#include "QLineSeries.h"
#include "WidgetAccess.h"
#include "LayerAccess.h"
#include "ProbeRenderer.h"

using namespace qchart_test;

void TestSupportDataProbe::dataGenerators()
{
    const QVector<QDataPoint> sine = sineWave(5, 0.0, 1.0, 1.0, 1.0);
    QCOMPARE(sine.size(), 5);
    QVERIFY(near(sine.first().x().toDouble(), 0.0));
    QVERIFY(near(sine.last().x().toDouble(), 1.0));

    const QVector<QDataPoint> withNaN = lineWithNaN(9, 0.0, 1.0);
    QCOMPARE(withNaN.size(), 9);
    QVERIFY(std::isnan(withNaN.at(3).y().toDouble()));
    QVERIFY(std::isnan(withNaN.at(6).y().toDouble()));

    const QVector<QDataPoint> a = scatterCloud(10, 0.0, 1.0, 0.0, 1.0, 7);
    const QVector<QDataPoint> b = scatterCloud(10, 0.0, 1.0, 0.0, 1.0, 7);
    QCOMPARE(a.size(), b.size());
    for (int i = 0; i < a.size(); ++i) {
        QCOMPARE(a.at(i).x().toDouble(), b.at(i).x().toDouble());
        QCOMPARE(a.at(i).y().toDouble(), b.at(i).y().toDouble());
    }

    QCOMPARE(sphericalCloud(100, 2.0).size(), 100);

    const QVector<QDataPoint3D> surface = surfaceGrid(
        3, 4, -1.0, 1.0, -1.0, 1.0,
        [](qreal u, qreal v) { return u + v; });
    QCOMPARE(surface.size(), 12);
    QVERIFY(near(surface.first().z().toDouble(), -2.0));
    QVERIFY(near(surface.last().z().toDouble(), 2.0));
}

void TestSupportDataProbe::probeRenderer()
{
    QChartWidget widget;
    widget.resize(200, 200);
    auto* layer = new QChartLayer(&widget);
    widget.setLayer(layer);
    widget.show();
    QTRY_COMPARE(widget.layer(), layer);
    QLineSeries line;
    line.setPoints({{1, 1, 0}, {8, 8, 0}});
    QVERIFY(layer->addSeries(&line));
    auto scene = LayerAccess::collect(*layer);
    QCOMPARE(scene.batches.size(), 1);
    ProbePainterRenderer renderer;
    QImage image(200, 200, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    renderer.render(scene, &image);
    QCOMPARE(renderer.transformCount(), 1);
    QCOMPARE(renderer.cullCount(), 1);
    QCOMPARE(renderer.drawPrimitivesCount(), 1);
    QCOMPARE(renderer.drawLabelsCount(), 1);
}
