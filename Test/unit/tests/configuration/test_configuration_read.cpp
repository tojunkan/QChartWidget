#include "test_configuration_read.h"
#include "configuration_helpers.h"

using namespace s2;

void TestConfigurationRead::F01_hidden_data() { dimensions(); }
void TestConfigurationRead::F01_hidden()
{
    QFETCH(bool, three);
    auto check = [](auto& t, ChartDimension d) {
        for (int i = 0; i < 3; ++i) {
            const auto current = t.w.configuration();
            QCOMPARE(current.widget.dimension, d);
            QCOMPARE(t.w.pendingConfiguration().dimension, d);
            QVERIFY(!current.layer && !current.camera);
            QVERIFY(!current.widget.layout.plotArea);
        }
        QCOMPARE(ConfigurationAccess::phase(t.w), Phase::I1);
        QCOMPARE(t.record.count(Event::Commit), 0);
    };
    if (three) { Space t; check(t, ChartDimension::D3); }
    else { Chart t; check(t, ChartDimension::D2); }
}

void TestConfigurationRead::F02_pendingMargins_data() { dimensions(); }
void TestConfigurationRead::F02_pendingMargins()
{
    QFETCH(bool, three);
    auto check = [](auto& t) {
        t.w.setMargins(8,8,8,8);
        QVERIFY(t.start());
        const auto old = t.w.plotArea();
        t.w.setMargins(20,20,20,20);
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(t.w.pendingConfiguration().layout.margins.left(), 20.);
            QCOMPARE(t.w.marginLeft(), 8.);
            QVERIFY(qchart_test::near(t.w.plotArea(), old));
        }
        for (auto e : {Event::Layout, Event::Inverse, Event::Commit})
            QCOMPARE(t.record.count(e), 0);
        QVERIFY(t.record.wait());
        QCOMPARE(t.w.marginLeft(), 20.);
        QVERIFY(!qchart_test::near(t.w.plotArea(), old));
    };
    if (three) { Space t; check(t); } else { Chart t; check(t); }
}

void TestConfigurationRead::F03_manual()
{
    Chart t;
    QVERIFY(t.start());
    t.a->camera()->setViewRect(second);
    QCOMPARE(t.a->camera()->pendingConfiguration().viewRect.value_or(QRectF{}), second);
    QCOMPARE(t.a->camera()->viewRect(), first);
    QCOMPARE(t.record.count(Event::Commit), 0);
}

void TestConfigurationRead::F03_numeric()
{
    QSKIP("S3: enable when Numeric fit exposes an unresolved target distinct from viewRect");
}

void TestConfigurationRead::F04_oldSnapshot()
{
    Chart t;
    QVERIFY(t.start());
    const auto old = t.w.configuration();
    QVERIFY(old.layer && old.camera);
    t.b->camera()->setViewRect(second);
    t.w.setLayer(t.b);
    t.w.setProjection(std::make_unique<QPolarProjection>());
    QVERIFY(t.record.wait());
    const auto next = t.w.configuration();
    QVERIFY(next.layer && next.camera);
    QCOMPARE(next.camera->view, t.b->camera()->configuration().view);
    QCOMPARE(next.camera->projection, t.b->camera()->configuration().projection);
    QVERIFY(old.widget.activeLayer != next.widget.activeLayer);
    QCOMPARE(old.camera->viewRect.value_or(QRectF{}), first);
    QCOMPARE(next.camera->viewRect.value_or(QRectF{}), second);
    QVERIFY(dynamic_cast<const QCartesianProjection*>(old.widget.projection.mapping.get()));
    QVERIFY(dynamic_cast<const QPolarProjection*>(next.widget.projection.mapping.get()));
}

void TestConfigurationRead::F04_parameterValues()
{
    QSKIP("S3: retain Wave snapshot while changing its real parameter vector");
}

void TestConfigurationRead::F05_unset_data() { dimensions(); }
void TestConfigurationRead::F05_unset()
{
    QFETCH(bool, three);
    auto check = [](auto& t) {
        QVERIFY(t.start());
        const auto old = t.w.configuration();
        QVERIFY(old.layer && old.camera && old.layer->dataBounds);
        const auto area = t.w.plotArea();
        const auto* projection = t.w.projection();
        t.w.unsetLayer();
        QVERIFY(t.record.wait());
        const auto now = t.w.configuration();
        QVERIFY(!now.layer && !now.camera && !now.widget.activeLayer);
        QCOMPARE(now.widget.dimension, old.widget.dimension);
        QCOMPARE(t.w.projection(), projection);
        QCOMPARE(t.w.plotArea(), area);
        QVERIFY(!t.a->configuration().dataBounds);
        if constexpr (std::is_same_v<std::decay_t<decltype(t)>, Space>) {
            const auto camera = t.a->camera3D()->configuration();
            QVERIFY(!camera.transformValid);
            QVERIFY(camera.viewCube && old.camera->viewCube && !camera.viewRect);
            QVERIFY(qchart_test::near(camera.viewCube->min, old.camera->viewCube->min));
            QVERIFY(qchart_test::near(camera.viewCube->max, old.camera->viewCube->max));
        } else {
            const auto camera = t.a->camera()->configuration();
            QVERIFY(!camera.transformValid);
            QVERIFY(camera.viewRect && old.camera->viewRect && !camera.viewCube);
            QCOMPARE(*camera.viewRect, first);
        }
    };
    if (three) { Space t; check(t); } else { Chart t; check(t); }
}

void TestConfigurationRead::F06_sharedConsumer()
{
    QScatterSeries shared(QStringLiteral("shared"));
    shared.append(2,3);
    Chart x, y;
    auto check = [&](Chart& t, QRectF view) {
        QVERIFY(t.a->addSeries(&shared));
        t.a->setGridVisible(true);
        t.a->camera()->setFitMode(ViewRectFitMode::Stretch);
        t.a->camera()->setViewRect(view);
        t.w.setLayer(t.a);
        QVERIFY(t.show());
        const auto calls = t.record.count(Event::Inverse);
        const auto series = std::find_if(t.record.log.cbegin(), t.record.log.cend(),
            [&](const Sample& s) { return s.event == Event::Collect && s.source == &shared; });
        QVERIFY(series != t.record.log.cend());
        QVERIFY(series->bounds);
        QCOMPARE(*series->bounds, view);
        QCOMPARE(t.record.at(Event::Grid).bounds.value_or(QRectF{}), view);
        const auto current = t.a->configuration();
        QVERIFY(current.dataBounds);
        QCOMPARE(current.dataBounds->rect(), view);
        QCOMPARE(calls, 1);
        QCOMPARE(t.record.count(Event::Inverse), calls);
    };
    check(x, first);
    check(y, second);
    QVERIFY(x.a->configuration().dataBounds);
    QCOMPARE(x.a->configuration().dataBounds->rect(), first);
}
