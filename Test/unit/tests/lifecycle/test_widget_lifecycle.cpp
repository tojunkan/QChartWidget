#include "test_widget_lifecycle.h"
#include "lifecycle_helpers.h"
#include "../../../support/LayerAccess.h"

#include <thread>

using namespace lifecycle;
using namespace qchart_test;
using Points = QVector<QVector3D>;

namespace {

class Only2DLine final : public QLineSeries
{
public:
    Only2DLine() : QLineSeries(QStringLiteral("only2d")) {}
    bool supportsDimension(ChartDimension d) const override
    {
        return d == ChartDimension::D2;
    }
};

void expectAttachRejected()
{
    QTest::ignoreMessage(QtWarningMsg, "Cannot attach incompatible layer");
}

} // namespace

// W08
void TestWidgetLifecycle::rejectParentlessLayer_data()
{
    QTest::addColumn<bool>("foreign");
    QTest::newRow("no-parent") << false;
    QTest::newRow("other-widget") << true;
}

void TestWidgetLifecycle::rejectParentlessLayer()
{
    QFETCH(bool, foreign);
    QChartWidget other;
    Chart c;
    QVERIFY(c.attach());
    auto* candidate = new QChartLayer(foreign ? &other : nullptr);
    const QPointer<QChartLayer> guard(candidate);
    const auto window = c.layer->viewRect();
    const auto widgetWindow = c.widget.parameters()->viewRect();

    expectAttachRejected();
    c.widget.setLayer(candidate);

    QVERIFY(c.widget.layer() == c.layer);
    QVERIFY(guard);
    QCOMPARE(candidate->parent(), foreign ? static_cast<QObject*>(&other) : nullptr);
    QCOMPARE(c.layer->viewRect(), window);
    QCOMPARE(c.widget.parameters()->viewRect(), widgetWindow);
    if (!foreign)
        delete candidate;
}

// W09
void TestWidgetLifecycle::layerReplacementDisconnectsOldView()
{
    Chart c;
    QVERIFY(c.attach());
    c.layer->setViewRect(QRectF(0, 0, 10, 10));

    auto* layerB = c.candidate();
    layerB->setViewRect(QRectF(100, 100, 20, 20));
    c.widget.setLayer(layerB);

    // setLayer returns void; the intended result is the active replacement.
    QVERIFY(c.widget.layer() == layerB);
    QCOMPARE(c.widget.parameters()->viewRect(), QRectF(100, 100, 20, 20));
    QCOMPARE(c.layer->parameters()->viewRect(), QRectF(0, 0, 10, 10));
    QVERIFY(!c.layer->projection());
    QVERIFY(!c.layer->parameters()->projection());

    c.layer->setViewRect(QRectF(1, 2, 3, 4));
    processEvents(0);
    QCOMPARE(c.widget.parameters()->viewRect(), QRectF(100, 100, 20, 20));
    QCOMPARE(c.layer->parameters()->viewRect(), QRectF(1, 2, 3, 4));
}

// W19
void TestWidgetLifecycle::attachOnce()
{
    Chart c;
    QVERIFY(c.widget.layer() == nullptr);
    QVERIFY(c.attach());
    c.layer->setViewRect(QRectF(-3, -4, 6, 8));

    QSignalSpy viewSpy(const_cast<QChartParameters*>(c.widget.parameters()),
                       &QChartParameters::viewChanged);
    QSignalSpy layerSpy(c.layer, &QChartAbstractLayer::invalidated);
    c.widget.setLayer(c.layer);

    QCOMPARE(viewSpy.count(), 0);
    QCOMPARE(layerSpy.count(), 0);
    QCOMPARE(c.widget.layer(), c.layer);
    QCOMPARE(c.layer->viewRect(), QRectF(-3, -4, 6, 8));

    // A repeated selection must not double the camera forwarding connections.
    viewSpy.clear();
    c.layer->setViewRect(QRectF(-5, -5, 10, 10));
    processEvents(0);
    QCOMPARE(viewSpy.count(), 1);
    QCOMPARE(c.layer->viewRect(), QRectF(-5, -5, 10, 10));
}

