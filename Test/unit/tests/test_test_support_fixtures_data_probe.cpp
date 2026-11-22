// test_test_support_fixtures_data_probe.cpp —— support 自测：夹具/数据/探针渲染器
#include "test_test_support_fixtures_data_probe.h"

#include <QtTest>
#include <QImage>
#include <cmath>

#include "Assertions.h"
#include "DataGenerators.h"
#include "Events.h"
#include "Fixtures.h"
#include "ProbeRenderer.h"

using namespace qchart_test;

void TestSupportFixturesDataProbe::primBuilders()
{
    const QChartPrimitive point = Prim::point(QVector3D(1, 2, 3), Qt::red, 2.0f);
    QCOMPARE(int(point.type), int(QChartPrimitive::Type::Point));
    QCOMPARE(point.numA, QVector3D(1, 2, 3));
    QCOMPARE(point.color, QColor(Qt::red));
    QCOMPARE(point.markerSize, 2.0f);

    const QChartPrimitive path = Prim::path({QVector3D(0, 0, 0), QVector3D(1, 1, 0)},
                                            Qt::blue, 2.5f);
    QCOMPARE(int(path.type), int(QChartPrimitive::Type::Path));
    QCOMPARE(path.numVerts.size(), 2);
    QCOMPARE(path.color, QColor(Qt::blue));
    QCOMPARE(path.penWidth, 2.5f);

    const QChartPrimitive rect = Prim::rect(QRectF(0, 0, 10, 5), Qt::green);
    QCOMPARE(int(rect.type), int(QChartPrimitive::Type::Rect));
    QCOMPARE(rect.numRect, QRectF(0, 0, 10, 5));
    QCOMPARE(rect.fillColor, QColor(Qt::green));
    QCOMPARE(rect.color, QColor(Qt::green));

    QVector<QVector3D> verts(9, QVector3D(0, 0, 0));
    const QChartPrimitive grid = Prim::grid(verts, 3, 3, Qt::yellow);
    QCOMPARE(int(grid.type), int(QChartPrimitive::Type::Grid));
    QCOMPARE(grid.rows, 3);
    QCOMPARE(grid.cols, 3);
    QCOMPARE(grid.numVerts.size(), 9);
    QCOMPARE(grid.fillColor, QColor(Qt::yellow));
}

void TestSupportFixturesDataProbe::layer2DFixture()
{
    Layer2DFixture fixture;
    QCOMPARE(fixture.axisX.min(), -10.0);
    QCOMPARE(fixture.axisX.max(), 10.0);
    QCOMPARE(fixture.axisX.tickCount(), 5);

    fixture.collectAxis();
    QVERIFY(!fixture.scene().axisSegments.isEmpty());

    const QImage image = fixture.renderCpu(QSize(200, 150));
    QCOMPARE(image.size(), QSize(200, 150));

    const QPointF pixel = fixture.projectToPixel(QVector3D(0, 0, 0));
    QVERIFY(std::isfinite(pixel.x()) && std::isfinite(pixel.y()));
}

void TestSupportFixturesDataProbe::layer3DFixture()
{
    Layer3DFixture fixture;
    QCOMPARE(fixture.axisX.min(), -3.0);
    QCOMPARE(fixture.axisX.max(), 3.0);

    fixture.collectAxis();
    QVERIFY(!fixture.scene().axisSegments.isEmpty());

    const QImage image = fixture.renderCpu(QSize(200, 150));
    QCOMPARE(image.size(), QSize(200, 150));

    const QPointF pixel = fixture.worldToPixel(QVector3D(0, 0, 0));
    QVERIFY(std::isfinite(pixel.x()) && std::isfinite(pixel.y()));
}

void TestSupportFixturesDataProbe::widgetFixtures()
{
    // QChartAbstractWidget 有 minimumSize(200,150)，请求更小的尺寸会被平台/控件钳制。
    WidgetFixture widget2D(QSize(200, 150));
    QCOMPARE(widget2D.chartWidget()->size(), QSize(200, 150));
    widget2D.chartWidget()->show();
    processEvents(50);

    const QImage image2D = widget2D.grab();
    const qreal dpr = widget2D.chartWidget()->devicePixelRatioF();
    QVERIFY(!image2D.isNull());
    QCOMPARE(image2D.size(),
             QSize(qRound(widget2D.chartWidget()->width() * dpr),
                   qRound(widget2D.chartWidget()->height() * dpr)));

    Widget3DFixture widget3D(QSize(200, 150));
    widget3D.chartWidget3D()->show();
    processEvents(50);
    QVERIFY(!widget3D.grab().isNull());
}

void TestSupportFixturesDataProbe::sceneFixture()
{
    SceneFixture fixture;
    const int axis = fixture.addAxisSegment();
    const int series = fixture.addSeriesSegment();
    QCOMPARE(axis, 0);
    QCOMPARE(series, 0);

    fixture.axisSegment(axis).prims.append(
        Prim::path({QVector3D(-10, 0, 0), QVector3D(10, 0, 0)}, Qt::black));
    fixture.seriesSegment(series).prims.append(
        Prim::path({QVector3D(-5, -5, 0), QVector3D(5, 5, 0)}, Qt::red));

    const QImage image = fixture.renderCpu(QSize(200, 200));
    QCOMPARE(image.size(), QSize(200, 200));
    QVERIFY(!image.isNull());
}

void TestSupportFixturesDataProbe::dataGenerators()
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

void TestSupportFixturesDataProbe::probeRenderer()
{
    SceneFixture fixture;
    const int index = fixture.addAxisSegment();
    fixture.axisSegment(index).prims.append(
        Prim::path({QVector3D(-10, 0, 0), QVector3D(10, 0, 0)}, Qt::black));

    ProbePainterRenderer renderer;
    renderer.runTransform(fixture.chartScene());
    QCOMPARE(renderer.transformCount(), 1);
    QVERIFY(fixture.axisSegment(index).cartValid);

    renderer.runCull(fixture.chartScene());
    QCOMPARE(renderer.cullCount(), 1);

    QImage image(200, 200, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    renderer.runDrawPrimitives(fixture.chartScene(), &image);
    QCOMPARE(renderer.drawPrimitivesCount(), 1);

    renderer.runDrawLabels(fixture.chartScene(), &image);
    QCOMPARE(renderer.drawLabelsCount(), 1);
}
