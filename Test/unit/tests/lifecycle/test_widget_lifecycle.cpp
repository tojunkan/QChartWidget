#include "test_widget_lifecycle.h"
#include "lifecycle_helpers.h"
#include "QCartesianProjection.h"
#include <thread>

using namespace lifecycle;
using namespace qchart_test;

namespace {
// Require the old binding to remain usable even after rejection.
void reject(Chart& c, QChartAbstractLayer* candidate)
{
    const auto axes = c.widget.axes();
    const auto window = c.layer->camera()->viewRect();
    auto* parent = candidate ? candidate->parent() : nullptr;
    c.widget.addLayer(candidate);
    QVERIFY(c.widget.layer() == c.layer);
    QCOMPARE(c.widget.axes(), axes);
    QCOMPARE(c.layer->camera()->viewRect(), window);
    if (candidate) QCOMPARE(candidate->parent(), parent);
    QVERIFY(c.canPan());
}

class EmptyLayer : public QChartAbstractLayer {
public:
    using QChartAbstractLayer::QChartAbstractLayer;
    void collectAxisPrimitives() override {}
    void collectSeriesPrimitives() override {}
    void recomputeDataBounds() override {}
};

class InvalidWindow : public QCartesianProjection {
public:
    QRectF computeViewRect(const QRectF&) const override { return {}; }
};

// Trigger a membership change during the axis stage, before series iteration.
class AxisHook : public QChartLayer {
public:
    using QChartLayer::QChartLayer;
    std::function<void()> callback;
    void collectAxisPrimitives() override
    {
        QChartLayer::collectAxisPrimitives();
        callback();
    }
};

class DuringCollect : public QScatterSeries {
public:
    mutable bool fired = false;
    std::function<void()> callback;
    void collectPrimitives(QChartSegment& seg, const QChartAxis* x,
                           const QChartAxis* y, const QChartAxis* z) const override
    {
        if (!fired) {
            fired = true;
            callback();
        }
        QScatterSeries::collectPrimitives(seg, x, y, z);
    }
};

template<class W>
auto tryUnset(W& widget, int) -> decltype(widget.unsetLayer(), bool())
{
    widget.unsetLayer();
    return true;
}
template<class W>
bool tryUnset(W&, long) { return false; }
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
    QChartLayer candidate(c.x, c.y, foreign ? &other : nullptr);
    reject(c, &candidate);
}

// W09
void TestWidgetLifecycle::layerReplacementDisconnectsOldView()
{
    Chart c;
    QVERIFY(c.attach());
    QPointer<QChartLayer> a(c.layer);
    c.layer = c.candidate();
    QVERIFY(c.attach());
    QVERIFY(a);
    const auto before = c.layer->numericBoundsFromAxes();
    a->camera()->panViewCartesian(1, 0);
    QCOMPARE(c.layer->numericBoundsFromAxes(), before);
    QVERIFY(c.canPan());
}

// W17
void TestWidgetLifecycle::layerBoundToForeignAxes_data()
{
    QTest::addColumn<bool>("useX");
    QTest::addColumn<bool>("missing");
    QTest::newRow("foreign-x") << true << false;
    QTest::newRow("foreign-y") << false << false;
    QTest::newRow("missing-x") << true << true;
    QTest::newRow("missing-y") << false << true;
}

void TestWidgetLifecycle::layerBoundToForeignAxes()
{
    QFETCH(bool, useX);
    QFETCH(bool, missing);
    QChartWidget other;
    Chart c;
    QVERIFY(c.attach());
    auto* invalid = missing ? nullptr : axis(&other, useX ? Qt::AlignBottom : Qt::AlignLeft);
    auto* candidate = new QChartLayer(useX ? invalid : c.x, useX ? c.y : invalid, &c.widget);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(missing
        ? ".*axes must be non-null.*" : ".*axes must be children.*"));
    reject(c, candidate);
    if (invalid) QVERIFY(invalid->parent() == &other);
}

