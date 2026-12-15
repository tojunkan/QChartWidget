#include "test_object_teardown.h"
#include "lifecycle_helpers.h"

#include "QScatterSeries.h"
#include "../../../support/LayerAccess.h"
#include <memory>

using namespace lifecycle;
using namespace qchart_test;
using Points = QVector<QVector3D>;

// W01
void TestObjectTeardown::widgetOwnsLayerAndGrid()
{
    QLineSeries external;
    QPointer<QChartLayer> layerGuard;
    QPointer<QChartParameters> parametersGuard;
    QPointer<const QGridSeries> gridGuard;
    int layerDeaths = 0, parameterDeaths = 0, gridDeaths = 0;
    {
        QChartWidget widget;
        auto* layer = new QChartLayer(&widget);
        layerGuard = layer;
        layer->setGridVisible(true);
        gridGuard = LayerAccess::grid(*layer);
        QVERIFY(gridGuard);
        QVERIFY(!layer->findChild<QGridSeries*>());
        connect(layer, &QObject::destroyed, [&] { ++layerDeaths; });
        connect(layer->parameters(), &QObject::destroyed, [&] { ++parameterDeaths; });
        connect(gridGuard.data(), &QObject::destroyed, [&] { ++gridDeaths; });
        parametersGuard = const_cast<QChartParameters*>(layer->parameters());
        QVERIFY(layer->addSeries(&external));
        widget.setLayer(layer);
        QVERIFY(widget.layer() == layer);
    }
    QVERIFY(!layerGuard);
    QVERIFY(!parametersGuard);
    QVERIFY(!gridGuard);
    QCOMPARE(layerDeaths, 1);
    QCOMPARE(parameterDeaths, 1);
    QCOMPARE(gridDeaths, 1);
    QVERIFY(!external.parent());
    external.setColor(Qt::red);
}

// W02
void TestObjectTeardown::layerDestroyedBeforeWidget()
{
    QChartWidget widget;
    auto* a = new QChartLayer(&widget);
    auto* b = new QChartLayer(&widget);
    QLineSeries external;
    QPointer<QChartLayer> guardA(a);
    QPointer<QChartParameters> parametersA(const_cast<QChartParameters*>(a->parameters()));
    QVERIFY(a->addSeries(&external));
    widget.setLayer(a);

    delete a;
    QVERIFY(widget.layer() == nullptr);
    QVERIFY(!guardA);
    QVERIFY(!parametersA);
    QVERIFY(!external.parent());

    widget.setLayer(b);
    QVERIFY(widget.layer() == b);
    QVERIFY(b->addSeries(&external));
}

// W03
void TestObjectTeardown::layerDestroyedWithPendingPaint()
{
    QScatterSeries external;
    external.append(0., 0.);
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    QVERIFY(c.layer->addSeries(&external));
    auto* layer = c.layer;
    QPointer<QChartLayer> guard(layer);
    external.setColor(Qt::red);
    c.widget.update();
    delete layer;
    c.layer = nullptr;

    QVERIFY(c.widget.layer() == nullptr);
    QVERIFY(!guard);
    QVERIFY(!external.parent());
    processEvents(50);
    QVERIFY(!grabWidget(&c.widget).isNull());
}

// W06
void TestObjectTeardown::seriesDestroyedBeforeLayerCollect()
{
    Chart c;
    QVERIFY(c.attach());
    auto* series = makeLine();
    QVERIFY(c.layer->addSeries(series));
    delete series;
    QVERIFY(c.layer->seriesList().isEmpty());
    QVERIFY(firstFrame(c.widget));
    QVERIFY(!grabWidget(&c.widget).isNull());
}

// W07: the removed series' pixels must disappear while the other series stays.
void TestObjectTeardown::seriesDestroyedWithPendingPaint()
{
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    c.layer->setViewRect(QRectF(-3, -3, 6, 6));

    std::unique_ptr<QLineSeries> red(makeLine(nullptr, Qt::red, {{-2, -2, 0}, {2, 2, 0}}));
    auto* blue = makeLine(c.layer, Qt::blue, {{-2, 2, 0}, {2, -2, 0}});
    QVERIFY(c.layer->addSeries(red.get()));
    QVERIFY(c.layer->addSeries(blue));

    const QImage before = grabWidget(&c.widget);
    QVERIFY(!before.isNull());
    QVERIFY(coloredPixels(before, Qt::red) > 0);
    QVERIFY(coloredPixels(before, Qt::blue) > 0);

    red.reset();
    processEvents(50);
    const QImage after = grabWidget(&c.widget);
    QVERIFY(!after.isNull());
    QCOMPARE(coloredPixels(after, Qt::red), 0);
    QVERIFY(coloredPixels(after, Qt::blue) > 0);
    QVERIFY(c.layer->seriesList().contains(blue));
}

