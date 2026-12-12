#include "test_object_teardown.h"
#include "lifecycle_helpers.h"
#include "QChartAxes3D.h"

using namespace lifecycle;
using namespace qchart_test;

namespace {
void axisRows()
{
    QTest::addColumn<bool>("useX");
    QTest::newRow("x") << true;
    QTest::newRow("y") << false;
}

void loseAxis(Chart& c, bool useX)
{
    QPointer<QChartLayer> layer(c.layer);
    QPointer<QValueAxis> target(useX ? c.x : c.y);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("QChartWidget: axis.*destroyed while still registered/attached.*"));
    delete target.data();
    QVERIFY(!target && layer && c.widget.layer() == layer.data());
    QVERIFY(!(useX ? layer->axisX() : layer->axisY()));
    layer->ensureSceneCollected();
    QVERIFY(layer->scene().seriesSegments.isEmpty());
    QVERIFY(layer->scene().axisSegments.isEmpty());
    QVERIFY(c.widget.axes().isEmpty());
}

void recover(Chart& c)
{
    c.x = axis(&c.widget);
    c.y = axis(&c.widget, Qt::AlignLeft);
    c.layer = c.candidate();
    QVERIFY(c.attach());
    QVERIFY(c.canPan());
}

void deleteSeries(QScatterSeries* s)
{
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("QChartLayer: series.*destroyed while attached; removed from layer"));
    delete s;
}
} // namespace

// W01
void TestObjectTeardown::widgetOwnsLayerAndAxes()
{
    auto c = std::make_unique<Chart>();
    QPointer<QChartLayer> l(c->layer);
    QPointer<QValueAxis> x(c->x), y(c->y);
    QPointer<QScatterSeries> s(point(l));
    l->addSeries(s);
    QVERIFY(c->attach());
    QVERIFY(firstFrame(c->widget));
    QSignalSpy dl(l.data(), &QObject::destroyed), ds(s.data(), &QObject::destroyed);
    QSignalSpy dx(x.data(), &QObject::destroyed), dy(y.data(), &QObject::destroyed);
    c.reset();
    QVERIFY(!l && !x && !y && !s);
    QCOMPARE(dl.size(), 1);
    QCOMPARE(dx.size(), 1);
    QCOMPARE(dy.size(), 1);
    QCOMPARE(ds.size(), 1);
}

// W02
void TestObjectTeardown::layerDestroyedBeforeWidget()
{
    Chart c;
    QVERIFY(c.attach());
    QPointer<QChartLayer> old(c.layer);
    QPointer<QValueAxis> x(c.x), y(c.y);
    delete old.data();
    QVERIFY(!old && !c.widget.layer() && x && y);
    c.layer = c.candidate();
    QVERIFY(c.attach());
    QVERIFY(c.canPan());
}

// W03
void TestObjectTeardown::layerDestroyedWithPendingPaint()
{
    Chart c;
    QVERIFY(c.attach());
    QPointer<QChartLayer> inactive(c.candidate());
    QVERIFY(firstFrame(c.widget));
    c.widget.update();
    delete c.layer;
    QVERIFY(!c.widget.layer());
    processEvents(0);
    QVERIFY(!grabWidget(&c.widget).isNull());
    QVERIFY(inactive && !c.widget.layer());
    QVERIFY(c.widget.axes().isEmpty());
}

// W04, W05
void TestObjectTeardown::axisDestroyedBeforeLayerCollect_data() { axisRows(); }
void TestObjectTeardown::axisDestroyedBeforeLayerCollect()
{
    QFETCH(bool, useX);
    Chart c;
    QVERIFY(c.attach());
    loseAxis(c, useX);
}

void TestObjectTeardown::axisDestroyedBeforeWidgetRelayout_data() { axisRows(); }
void TestObjectTeardown::axisDestroyedBeforeWidgetRelayout()
{
    QFETCH(bool, useX);
    Chart c;
    c.layer->addSeries(point(c.layer));
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    QVERIFY(!c.layer->scene().seriesSegments.isEmpty());
    c.widget.update();
    loseAxis(c, useX);
    c.widget.resize(420, 320);
    QVERIFY(!grabWidget(&c.widget).isNull());
    recover(c);
}

