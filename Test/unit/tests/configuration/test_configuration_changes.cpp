#include "test_configuration_changes.h"
#include "configuration_helpers.h"

using namespace s2;

void TestConfigurationChanges::F21_degenerate()
{
    Chart t;
    QVERIFY(t.start());
    t.w.setMargins(240,180,240,180);
    QVERIFY(t.record.wait(Event::Publish));
    QVERIFY(!t.w.configuration().widget.layout.plotArea);
    QCOMPARE(t.record.count(Event::Fit), 0);
    t.record.clear();
    t.w.setMargins(8,8,8,8);
    QVERIFY(t.record.wait());
    QVERIFY(t.w.configuration().widget.layout.plotArea);
    QCOMPARE(t.a->camera()->viewRect(), first);
    QVERIFY(t.a->configuration().dataBounds);
    QCOMPARE(t.a->configuration().dataBounds->rect(), first);
}

void TestConfigurationChanges::F22_layout_data()
{
    QTest::addColumn<bool>("translate");
    QTest::newRow("origin") << true;
    QTest::newRow("aspect") << false;
}

void TestConfigurationChanges::F22_layout()
{
    QFETCH(bool, translate);
    Chart t;
    t.w.setMargins(20,20,20,20);
    QVERIFY(t.start());
    t.w.setMargins(30,20,translate ? 10 : 20,20);
    QVERIFY(t.record.wait());
    const auto s = t.record.at(Event::Consume);
    QVERIFY(s.has(Plot) && s.has(Transform));
    QVERIFY(!s.has(Bounds) && !s.has(Cartesian));
    QCOMPARE(t.a->camera()->viewRect(), first);
    QCOMPARE(t.record.count(Event::Inverse), 0);
}

void TestConfigurationChanges::F23_manualPolicy()
{
    QSKIP("S3: Preserve + setViewRect(existing) must publish Stretch and only mode notification");
}

void TestConfigurationChanges::F23_numericPolicy()
{
    QSKIP("S3: enable when explicit Numeric fit retains Preserve across adaptation");
}

void TestConfigurationChanges::F24_restoredMapping()
{
    Chart t;
    QVERIFY(t.start());
    t.w.setProjection(std::make_unique<QPolarProjection>());
    t.w.setProjection(std::make_unique<QCartesianProjection>());
    t.w.update();
    QVERIFY(t.record.wait());
    QVERIFY(!t.record.at(Event::Consume).has(Projection));
    t.record.clear();
    t.w.update();
    QVERIFY(t.record.wait());
    QCOMPARE(t.record.at(Event::Consume).changes, 0);
}

void TestConfigurationChanges::F25_sameFamily()
{
    Chart t;
    QVERIFY(t.start());
    t.w.setProjection(std::make_unique<QCartesianProjection>());
    t.w.update();
    QVERIFY(t.record.wait());
    QVERIFY(!t.record.at(Event::Consume).has(Projection));
}

void TestConfigurationChanges::F25_changeSlot()
{
    QSKIP("S3: change Wave frequency at zero amplitude, require ProjectionChanged with equal bounds");
}

void TestConfigurationChanges::F26_yaw()
{
    Space t;
    t.a->setGridVisible(true);
    QVERIFY(t.start());
    auto* c = t.a->camera3D();
    const auto cube = c->viewCube();
    const auto before = t.w.configuration();
    QVERIFY(before.camera && before.layer);
    c->setYaw(c->yaw()+15);
    QCOMPARE(c->yaw(), before.camera->yaw);
    QCOMPARE(c->pendingConfiguration().yaw, before.camera->yaw + 15);
    QVERIFY(t.record.wait());
    const auto s = t.record.at(Event::Consume);
    QVERIFY(s.has(Transform));
    QVERIFY(!s.has(Cartesian) && !s.has(Bounds));
    const auto after = t.w.configuration();
    QVERIFY(after.camera && after.layer && after.camera->transformValid);
    QCOMPARE(after.camera->yaw, before.camera->yaw + 15);
    QCOMPARE(after.camera->view, c->viewMatrix());
    QCOMPARE(after.camera->projection, c->projectionMatrix(t.w.plotArea().width() / t.w.plotArea().height()));
    QVERIFY(before.camera->view != after.camera->view);
    QVERIFY(qchart_test::near(c->viewCube().min, cube.min));
    QVERIFY(qchart_test::near(c->viewCube().max, cube.max));
    QCOMPARE(t.record.count(Event::Inverse), 0);
}

void TestConfigurationChanges::F27_lostBounds()
{
    Chart t;
    QVERIFY(t.start());
    t.w.setProjection(std::make_unique<MissingInverse>());
    QVERIFY(t.record.wait());
    const auto failed = t.record.at(Event::Consume);
    QVERIFY(failed.has(Bounds) && !failed.bounds);
    QVERIFY(!t.a->configuration().dataBounds);
    QCOMPARE(t.a->camera()->viewRect(), first);
    QCOMPARE(t.w.projection()->toCartesian(QVector3D(2,3,0)), QVector3D(2,3,0));
    t.record.clear();
    t.w.setProjection(std::make_unique<QCartesianProjection>());
    QVERIFY(t.record.wait());
    const auto recovered = t.record.at(Event::Consume);
    QVERIFY(recovered.has(Bounds) && recovered.bounds);
    QCOMPARE(*recovered.bounds, first);
}

void TestConfigurationChanges::F28_finalInput()
{
    Chart t;
    t.a->setGridVisible(true);
    QVERIFY(t.start());
    for (auto r : {second, first.translated(3,4), third})
        t.a->camera()->setViewRect(r);
    QVERIFY(t.record.wait());
    const auto s = t.record.at(Event::Consume);
    QVERIFY(s.has(Cartesian) && s.has(Bounds));
    QCOMPARE(t.record.at(Event::Inverse).input, third);
    QCOMPARE(t.record.at(Event::Grid).bounds.value_or(QRectF{}), third);
    QCOMPARE(s.bounds.value_or(QRectF{}), third);
    QCOMPARE(t.record.count(Event::Inverse), 1);
}

void TestConfigurationChanges::F29_sameView()
{
    Chart t;
    QVERIFY(t.start());
    t.b->camera()->setFitMode(ViewRectFitMode::Stretch);
    t.b->camera()->setViewRect(first);
    t.w.setLayer(t.b);
    QVERIFY(t.record.wait());
    const auto s = t.record.at(Event::Consume);
    QVERIFY(s.has(Layer));
    QVERIFY(!s.has(Projection) && !s.has(Plot));
    QCOMPARE(s.view, first);
    QCOMPARE(t.record.count(Event::Layout), 0);
}

void TestConfigurationChanges::F30_contentOnly()
{
    QScatterSeries series(QStringLiteral("content"));
    series.append(2,3);
    Chart t;
    t.w.setLayer(t.a);
    QVERIFY(t.show());
    const auto initial = t.record.at(Event::Consume);
    for (auto bit : {Layer, Plot, Projection, Cartesian, Bounds, Transform})
        QVERIFY(initial.has(bit));
    t.record.clear();
    QVERIFY(t.a->addSeries(&series));
    QVERIFY(t.record.wait());
    QCOMPARE(t.record.at(Event::Consume).changes, 0);
    for (auto e : {Event::Commit, Event::Fit, Event::Inverse, Event::Layout})
        QCOMPARE(t.record.count(e), 0);
}