// W18
void TestWidgetLifecycle::replaceLayerWithDifferentAxes()
{
    Chart c;
    QVERIFY(c.attach());
    QPointer<QChartLayer> a(c.layer);
    c.x = axis(&c.widget);
    c.y = axis(&c.widget, Qt::AlignRight);
    c.x->setRange(-2, 2);
    c.layer = c.candidate();
    QVERIFY(c.attach());
    QVERIFY(a);
    const auto before = c.layer->numericBoundsFromAxes();
    a->camera()->panViewCartesian(1, 0);
    QCOMPARE(c.layer->numericBoundsFromAxes(), before);
    QVERIFY(c.canPan());
}

// W19
void TestWidgetLifecycle::attachOnce()
{
    Chart c;
    QVERIFY(!c.widget.layer() && c.widget.axes().isEmpty());
    QVERIFY(c.attach());
    QVERIFY(c.canPan());
    const auto before = c.layer->camera()->viewRect();
    QSignalSpy changes(c.x, &QChartAxis::rangeChanged);
    QVERIFY(c.attach());
    QCOMPARE(c.layer->camera()->viewRect(), before);
    QCOMPARE(changes.count(), 0);
    QVERIFY(c.canPan());
    QCOMPARE(changes.count(), 1);
}

// W20
void TestWidgetLifecycle::unsetKeepsChildren()
{
    Chart c;
    QPointer<QChartLayer> a(c.layer);
    QPointer<QScatterSeries> s(point(a));
    a->addSeries(s);
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    c.widget.update();
    if (!tryUnset(c.widget, 0)) QSKIP("unsetLayer API unavailable");
    QVERIFY(tryUnset(c.widget, 0));
    processEvents(0);
    QVERIFY(!c.widget.layer() && c.widget.axes().isEmpty());
    QVERIFY(a && a->parent() == &c.widget && s && s->parent() == a.data());
    const auto before = a->numericBoundsFromAxes();
    a->camera()->panViewCartesian(1, 0);
    QCOMPARE(a->numericBoundsFromAxes(), before);
}

// W21
void TestWidgetLifecycle::reattachUsesAxisRange()
{
    Chart c;
    QVERIFY(c.attach());
    auto* b = c.candidate();
    c.widget.addLayer(b);
    QVERIFY(c.widget.layer() == b);
    c.x->setRange(500, 600);
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    QCOMPARE(c.layer->camera()->viewRect(), QRectF(500, -10, 100, 20));
}

// W22
void TestWidgetLifecycle::rejectNullArguments_data()
{
    QTest::addColumn<bool>("series");
    QTest::newRow("layer") << false;
    QTest::newRow("series") << true;
}

void TestWidgetLifecycle::rejectNullArguments()
{
    QFETCH(bool, series);
    Chart c;
    QVERIFY(c.attach());
    if (!series) {
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("(?i).*(null|空).*"));
        reject(c, nullptr);
        return;
    }
    auto* s = point(c.layer);
    c.layer->addSeries(s);
    const auto members = c.layer->seriesList();
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("(?i).*(null|空).*"));
    c.layer->addSeries(nullptr);
    QCOMPARE(c.layer->seriesList(), members);
    QVERIFY(c.canPan());
}

// W23
void TestWidgetLifecycle::rejectIncompatibleLayer_data()
{
    QTest::addColumn<int>("kind");
    QTest::newRow("3d-in-2d") << 0;
    QTest::newRow("2d-in-3d") << 1;
    QTest::newRow("no-2d-interface") << 2;
}

void TestWidgetLifecycle::rejectIncompatibleLayer()
{
    QFETCH(int, kind);
    if (kind == 1) {
        QChartWidget3D w;
        auto* old = w.layer();
        QVERIFY(old && old == w.layer3D());
        auto* candidate = new QChartLayer(axis(&w), axis(&w, Qt::AlignLeft), &w);
        w.addLayer(candidate);
        QCOMPARE(w.layer(), old);
        QVERIFY(w.layer3D() == old);
        return;
    }
    Chart c;
    QVERIFY(c.attach());
    if (kind == 0)
        reject(c, new QChartLayer3D(c.x, c.y, axis(&c.widget), &c.widget));
    else
        reject(c, new EmptyLayer(&c.widget));
}