// W10 (CPU)
void TestObjectTeardown::projectionReplacedWithPendingPaint()
{
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    auto* line = makeLine(c.layer);
    QVERIFY(c.layer->addSeries(line));
    QVERIFY(!grabWidget(&c.widget).isNull());

    c.widget.update();
    c.widget.setProjection(std::make_unique<QPolarProjection>());
    auto* expected = c.widget.projection();
    QVERIFY(dynamic_cast<const QPolarProjection*>(expected));
    QVERIFY(c.layer->projection() == expected);
    QVERIFY(c.widget.parameters()->projection() == expected);
    processEvents(50);
    QVERIFY(!grabWidget(&c.widget).isNull());
}

// W12
void TestObjectTeardown::widget3DOwnsLayerAndGrid()
{
    QPointer<QChartLayer3D> layerGuard;
    QPointer<QChartParameters> parametersGuard;
    QPointer<const QGridSeries> gridGuard;
    int layerDeaths = 0, parameterDeaths = 0, gridDeaths = 0;
    {
        QChartWidget3D widget;
        auto* layer = new QChartLayer3D(&widget);
        layerGuard = layer;
        layer->setGridVisible(true);
        gridGuard = LayerAccess::grid(*layer);
        QVERIFY(gridGuard);
        QVERIFY(!layer->findChild<QGridSeries*>());
        connect(layer, &QObject::destroyed, [&] { ++layerDeaths; });
        connect(layer->parameters(), &QObject::destroyed, [&] { ++parameterDeaths; });
        connect(gridGuard.data(), &QObject::destroyed, [&] { ++gridDeaths; });
        parametersGuard = const_cast<QChartParameters*>(layer->parameters());
        widget.setLayer(layer);
        QVERIFY(widget.layer() == layer);
    }
    QVERIFY(!layerGuard);
    QVERIFY(!parametersGuard);
    QVERIFY(!gridGuard);
    QCOMPARE(layerDeaths, 1);
    QCOMPARE(parameterDeaths, 1);
    QCOMPARE(gridDeaths, 1);
}

// W13
void TestObjectTeardown::widget3DLayerDestroyedBeforeWidget()
{
    QChartWidget3D widget;
    auto* a = new QChartLayer3D(&widget);
    auto* b = new QChartLayer3D(&widget);
    QPointer<QChartLayer3D> guard(a);
    widget.setLayer(a);
    QVERIFY(widget.camera3D());

    delete a;
    QVERIFY(widget.layer() == nullptr);
    QVERIFY(!widget.camera3D());
    QVERIFY(!guard);
    widget.setLayer(b);
    QVERIFY(widget.layer() == b);
}

// W14
void TestObjectTeardown::widget3DSeriesDestroyedBeforeCollect()
{
    QChartWidget3D widget;
    auto* layer = new QChartLayer3D(&widget);
    auto* series = new QScatterSeries;
    series->append(0, 0, 0);
    QVERIFY(layer->addSeries(series));
    delete series;
    QVERIFY(layer->seriesList().isEmpty());
    widget.setLayer(layer);
    QVERIFY(firstFrame(widget));
    QVERIFY(!grabWidget(&widget).isNull());
}

// W29
void TestObjectTeardown::inactiveObjectsDestroyed()
{
    QChartWidget widget;
    auto* a = new QChartLayer(&widget);
    auto* b = new QChartLayer(&widget);
    QLineSeries shared;
    QPointer<QChartLayer> guardB(b);
    QPointer<QChartParameters> parametersB(const_cast<QChartParameters*>(b->parameters()));
    QVERIFY(a->addSeries(&shared));
    QVERIFY(b->addSeries(&shared));
    widget.setLayer(a);

    delete b;
    QVERIFY(widget.layer() == a);
    QVERIFY(!guardB);
    QVERIFY(!parametersB);
    QVERIFY(a->seriesList().contains(&shared));
    QVERIFY(!shared.parent());
}

// W30
void TestObjectTeardown::reparentWhileAttached()
{
    QChartWidget other;
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    auto* layer = c.layer;
    QPointer<QChartLayer> guard(layer);
    layer->setParent(&other);
    QVERIFY(layer->parent() == &other);

    QVERIFY(!grabWidget(&c.widget).isNull());
    processEvents(50);
    QVERIFY(c.widget.layer() == nullptr);
    QVERIFY(guard);
    QVERIFY(layer->parent() == &other);
}