// W06
void TestObjectTeardown::seriesDestroyedBeforeLayerCollect()
{
    Chart c;
    QPointer<QScatterSeries> s(point(nullptr));
    c.layer->addSeries(s);
    QCOMPARE(c.layer->seriesList().size(), 1);
    deleteSeries(s);
    QVERIFY(!s && c.layer->seriesList().isEmpty());
    c.layer->ensureSceneCollected();
    QVERIFY(c.layer->scene().seriesSegments.isEmpty());
}

// W07
void TestObjectTeardown::seriesDestroyedWithPendingPaint()
{
    Chart c;
    QVERIFY(c.attach());
    auto* keep = point(c.layer);
    auto* s = point(nullptr);
    c.layer->addSeries(keep);
    c.layer->addSeries(s);
    QVERIFY(firstFrame(c.widget));
    QCOMPARE(c.layer->scene().seriesSegments.size(), 2);
    s->append(1., 1.);
    deleteSeries(s);
    QCOMPARE(c.layer->seriesList().size(), 1);
    QVERIFY(c.layer->seriesList().first() == keep);
    processEvents(50);
    QCOMPARE(c.layer->scene().seriesSegments.size(), 1);
    QVERIFY(c.layer->scene().seriesSegments.first().owner == keep);
}

// W10
void TestObjectTeardown::projectionReplacedWithPendingPaint()
{
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    c.widget.update();
    auto next = std::make_unique<QPolarProjection>();
    auto* expected = next.get();
    c.widget.setProjection(std::move(next));
    processEvents(50);
    QVERIFY(c.layer->scene().projection == expected);
}

// W12
void TestObjectTeardown::widget3DOwnsLayerAndAxes()
{
    auto w = std::make_unique<QChartWidget3D>();
    QPointer<QChartLayer3D> l(w->layer3D());
    QVERIFY(l && w->layer() == l.data());
    QPointer<QChartAxis> x(l->axisX()), y(l->axisY()), z(l->axisZ());
    QVERIFY(x && y && z);
    QVERIFY(firstFrame(*w));
    QSignalSpy dl(l.data(), &QObject::destroyed), dx(x.data(), &QObject::destroyed);
    QSignalSpy dy(y.data(), &QObject::destroyed), dz(z.data(), &QObject::destroyed);
    w.reset();
    QVERIFY(!l && !x && !y && !z);
    QCOMPARE(dl.size(), 1);
    QCOMPARE(dx.size(), 1);
    QCOMPARE(dy.size(), 1);
    QCOMPARE(dz.size(), 1);
}

// W13
void TestObjectTeardown::widget3DLayerDestroyedBeforeWidget()
{
    QChartWidget3D w;
    QVERIFY(firstFrame(w));
    QPointer<QChartLayer3D> l(w.layer3D());
    QVERIFY(l && w.layer() == l.data());
    w.update();
    delete l.data();
    QVERIFY(!l && !w.layer());
    QVERIFY(!w.layer3D());
    processEvents(0);
    QVERIFY(!grabWidget(&w).isNull());
    auto* next = new QChartLayer3D(axis(&w), axis(&w, Qt::AlignLeft), axis(&w), &w);
    w.addLayer3D(next);
    QVERIFY(w.layer() == next && w.layer3D() == next);
}

// W14
void TestObjectTeardown::widget3DSeriesDestroyedBeforeCollect()
{
    QObject owner;
    QChartLayer3D l(axis(&owner), axis(&owner, Qt::AlignLeft), axis(&owner));
    l.setScene3DPlotArea(QRectF(0, 0, 400, 400));
    QPointer<QChartScatterSeries3D> s(new QChartScatterSeries3D("s"));
    s->append(0., 0., 0.);
    l.addSeries3D(s);
    QCOMPARE(l.series3DList().size(), 1);
    delete s.data();
    QVERIFY(!s);
    QVERIFY(l.series3DList().isEmpty());
    l.ensureSceneCollected();
    QVERIFY(l.scene().seriesSegments.isEmpty());
}

// W28
void TestObjectTeardown::axis3DDestroyed_data()
{
    QTest::addColumn<int>("dim");
    QTest::addColumn<bool>("pending");
    for (int i = 0; i < 3; ++i) {
        QTest::addRow("%c-before", 'x' + i) << i << false;
        QTest::addRow("%c-pending", 'x' + i) << i << true;
    }
}