// W20
void TestWidgetLifecycle::unsetKeepsChildren()
{
    Chart c;
    QVERIFY(c.attach());
    c.layer->setViewRect(QRectF(0, 0, 10, 10));
    auto* series = makePoint(c.layer);
    QVERIFY(c.layer->addSeries(series));

    QSignalSpy viewSpy(const_cast<QChartParameters*>(c.widget.parameters()),
                       &QChartParameters::viewChanged);
    c.widget.update();
    c.widget.unsetLayer();
    c.widget.unsetLayer();

    QVERIFY(c.widget.layer() == nullptr);
    QVERIFY(c.layer);
    QVERIFY(c.layer->seriesList().contains(series));
    QCOMPARE(c.layer->viewRect(), QRectF(0, 0, 10, 10));
    QCOMPARE(c.layer->parameters()->viewRect(), QRectF(0, 0, 10, 10));
    QVERIFY(!c.layer->parameters()->projection());
    QVERIFY(!c.layer->parameters()->plotArea().isValid());
    QVERIFY(!c.layer->parameters()->dataBounds().isValid());

    viewSpy.clear();
    c.layer->setViewRect(QRectF(1, 1, 2, 2));
    processEvents(50);
    QCOMPARE(viewSpy.count(), 0);
    QCOMPARE(c.layer->viewRect(), QRectF(1, 1, 2, 2));
}

// W22
void TestWidgetLifecycle::rejectNullArguments_data()
{
    QTest::addColumn<QString>("action");
    QTest::newRow("setLayer") << QStringLiteral("setLayer");
    QTest::newRow("addSeries") << QStringLiteral("addSeries");
}

void TestWidgetLifecycle::rejectNullArguments()
{
    QFETCH(QString, action);
    Chart c;
    QVERIFY(c.attach());
    c.layer->setViewRect(QRectF(2, 3, 4, 5));
    const auto before = c.widget.parameters()->viewRect();
    const int count = c.layer->seriesList().size();

    if (action == "setLayer") {
        c.widget.setLayer(nullptr);
    } else {
        QVERIFY(!c.layer->addSeries(nullptr));
    }

    QVERIFY(c.widget.layer() == c.layer);
    QCOMPARE(c.layer->seriesList().size(), count);
    QCOMPARE(c.widget.parameters()->viewRect(), before);
}

// W23
void TestWidgetLifecycle::rejectIncompatibleLayer_data()
{
    QTest::addColumn<bool>("target3D");
    QTest::newRow("3d-into-2d") << false;
    QTest::newRow("2d-into-3d") << true;
}

void TestWidgetLifecycle::rejectIncompatibleLayer()
{
    QFETCH(bool, target3D);
    auto check = [](auto& chart, QChartAbstractLayer* candidate) {
        // Isolate dimension from ownership. W08 covers a foreign parent.
        candidate->setParent(&chart.widget);
        QVERIFY(chart.attach());
        const auto* mapping = chart.layer->projection();
        const auto before = chart.layer->seriesList();
        QSignalSpy changes(chart.widget.parameters(), &QChartParameters::viewChanged);
        expectAttachRejected();
        chart.widget.setLayer(candidate);
        QVERIFY(chart.widget.layer() == chart.layer);
        QVERIFY(candidate->parent() == &chart.widget);
        QVERIFY(!candidate->projection());
        QCOMPARE(chart.layer->projection(), mapping);
        QCOMPARE(chart.layer->seriesList(), before);
        QCOMPARE(changes.count(), 0);
    };
    if (target3D) {
        Chart3D chart;
        const auto box = chart.layer->viewCube();
        check(chart, new QChartLayer(nullptr));
        QVERIFY(chart.widget.viewCube() == box);
    } else {
        Chart chart;
        const auto rect = chart.layer->viewRect();
        check(chart, new QChartLayer3D(nullptr));
        QCOMPARE(chart.widget.viewRect(), rect);
    }
}