// W31
void TestObjectTeardown::seriesMembership_data()
{
    QTest::addColumn<bool>("layerChild");
    QTest::newRow("external") << false;
    QTest::newRow("layer-child") << true;
}

void TestObjectTeardown::seriesMembership()
{
    QFETCH(bool, layerChild);
    Chart c;
    QVERIFY(c.attach());
    auto* series = new QScatterSeries(QStringLiteral("member"),
                                      layerChild ? static_cast<QObject*>(c.layer) : nullptr);
    series->append(0., 0.);
    const QPointer<QScatterSeries> guard(series);
    const auto parent = series->parent();

    QSignalSpy spy(c.layer, &QChartAbstractLayer::invalidated);
    QVERIFY(c.layer->addSeries(series));
    QCOMPARE(spy.count(), 1);
    QVERIFY(c.layer->addSeries(series));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(c.layer->seriesList(), QList<QChartAbstractSeries*>{series});

    c.layer->removeSeries(series);
    QVERIFY(guard);
    QCOMPARE(series->parent(), parent);
    QVERIFY(c.layer->seriesList().isEmpty());
    spy.clear();
    series->setColor(Qt::red);
    QCOMPARE(spy.count(), 0);

    if (!layerChild)
        delete series;
}

// W32
void TestObjectTeardown::externalSeriesSurvivesWidget()
{
    QLineSeries external;
    external.setPoints({{0, 0, 0}, {1, 1, 0}});
    {
        Chart c;
        QVERIFY(c.attach());
        QVERIFY(c.layer->addSeries(&external));
        QVERIFY(firstFrame(c.widget));
    }
    QVERIFY(!external.parent());
    QCOMPARE(external.count(), 2);
    external.setColor(Qt::red);
    QVERIFY(!external.points().isEmpty());
}

// W42
void TestObjectTeardown::destroySharedSeries_data()
{
    QTest::addColumn<bool>("seriesHasLayerParent");
    QTest::newRow("external") << false;
    QTest::newRow("parented") << true;
}

void TestObjectTeardown::destroySharedSeries()
{
    QFETCH(bool, seriesHasLayerParent);
    auto* w1 = new QChartWidget;
    auto* l1 = new QChartLayer(w1);
    auto* w2 = new QChartWidget;
    auto* l2 = new QChartLayer(w2);
    w1->setLayer(l1);
    w2->setLayer(l2);

    auto* shared = new QLineSeries;
    shared->setPoints({{0, 0, 0}, {1, 1, 0}});
    QPointer<QLineSeries> guard(shared);
    if (seriesHasLayerParent)
        shared->setParent(l1);
    auto* other = makeLine();
    QVERIFY(l1->addSeries(shared));
    QVERIFY(l2->addSeries(shared));
    QVERIFY(l2->addSeries(other));
    const QChartSegment held = shared->snapshot();
    QVERIFY(held.owner);

    if (seriesHasLayerParent) {
        delete l1;
        l1 = nullptr;
        QVERIFY(!guard);
        QVERIFY(w1->layer() == nullptr);
        QVERIFY(!l2->seriesList().contains(shared));
        QVERIFY(l2->seriesList().contains(other));
    } else {
        delete shared;
        QVERIFY(!guard);
        QVERIFY(l1->seriesList().isEmpty());
        QVERIFY(!l2->seriesList().contains(shared));
        QVERIFY(l2->seriesList().contains(other));
    }
    QVERIFY(!held.owner);

    delete w2;
    delete w1;
    delete other;
}

// W43
void TestObjectTeardown::closeOneConsumer()
{
    auto* w1 = new QChartWidget;
    auto* l1 = new QChartLayer(w1);
    w1->setLayer(l1);
    auto* w2 = new QChartWidget3D;
    auto* l2 = new QChartLayer3D(w2);
    w2->setLayer(l2);

    QLineSeries shared;
    shared.setPoints({{0, 0, 0}, {1, 1, 0}});
    QVERIFY(l1->addSeries(&shared));
    QVERIFY(l2->addSeries(&shared));
    delete w1;
    QVERIFY(l2->seriesList().contains(&shared));

    QSignalSpy spy(l2, &QChartAbstractLayer::invalidated);
    shared.setColor(Qt::red);
    QVERIFY(spy.count() >= 1);
    QVERIFY(l2->seriesList().contains(&shared));
    QVERIFY(shared.count() == 2);

    delete w2;
    QVERIFY(shared.count() == 2);
    shared.setColor(Qt::blue);
}