void TestObjectTeardown::axis3DDestroyed()
{
    QFETCH(int, dim);
    QFETCH(bool, pending);
    QChartWidget3D w;
    QPointer<QChartLayer3D> l(w.layer3D());
    QVERIFY(l && w.layer() == l.data());
    auto selected = [&]() { return dim == 0 ? l->axisX() : dim == 1 ? l->axisY() : l->axisZ(); };
    QPointer<QChartAxis> target(selected());
    QVERIFY(target && l->axes3D()->axis(dim).axis == target.data());
    if (pending) {
        QVERIFY(firstFrame(w));
        w.update();
    }
    delete target.data();
    QVERIFY(!target && l);
    const bool layerCleared = !selected();
    const bool helperCleared = !l->axes3D()->axis(dim).axis;
    QVERIFY2(layerCleared && helperCleared,
             qPrintable(QString("layerCleared=%1 helperCleared=%2").arg(layerCleared).arg(helperCleared)));
    QVERIFY(firstFrame(w));
    QVERIFY(l->scene().axisSegments.isEmpty() && l->scene().seriesSegments.isEmpty());
    auto* next = new QChartLayer3D(axis(&w), axis(&w, Qt::AlignLeft), axis(&w), &w);
    w.addLayer3D(next);
    QVERIFY(w.layer() == next && w.layer3D() == next);
}

// W29
void TestObjectTeardown::inactiveObjectsDestroyed_data()
{
    QTest::addColumn<int>("kind");
    QTest::newRow("layer") << 0;
    QTest::newRow("private-axis") << 1;
    QTest::newRow("shared-axis") << 2;
}

void TestObjectTeardown::inactiveObjectsDestroyed()
{
    QFETCH(int, kind);
    Chart c;
    QVERIFY(c.attach());
    auto* y = axis(&c.widget, Qt::AlignRight);
    auto* other = new QChartLayer(c.x, y, &c.widget);
    if (kind == 2) {
        loseAxis(c, true);
        QVERIFY(!other->axisX());
        return;
    }
    if (kind == 0) delete other;
    else delete y;
    QVERIFY(c.widget.layer() == c.layer && c.canPan());
}

// W30
void TestObjectTeardown::reparentWhileAttached_data()
{
    QTest::addColumn<bool>("moveAxis");
    QTest::newRow("axis") << true;
    QTest::newRow("layer") << false;
}

void TestObjectTeardown::reparentWhileAttached()
{
    QFETCH(bool, moveAxis);
    QChartWidget other;
    Chart c;
    QVERIFY(c.attach());
    QPointer<QObject> obj;
    if (moveAxis) obj = c.x;
    else obj = c.layer;
    obj->setParent(&other);
    QVERIFY(firstFrame(c.widget));
    QVERIFY(obj && obj->parent() == &other);
    QVERIFY(!c.widget.layer() && c.widget.axes().isEmpty());
}

// W31
void TestObjectTeardown::seriesMembership_data()
{
    QTest::addColumn<bool>("owned");
    QTest::newRow("child") << true;
    QTest::newRow("external") << false;
}

void TestObjectTeardown::seriesMembership()
{
    QFETCH(bool, owned);
    QObject external;
    Chart c;
    QVERIFY(c.attach());
    QObject* parent = owned ? static_cast<QObject*>(c.layer) : &external;
    QPointer<QScatterSeries> s(point(parent));
    c.layer->addSeries(s);
    c.layer->addSeries(s);
    QCOMPARE(c.layer->seriesList().size(), 1);
    c.layer->ensureSceneCollected();
    c.layer->removeSeries(s);
    c.layer->removeSeries(s);
    QVERIFY(s && s->parent() == parent);
    QVERIFY(c.layer->seriesList().isEmpty());
    c.layer->ensureSceneCollected();
    QVERIFY(c.layer->scene().seriesSegments.isEmpty());
    s->append(1., 2.);
    QVERIFY(!c.layer->ensureSceneCollected());
}

// W32
void TestObjectTeardown::externalSeriesSurvivesWidget()
{
    QScatterSeries s("external");
    QPointer<QScatterSeries> guard(&s);
    QPointer<QChartLayer> old;
    {
        Chart c;
        old = c.layer;
        QVERIFY(c.attach());
        c.layer->addSeries(&s);
        QVERIFY(firstFrame(c.widget));
    }
    QVERIFY(guard && !old && !s.parent());
    s.append(1., 2.);
    QCOMPARE(s.count(), 1);
}