// W24
void TestWidgetLifecycle::rejectIncompatibleSeries()
{
    QChartWidget map;
    auto* flat = new QChartLayer(&map);
    QChartWidget3D globe;
    auto* sphere = new QChartLayer3D(&globe);

    QChartSurfaceSeries surface;
    QVERIFY(sphere->addSeries(&surface));
    QVERIFY(!flat->addSeries(&surface));
    QVERIFY(!flat->seriesList().contains(&surface));
    QVERIFY(sphere->seriesList().contains(&surface));

    Only2DLine only2d;
    int reads = 0;
    only2d.setDataProvider([&] {
        ++reads;
        return Points{{0, 0, 0}, {1, 1, 0}};
    });
    QVERIFY(!sphere->addSeries(&only2d));
    QVERIFY(!sphere->seriesList().contains(&only2d));
    QCOMPARE(reads, 0);

    QSignalSpy flatSpy(flat, &QChartAbstractLayer::invalidated);
    QSignalSpy sphereSpy(sphere, &QChartAbstractLayer::invalidated);
    QVERIFY(flat->addSeries(&only2d));
    QCOMPARE(reads, 0);
    flatSpy.clear();
    sphereSpy.clear();

    only2d.setColor(Qt::red);
    QCOMPARE(flatSpy.count(), 1);
    QCOMPARE(sphereSpy.count(), 0);
}

// W25
void TestWidgetLifecycle::rejectInvalidWindow_data()
{
    QTest::addColumn<bool>("invalid");
    QTest::newRow("empty-initial-window") << true;
    QTest::newRow("deferred-layout") << false;
}

void TestWidgetLifecycle::rejectInvalidWindow()
{
    QFETCH(bool, invalid);
    Chart c;
    if (invalid) {
        c.widget.setProjection(std::make_unique<InvalidWindowProjection>());
        expectAttachRejected();
        c.widget.setLayer(c.layer);
        QVERIFY(c.widget.layer() != c.layer);
        QVERIFY(!c.layer->projection());
        return;
    }

    QVERIFY(!c.widget.plotArea().isValid());
    c.widget.setLayer(c.layer);
    QVERIFY(c.widget.layer() == c.layer);
    QVERIFY(firstFrame(c.widget));
    QVERIFY(c.widget.plotArea().isValid());
}

// W26
void TestWidgetLifecycle::rejectStructuralReentry_data()
{
    QTest::addColumn<QString>("action");
    for (const char* action : {"swap", "unset", "add", "remove", "clear"})
        QTest::newRow(action) << QString::fromLatin1(action);
}

void TestWidgetLifecycle::rejectStructuralReentry()
{
    QFETCH(QString, action);
    QScatterSeries extra; // declared before the chart so it outlives the layer
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));

    auto* series = new HookSeries;
    series->append(0., 0.);
    auto* other = c.candidate();
    auto* layer = c.layer;
    bool fired = false;
    bool added = true;
    series->hook = [&] {
        if (fired) return;
        fired = true;
        if (action == "swap") {
            c.widget.setLayer(other);
        } else if (action == "unset") {
            c.widget.unsetLayer();
        } else if (action == "add") {
            added = layer->addSeries(&extra);
        } else if (action == "remove") {
            layer->removeSeries(series);
        } else if (action == "clear") {
            layer->clearSeries();
        }
    };
    QVERIFY(layer->addSeries(series));
    const QImage frame = grabWidget(&c.widget);
    QVERIFY(!frame.isNull());
    QVERIFY(fired);

    if (action == "swap" || action == "unset")
        QVERIFY(c.widget.layer() == layer);
    QVERIFY(layer->seriesList().contains(series));
    if (action == "add") {
        QVERIFY(!added);
        QVERIFY(!layer->seriesList().contains(&extra));
    }

    // A normal invalidation after the frame must still be consumed.
    const int before = series->collects;
    series->setColor(Qt::red);
    QVERIFY(!grabWidget(&c.widget).isNull());
    QVERIFY(series->collects > before);
    delete series;
}

// W27
void TestWidgetLifecycle::ignoreStaleCallback()
{
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    auto* b = c.candidate();
    auto* a = c.layer;
    QChartParameters* parametersA = const_cast<QChartParameters*>(a->parameters());

    QSignalSpy widgetViewSpy(const_cast<QChartParameters*>(c.widget.parameters()),
                             &QChartParameters::viewChanged);

    // The connection established for A is queued to the widget thread. Switch
    // A -> B -> A before delivering it; the old environment must not forward a
    // view change into the new attachment.
    std::thread sender([parametersA] { parametersA->viewChanged(); });
    sender.join();
    c.widget.setLayer(b);
    QVERIFY(c.widget.layer() == b);
    c.widget.setLayer(a);
    QVERIFY(c.widget.layer() == a);

    widgetViewSpy.clear();
    processEvents(50);
    QCOMPARE(widgetViewSpy.count(), 0);

    // The new attachment still forwards real camera changes.
    a->setViewRect(QRectF(8, -10, 20, 20));
    QVERIFY(widgetViewSpy.count() >= 1);
    QCOMPARE(c.widget.parameters()->viewRect(), QRectF(8, -10, 20, 20));
}