// W24
void TestWidgetLifecycle::rejectIncompatibleSeries()
{
    Chart c;
    QVERIFY(c.attach());
    auto* bad = new QChartScatterSeries3D("3D", c.layer);
    c.layer->ensureSceneCollected();
    c.layer->addSeries(bad);
    QVERIFY(c.layer->seriesList().isEmpty());
    bad->append(1., 2., 3.);
    QVERIFY(!c.layer->ensureSceneCollected());
    QVERIFY(c.canPan());
}

// W25
void TestWidgetLifecycle::rejectInvalidWindow_data()
{
    QTest::addColumn<bool>("invalid");
    QTest::newRow("empty-window") << true;
    QTest::newRow("deferred-layout") << false;
}

void TestWidgetLifecycle::rejectInvalidWindow()
{
    QFETCH(bool, invalid);
    Chart c;
    if (!invalid) {
        c.widget.resize(0, 0);
        QVERIFY(c.attach());
        QVERIFY(firstFrame(c.widget));
        QVERIFY(c.widget.plotArea().isValid());
        return;
    }
    QVERIFY(c.attach());
    c.widget.setProjection(std::make_unique<InvalidWindow>());
    reject(c, c.candidate());
}

// W26: replace a layer, never invalidate the iterator of the live series list.
void TestWidgetLifecycle::rejectStructuralReentry_data()
{
    QTest::addColumn<QString>("action");
    for (const char* action : {"swap", "invalidate", "add", "remove", "clear"})
        QTest::newRow(action) << QString::fromLatin1(action);
}

void TestWidgetLifecycle::rejectStructuralReentry()
{
    QFETCH(QString, action);
    Chart c;
    if (action != "swap" && action != "invalidate") {
        auto* l = new AxisHook(c.x, c.y, &c.widget);
        c.layer = l;
        QVERIFY(c.attach());
        auto* keep = point(l);
        auto* extra = point(l);
        l->addSeries(keep);
        bool fired = false;
        l->callback = [&] {
            fired = true;
            if (action == "add") l->addSeries(extra);
            else if (action == "remove") l->removeSeries(keep);
            else l->clearSeries();
        };
        QVERIFY(l->ensureSceneCollected());
        QVERIFY(fired);
        QCOMPARE(l->seriesList().size(), 1);
        QCOMPARE(l->seriesList().first(), keep);
        return;
    }
    const bool structure = action == "swap";
    QVERIFY(c.attach());
    auto* s = new DuringCollect;
    s->setParent(c.layer);
    s->append(0., 0.);
    auto* b = c.candidate();
    s->callback = [&] {
        if (structure) c.widget.addLayer(b);
        else c.layer->invalidateSeries(s);
    };
    c.layer->addSeries(s);
    QVERIFY(c.layer->ensureSceneCollected());
    QVERIFY(s->fired);
    QVERIFY(c.widget.layer() == c.layer);
    if (!structure) {
        QVERIFY(c.layer->ensureSceneCollected());
        QVERIFY(!c.layer->ensureSceneCollected());
    }
}

// W27: exercise the production AutoConnection. Only emit the signal on the
// worker; all camera, axis and widget access stays on the GUI thread.
void TestWidgetLifecycle::ignoreStaleCallback()
{
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(firstFrame(c.widget));
    auto* b = c.candidate();
    const QRectF stale(8, -10, 20, 20);
    auto* a = c.layer;
    const auto before = a->numericBoundsFromAxes();
    std::thread sender([a, stale] { emit a->viewChanged(stale); });
    sender.join();
    QCOMPARE(a->numericBoundsFromAxes(), before);
    c.widget.update();
    c.widget.addLayer(b);
    QVERIFY(c.widget.layer() == b);
    c.x->setRange(500, 600);
    QVERIFY(c.attach());
    QCOMPARE(c.layer->numericBoundsFromAxes(), QRectF(500, -10, 100, 20));
    processEvents(50);
    QCOMPARE(c.layer->camera()->viewRect(), QRectF(500, -10, 100, 20));
    QCOMPARE(c.layer->numericBoundsFromAxes(), QRectF(500, -10, 100, 20));
    QVERIFY(c.canPan());
}
