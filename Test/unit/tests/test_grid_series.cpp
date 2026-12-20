#include "test_grid_series.h"
#include "lifecycle/lifecycle_helpers.h"

#include "QCartesianProjection3D.h"
#include "QChartProjection3D.h"
#include "../../support/LayerAccess.h"

using namespace lifecycle;

namespace {

class NonIdentityCartesian3D final : public QCartesianProjection3D
{
public:
    bool isIdentityMapping() const override { return false; }
};

QVector<qreal> uniformTicks(qreal lo, qreal hi, int count)
{
    QVector<qreal> ticks;
    for (int i = 0; i < count; ++i)
        ticks.append(lo + (hi - lo) * i / (count - 1));
    return ticks;
}

} // namespace

void TestGridSeries::waitsForProjection()
{
    QChartWidget widget;
    auto* layer = new QChartLayer(&widget);
    auto* grid = qchart_test::LayerAccess::grid(*layer);
    QVERIFY(grid);
    QVERIFY(!layer->isGridVisible());
    QVERIFY(grid->snapshot().prims.isEmpty());

    widget.setLayer(layer);
    widget.setViewRect(QRectF(0, 0, 10, 10));
    publish(widget);
    layer->setGridVisible(true);
    QVERIFY(!grid->snapshot().prims.isEmpty());
}

void TestGridSeries::twoDimensionalFamilies()
{
    Chart c;
    QVERIFY(c.attach());
    c.layer->setViewRect(QRectF(0, 0, 10, 10));
    auto* grid = qchart_test::LayerAccess::grid(*c.layer);
    c.layer->setGridVisible(true);
    c.layer->setGridTickRule([](qreal, qreal, int dimension) {
        return dimension == 0 ? QVector<qreal>{0.0, 5.0}
                              : QVector<qreal>{2.0, 8.0};
    });

    const QChartSegment snapshot = grid->snapshot();
    QCOMPARE(snapshot.prims.size(), 4);
    for (const auto& primitive : snapshot.prims)
        QCOMPARE(primitive.type, QChartPrimitive::Type::Path);

    QCOMPARE(snapshot.prims[0].numVerts.first(), QVector3D(0, 2, 0));
    QCOMPARE(snapshot.prims[0].numVerts.last(), QVector3D(10, 2, 0));
    QCOMPARE(snapshot.prims[1].numVerts.first(), QVector3D(0, 8, 0));
    QCOMPARE(snapshot.prims[2].numVerts.first(), QVector3D(0, 0, 0));
    QCOMPARE(snapshot.prims[2].numVerts.last(), QVector3D(0, 10, 0));
    QCOMPARE(snapshot.prims[3].numVerts.first(), QVector3D(5, 0, 0));
    QCOMPARE(snapshot.prims[3].numVerts.last(), QVector3D(5, 10, 0));
}

void TestGridSeries::faceLineMidpoints()
{
    Chart3D c;
    QVERIFY(c.attach());
    c.widget.setViewCube(QCube(QVector3D(-2, -2, -2), QVector3D(6, 6, 6)));
    publish(c.widget);
    auto* grid = qchart_test::LayerAccess::grid(*c.layer);
    c.layer->setGridMode(QChartLayer3D::GridMode::FaceLine);
    c.layer->setGridVisible(true);

    const QChartSegment snapshot = grid->snapshot();
    QCOMPARE(snapshot.prims.size(), 2);
    const auto& face = snapshot.prims[0];
    QCOMPARE(face.type, QChartPrimitive::Type::Grid);
    QVERIFY(face.rows >= 2);
    QVERIFY(face.cols >= 2);
    QCOMPARE(face.numVerts.size(), face.rows * face.cols);
    for (const QVector3D& vertex : face.numVerts)
        QCOMPARE(vertex.z(), 2.0f);

    const auto& line = snapshot.prims[1];
    QCOMPARE(line.type, QChartPrimitive::Type::Path);
    QCOMPARE(line.numVerts.size(), 2);
    QCOMPARE(line.numVerts[0], QVector3D(2, 2, -2));
    QCOMPARE(line.numVerts[1], QVector3D(2, 2, 6));
}

void TestGridSeries::boxFallback()
{
    QChartWidget3D widget;
    auto* layer = new QChartLayer3D(&widget);
    widget.setProjection3D(std::make_unique<NonIdentityCartesian3D>());
    widget.setLayer(layer);
    widget.setViewCube(QCube(QVector3D(-2, -2, -2), QVector3D(6, 6, 6)));
    publish(widget);
    auto* grid = qchart_test::LayerAccess::grid(*layer);
    layer->setGridMode(QChartLayer3D::GridMode::Box);
    layer->setGridVisible(true);

    QCOMPARE(layer->gridMode(), QChartLayer3D::GridMode::Box);
    QCOMPARE(layer->effectiveGridMode(), QChartLayer3D::GridMode::FaceLine);
    QTest::ignoreMessage(QtWarningMsg,
                         "QGridSeries: Box requires identity mapping; falling back to FaceLine");
    const QChartSegment boxed = grid->snapshot();

    layer->setGridMode(QChartLayer3D::GridMode::FaceLine);
    const QChartSegment faceLine = grid->snapshot();
    QCOMPARE(boxed.prims.size(), faceLine.prims.size());
    for (int i = 0; i < boxed.prims.size(); ++i) {
        QCOMPARE(boxed.prims[i].type, faceLine.prims[i].type);
        QCOMPARE(boxed.prims[i].numVerts, faceLine.prims[i].numVerts);
        QCOMPARE(boxed.prims[i].rows, faceLine.prims[i].rows);
        QCOMPARE(boxed.prims[i].cols, faceLine.prims[i].cols);
    }
}

void TestGridSeries::latticeCount()
{
    Chart3D c;
    QVERIFY(c.attach());
    c.widget.setViewCube(QCube(QVector3D(0, 0, 0), QVector3D(10, 10, 10)));
    publish(c.widget);
    auto* grid = qchart_test::LayerAccess::grid(*c.layer);
    c.layer->setGridMode(QChartLayer3D::GridMode::Lattice);
    c.layer->setGridTickRule([](qreal lo, qreal hi, int dimension) {
        const int count = dimension == 0 ? 2 : dimension == 1 ? 3 : 4;
        return uniformTicks(lo, hi, count);
    });
    c.layer->setGridVisible(true);

    const QChartSegment snapshot = grid->snapshot();
    int curves = 0;
    for (const auto& primitive : snapshot.prims) {
        QCOMPARE(primitive.type, QChartPrimitive::Type::Path);
        ++curves;
    }
    QCOMPARE(curves, 26);
}