// W34
void TestWidgetLifecycle::emptyWidget_data()
{
    QTest::addColumn<bool>("is3d");
    QTest::newRow("2d") << false;
    QTest::newRow("3d") << true;
}

void TestWidgetLifecycle::emptyWidget()
{
    QFETCH(bool, is3d);
    if (!is3d) {
        QChartWidget widget;
        QVERIFY(!widget.layer());
        QVERIFY(!widget.parameters()->viewRect().isValid());
        QVERIFY(!widget.parameters()->dataBounds().isValid());
        QVERIFY(widget.projection());
        QVERIFY(firstFrame(widget));
        QVERIFY(widget.plotArea().isValid());
        QVERIFY(!widget.layer());
    } else {
        QChartWidget3D widget;
        QVERIFY(!widget.layer());
        QVERIFY(!widget.parameters()->viewRect().isValid());
        QVERIFY(!widget.parameters()->viewCube().isValid());
        QVERIFY(!widget.parameters()->dataBounds3D().isValid());
        QVERIFY(widget.projection());
        QVERIFY(firstFrame(widget));
        QVERIFY(widget.plotArea().isValid());
        QVERIFY(!widget.layer());
    }
}

// W36
void TestWidgetLifecycle::rejectProjection()
{
    auto acceptsCartesian = [](const QChartAbstractProjection& projection) {
        return dynamic_cast<const QCartesianProjection*>(&projection) != nullptr;
    };

    {
        QChartWidget widget;
        widget.setProjection(std::make_unique<QPolarProjection>());
        auto* layer = new SelectiveLayer(&widget);
        layer->predicate = acceptsCartesian;

        expectAttachRejected();
        widget.setLayer(layer);

        QVERIFY(widget.layer() == nullptr);
        QVERIFY(dynamic_cast<const QPolarProjection*>(widget.projection()));
        QVERIFY(layer->parent() == &widget);
    }

    {
        Chart c;
        auto* layer = new SelectiveLayer(&c.widget);
        layer->predicate = acceptsCartesian;
        c.layer = layer;
        QVERIFY(c.attach());
        const auto oldProjection = c.widget.projection();
        QVERIFY(c.widget.parameters()->projection() == oldProjection);

        QSignalSpy projectionSpy(&c.widget, &QChartAbstractWidget::projectionChanged);
        c.widget.setProjection(std::make_unique<QPolarProjection>());

        QVERIFY(c.widget.projection() == oldProjection);
        QVERIFY(c.layer->projection() == oldProjection);
        QCOMPARE(projectionSpy.count(), 0);
        QVERIFY(c.widget.layer() == c.layer);
    }
}

// W37
void TestWidgetLifecycle::parameterScope()
{
    QChartWidget widget;
    auto* a = new QChartLayer(&widget);
    auto* b = new QChartLayer(&widget);
    QVERIFY(firstFrame(widget));

    a->setViewRect(QRectF(-1, -2, 3, 4));
    b->setViewRect(QRectF(-5, -6, 7, 8));
    widget.setLayer(a);

    QCOMPARE(widget.parameters()->viewRect(), QRectF(-1, -2, 3, 4));
    QCOMPARE(a->parameters()->viewRect(), QRectF(-1, -2, 3, 4));
    QCOMPARE(b->parameters()->viewRect(), QRectF(-5, -6, 7, 8));
    QVERIFY(a->parameters()->projection() == widget.projection());
    QVERIFY(a->parameters()->plotArea().isValid());
    QVERIFY(a->parameters()->dataBounds().isValid());
    QVERIFY(!b->parameters()->projection());
    QVERIFY(!b->parameters()->plotArea().isValid());
    QVERIFY(!b->parameters()->dataBounds().isValid());

    widget.setLayer(b);
    QCOMPARE(widget.parameters()->viewRect(), QRectF(-5, -6, 7, 8));
    QCOMPARE(a->parameters()->viewRect(), QRectF(-1, -2, 3, 4));
    QCOMPARE(b->parameters()->viewRect(), QRectF(-5, -6, 7, 8));
    QVERIFY(!a->parameters()->projection());
    QVERIFY(!a->parameters()->plotArea().isValid());
    QVERIFY(!a->parameters()->dataBounds().isValid());

    widget.unsetLayer();
    QVERIFY(!widget.parameters()->viewRect().isValid());
    QVERIFY(!widget.parameters()->dataBounds().isValid());
    QVERIFY(widget.parameters()->plotArea().isValid());
    QCOMPARE(a->parameters()->viewRect(), QRectF(-1, -2, 3, 4));
    QCOMPARE(b->parameters()->viewRect(), QRectF(-5, -6, 7, 8));
    QVERIFY(!b->parameters()->projection());
    QVERIFY(!b->parameters()->dataBounds().isValid());

    widget.setLayer(a);
    QCOMPARE(widget.parameters()->viewRect(), QRectF(-1, -2, 3, 4));
    QVERIFY(a->parameters()->projection() == widget.projection());
    QVERIFY(a->parameters()->plotArea().isValid());
    QVERIFY(a->parameters()->dataBounds().isValid());
}