// W44
void TestObjectTeardown::destroyProviderContext_data()
{
    QTest::addColumn<QString>("timing");
    for (const char* timing : {"before-read", "cached", "during-fetch"})
        QTest::newRow(timing) << QString::fromLatin1(timing);
}

void TestObjectTeardown::destroyProviderContext()
{
    QFETCH(QString, timing);
    Chart c;
    QVERIFY(c.attach());
    QLineSeries line;
    QVERIFY(c.layer->addSeries(&line));

    auto* context = new QObject;
    QPointer<QObject> guard(context);
    if (timing == "during-fetch") {
        line.setDataProvider([context] {
            delete context;
            return Points{{0, 0, 0}, {1, 1, 0}};
        }, context);
        const auto snapshot = line.snapshot();
        QVERIFY(!guard);
        QVERIFY(!line.hasDataProvider());
        QVERIFY(line.points().isEmpty());
        QVERIFY(snapshot.owner == &line);
        QVERIFY(snapshot.prims.isEmpty());
        Q_UNUSED(snapshot);
    } else {
        line.setDataProvider([&] {
            return Points{{0, 0, 0}, {1, 1, 0}};
        }, context);
        if (timing == "cached")
            QCOMPARE(line.count(), 2);
        delete context;
        QVERIFY(!guard);
        QVERIFY(!line.hasDataProvider());
        QVERIFY(line.points().isEmpty());
    }

    QVERIFY(c.layer->seriesList().contains(&line));
    line.setPoints({{3, 4, 0}});
    QCOMPARE(line.count(), 1);
    QCOMPARE(line.points().first().x(), 3.0f);
}

// W45
void TestObjectTeardown::destroyParameterOwner_data()
{
    QTest::addColumn<QString>("owner");
    QTest::newRow("layer-parameters") << QStringLiteral("layer");
    QTest::newRow("widget-parameters") << QStringLiteral("widget");
}

void TestObjectTeardown::destroyParameterOwner()
{
    QFETCH(QString, owner);
    auto* w1 = new QChartWidget;
    auto* l1 = new QChartLayer(w1);
    auto* w2 = new QChartWidget;
    auto* l2 = new QChartLayer(w2);
    w1->setLayer(l1);
    w2->setLayer(l2);

    QLineSeries line;
    QPointer<QChartParameters> parameters;
    if (owner == "layer") {
        parameters = const_cast<QChartParameters*>(l1->parameters());
        line.setDataProvider([&] {
            return Points{{0, 0, 0}, {1, 1, 0}};
        }, parameters);
    } else {
        parameters = const_cast<QChartParameters*>(w1->parameters());
        line.setDataProvider([&] {
            return Points{{0, 0, 0}, {1, 1, 0}};
        }, parameters);
    }
    QVERIFY(l2->addSeries(&line));
    QCOMPARE(line.count(), 2);

    delete w1;
    QVERIFY(!parameters);
    QVERIFY(!line.hasDataProvider());
    QVERIFY(line.points().isEmpty());
    QVERIFY(l2->seriesList().contains(&line));

    delete w2;
    QVERIFY(line.count() == 0);
}

// W46
void TestObjectTeardown::destroyDuringCollection_data()
{
    QTest::addColumn<QString>("mode");
    QTest::newRow("delete-member") << QStringLiteral("member");
    QTest::newRow("provider-self") << QStringLiteral("provider");
}

void TestObjectTeardown::destroyDuringCollection()
{
    QFETCH(QString, mode);
    if (mode == "provider") {
        auto* self = new QLineSeries;
        QPointer<QLineSeries> guard(self);
        self->setDataProvider([self] {
            delete self;
            return Points{{0, 0, 0}};
        });
        const QChartSegment snapshot = self->snapshot();
        QVERIFY(!guard);
        QVERIFY(!snapshot.owner);
        return;
    }

    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));

    auto* victim = makePoint();
    QPointer<QScatterSeries> victimGuard(victim);
    auto* killer = new HookSeries;
    killer->append(1., 1.);
    killer->hook = [victim] { delete victim; };
    QVERIFY(c.layer->addSeries(killer));
    QVERIFY(c.layer->addSeries(victim));
    QVERIFY(!grabWidget(&c.widget).isNull());

    QVERIFY(!victimGuard);
    QVERIFY(c.layer->seriesList().contains(killer));
    QVERIFY(!c.layer->seriesList().contains(victim));
    delete killer;
}