// W38
void TestWidgetLifecycle::shareAcrossDimensions_data()
{
    QTest::addColumn<bool>("flatFirst");
    QTest::addColumn<bool>("removeFromFlat");
    QTest::newRow("2d-first-remove-2d") << true << true;
    QTest::newRow("2d-first-remove-3d") << true << false;
    QTest::newRow("3d-first-remove-2d") << false << true;
    QTest::newRow("3d-first-remove-3d") << false << false;
}

void TestWidgetLifecycle::shareAcrossDimensions()
{
    QFETCH(bool, flatFirst);
    QFETCH(bool, removeFromFlat);
    QChartWidget map;
    auto* flat = new QChartLayer(&map);
    QChartWidget3D globe;
    auto* sphere = new QChartLayer3D(&globe);

    QLineSeries coast;
    coast.setPoints({{-70, 15, 1}, {-30, 40, 1}, {10, 15, 1}});
    DefaultSeries ordinary;
    const QChartSegment original = coast.snapshot();

    auto addBoth = [](QChartAbstractLayer* first, QChartAbstractLayer* second,
                      QChartAbstractSeries* series) {
        return first->addSeries(series) && second->addSeries(series);
    };
    if (flatFirst) {
        QVERIFY(addBoth(flat, sphere, &coast));
        QVERIFY(addBoth(flat, sphere, &ordinary));
    } else {
        QVERIFY(addBoth(sphere, flat, &coast));
        QVERIFY(addBoth(sphere, flat, &ordinary));
    }

    QVERIFY(flat->seriesList().contains(&coast));
    QVERIFY(sphere->seriesList().contains(&coast));
    QVERIFY(flat->seriesList().contains(&ordinary));
    QVERIFY(sphere->seriesList().contains(&ordinary));
    QCOMPARE(original.prims.first().numVerts.first().z(), 1.0f);
    QCOMPARE(coast.snapshot().prims.constData(), original.prims.constData());

    QChartAbstractLayer* flatBase = flat;
    QChartAbstractLayer* sphereBase = sphere;
    QChartAbstractLayer* removed = removeFromFlat ? flatBase : sphereBase;
    QChartAbstractLayer* remaining = removeFromFlat ? sphereBase : flatBase;
    removed->removeSeries(&coast);
    QVERIFY(!removed->seriesList().contains(&coast));
    QVERIFY(remaining->seriesList().contains(&coast));

    QSignalSpy remainingSpy(remaining, &QChartAbstractLayer::invalidated);
    QSignalSpy removedSpy(removed, &QChartAbstractLayer::invalidated);
    coast.setColor(Qt::red);
    QVERIFY(remainingSpy.count() >= 1);
    QCOMPARE(removedSpy.count(), 0);
}

// W39
void TestWidgetLifecycle::clearKeepsGrid()
{
    QScatterSeries series;
    series.append(0., 0.);
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    c.layer->setViewRect(QRectF(-2, -2, 4, 4));

    auto* grid = LayerAccess::grid(*c.layer);
    QVERIFY(grid);
    c.layer->setGridColor(Qt::red);
    c.layer->setGridVisible(true);
    const QPointer<const QGridSeries> guard(grid);
    QVERIFY(!grid->snapshot().prims.isEmpty());

    QVERIFY(c.layer->addSeries(&series));
    c.layer->clearSeries();
    QVERIFY(c.layer->seriesList().isEmpty());
    QVERIFY(guard);
    QVERIFY(LayerAccess::grid(*c.layer) == guard);
    QCOMPARE(guard->color(), QColor(Qt::red));

    c.layer->clearSeries();
    QVERIFY(guard);
    c.widget.unsetLayer();
    QVERIFY(LayerAccess::grid(*c.layer) == guard);
    QVERIFY(guard->isVisible());
    c.widget.setLayer(c.layer);
    QVERIFY(guard);
    QVERIFY(LayerAccess::grid(*c.layer) == guard);
    QVERIFY(c.layer->isGridVisible());
    QCOMPARE(c.layer->gridColor(), QColor(Qt::red));
    const auto scene = LayerAccess::collect(*c.layer);
    QCOMPARE(scene.batches.size(), 1);
    QVERIFY(scene.batches.first().owner.data() == guard.data());
    QVERIFY(!scene.batches.first().prims.isEmpty());
}

// W40
void TestWidgetLifecycle::replaceProvider()
{
    QLineSeries line;
    auto* oldContext = new QObject;
    auto* newContext = new QObject;
    int oldReads = 0;
    int newReads = 0;

    line.setDataProvider([&] {
        ++oldReads;
        return Points{{0, 0, 0}, {1, 1, 0}};
    }, oldContext);
    QVERIFY(line.hasDataProvider());
    QCOMPARE(line.count(), 2);
    QCOMPARE(oldReads, 1);

    line.setDataProvider([&] {
        ++newReads;
        return Points{{2, 2, 0}, {3, 3, 0}, {4, 4, 0}};
    }, newContext);
    QVERIFY(line.hasDataProvider());
    QCOMPARE(line.count(), 3);
    QCOMPARE(oldReads, 1);
    QCOMPARE(newReads, 1);
    delete oldContext;
    QCOMPARE(line.count(), 3);

    line.clear();
    QVERIFY(!line.hasDataProvider());
    QVERIFY(line.points().isEmpty());
    line.setPoints({{7, 8, 0}});
    delete newContext;
    QCOMPARE(line.count(), 1);
    QCOMPARE(line.points().first().x(), 7.0f);
}

// W41
void TestWidgetLifecycle::providerReentry_data()
{
    QTest::addColumn<QString>("action");
    for (const char* action : {"unset", "remove", "swap", "replaceSource"})
        QTest::newRow(action) << QString::fromLatin1(action);
}

void TestWidgetLifecycle::providerReentry()
{
    QFETCH(QString, action);
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    auto* other = c.candidate();
    auto* line = new QLineSeries(QStringLiteral("provider"));
    QLineSeries* pointed = line;
    bool fired = false;
    int oldReads = 0;
    int newReads = 0;

    if (action == "replaceSource") {
        line->setDataProvider([&] {
            ++oldReads;
            fired = true;
            pointed->setDataProvider([&] {
                ++newReads;
                return Points{{10, 20, 0}};
            });
            return Points{{0, 0, 0}, {1, 1, 0}};
        });
    } else {
        line->setDataProvider([&] {
            fired = true;
            if (action == "unset")
                c.widget.unsetLayer();
            else if (action == "remove")
                c.layer->removeSeries(pointed);
            else if (action == "swap")
                c.widget.setLayer(other);
            return Points{{0, 0, 0}, {1, 1, 0}};
        });
    }
    QVERIFY(c.layer->addSeries(line));
    QVERIFY(!grabWidget(&c.widget).isNull());
    QVERIFY(fired);

    if (action == "unset" || action == "swap") {
        QVERIFY(c.widget.layer() == c.layer);
        QCOMPARE(c.layer->seriesList().size(), 1);
        QVERIFY(c.layer->seriesList().contains(line));
    } else if (action == "remove") {
        QVERIFY(c.layer->seriesList().contains(line));
        QCOMPARE(c.layer->seriesList().size(), 1);
    } else {
        QCOMPARE(oldReads, 1);
        QVERIFY(line->hasDataProvider());
        QCOMPARE(line->count(), 1);
        QCOMPARE(newReads, 1);
        QCOMPARE(line->points().first().x(), 10.0f);
    }
    delete line;
}
