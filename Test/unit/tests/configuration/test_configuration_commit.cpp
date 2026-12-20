#include "test_configuration_commit.h"
#include "configuration_helpers.h"

using namespace s2;

void TestConfigurationCommit::F14_initial_data() { dimensions(); }
void TestConfigurationCommit::F14_initial()
{
    QFETCH(bool, three);
    auto check = [](auto& t) {
        t.w.setLayer(t.a);
        QCOMPARE(ConfigurationAccess::phase(t.w), Phase::I1);
        QVERIFY(t.show());
        const QVector<Phase> expected{Phase::C0, Phase::N0, Phase::I0};
        QCOMPARE(t.record.transitions(), expected);
        t.record.clear();
        t.w.update();
        QVERIFY(t.record.wait());
        QCOMPARE(t.record.count(Event::Commit), 0);
        QCOMPARE(t.record.at(Event::Consume).changes, 0);
    };
    if (three) { Space t; check(t); } else { Chart t; check(t); }
}

void TestConfigurationCommit::F15_coalesce_data() { dimensions(); }
void TestConfigurationCommit::F15_coalesce()
{
    QFETCH(bool, three);
    auto check = [](auto& t) {
        QVERIFY(t.start());
        for (int m : {8,16,24}) {
            t.w.setMargins(m,m,m,m);
            QCOMPARE(ConfigurationAccess::phase(t.w), Phase::I1);
        }
        QCOMPARE(t.record.count(Event::Reserve), 1);
        QVERIFY(t.record.wait());
        QCOMPARE(t.record.count(Event::Commit), 1);
        QCOMPARE(t.record.count(Event::Layout), 1);
        QCOMPARE(t.w.marginLeft(), 24.);
        QCOMPARE(t.w.plotArea().left(), 24.);
    };
    if (three) { Space t; check(t); } else { Chart t; check(t); }
}

void TestConfigurationCommit::F16_commitGuard()
{
    bool attempted = false, recursive = true;
    Chart t;
    QVERIFY(t.start());
    t.record.hook = [&](Sample s) {
        if (attempted || s.event != Event::Inverse) return;
        attempted = true;
        t.a->camera()->setViewRect(third);
        recursive = ConfigurationAccess::tryNestedFrame(t.w);
    };
    t.a->camera()->setViewRect(second);
    QVERIFY(t.record.wait());
    QVERIFY(attempted && !recursive);
    QCOMPARE(t.record.at(Event::Inverse).phase, Phase::C0);
    QCOMPARE(t.record.count(Event::Publish), 1);
    QCOMPARE(t.a->camera()->pendingConfiguration().viewRect.value_or(QRectF{}), second);
    QCOMPARE(t.a->camera()->viewRect(), second);
    QCOMPARE(ConfigurationAccess::phase(t.w), Phase::I0);
    for (const auto& s : t.record.log)
        if (s.event == Event::Notify) QVERIFY(s.phase != Phase::C0);
}

void TestConfigurationCommit::F17_nextRequest()
{
    bool fired = false;
    QRectF actual, before, current, pending, bounds;
    Chart t;
    QVERIFY(t.start());
    t.record.hook = [&](Sample s) {
        if (fired || s.event != Event::Notify) return;
        fired = true;
        actual = t.a->camera()->viewRect();
        before = t.a->camera()->pendingConfiguration().viewRect.value_or(QRectF{});
        const auto published = t.a->configuration();
        if (published.dataBounds) bounds = published.dataBounds->rect();
        t.a->camera()->setViewRect(third);
        current = t.a->camera()->configuration().viewRect.value_or(QRectF{});
        pending = t.a->camera()->pendingConfiguration().viewRect.value_or(QRectF{});
    };
    t.a->camera()->setViewRect(second);
    QVERIFY(t.record.wait(Event::Consume, 2));
    QVERIFY(fired);
    QCOMPARE(actual, second);
    QCOMPARE(before, second);
    QCOMPARE(bounds, second);
    QCOMPARE(current, second);
    QCOMPARE(pending, third);
    QCOMPARE(t.record.at(Event::Consume).view, second);
    QCOMPARE(t.record.at(Event::Consume, 1).view, third);
    QCOMPARE(t.record.count(Event::Publish), 2);
}

void TestConfigurationCommit::F18_relative()
{
    bool fired = false;
    Phase one{}, two{};
    Chart t;
    QVERIFY(t.start());
    t.record.hook = [&](Sample s) {
        if (fired || s.event != Event::Notify) return;
        fired = true;
        t.a->camera()->panViewCartesian(3,4);
        one = ConfigurationAccess::phase(t.w);
        t.a->camera()->panViewCartesian(-1,5);
        two = ConfigurationAccess::phase(t.w);
    };
    t.a->camera()->setViewRect(second);
    QVERIFY(t.record.wait(Event::Consume, 2));
    QVERIFY(fired);
    QCOMPARE(one, Phase::N1);
    QCOMPARE(two, Phase::N1);
    const QVector<Phase> expected{Phase::I1, Phase::C0, Phase::N0, Phase::N1,
                                  Phase::I1, Phase::C0, Phase::N0, Phase::I0};
    QCOMPARE(t.record.transitions(), expected);
    QCOMPARE(t.record.at(Event::Consume, 1).view, second.translated(2,9));
}

void TestConfigurationCommit::F19_recursive_data()
{
    QTest::addColumn<bool>("reserve");
    QTest::newRow("N0") << false;
    QTest::newRow("N1") << true;
}

void TestConfigurationCommit::F19_recursive()
{
    QFETCH(bool, reserve);
    bool fired = false, accepted = true;
    Phase before{}, after{};
    Chart t;
    QVERIFY(t.start());
    t.record.hook = [&](Sample s) {
        if (fired || s.event != Event::Notify) return;
        fired = true;
        if (reserve) t.a->camera()->setViewRect(third);
        before = ConfigurationAccess::phase(t.w);
        accepted = ConfigurationAccess::tryNestedFrame(t.w);
        after = ConfigurationAccess::phase(t.w);
    };
    t.a->camera()->setViewRect(second);
    QVERIFY(t.record.wait(Event::Consume, reserve ? 2 : 1));
    QVERIFY(fired && !accepted);
    QCOMPARE(before, reserve ? Phase::N1 : Phase::N0);
    QCOMPARE(after, before);
    QCOMPARE(t.record.count(Event::Publish), reserve ? 2 : 1);
    QCOMPARE(t.a->camera()->viewRect(), reserve ? third : second);
}

void TestConfigurationCommit::F20_switchDuringCollection()
{
    bool fired = false;
    Phase before{}, after{};
    Chart t;
    QVERIFY(t.start());
    t.record.hook = [&](Sample s) {
        if (fired || s.event != Event::Collect || !s.source) return;
        fired = true;
        before = ConfigurationAccess::phase(t.w);
        t.w.setLayer(t.b);
        after = ConfigurationAccess::phase(t.w);
    };
    auto* series = new QScatterSeries(QStringLiteral("switch"), &t.w);
    series->append(2,3);
    QVERIFY(t.a->addSeries(series));
    QVERIFY(t.record.wait(Event::Consume, 2));
    QVERIFY(fired);
    QCOMPARE(before, Phase::I0);
    QCOMPARE(after, Phase::I1);
    QCOMPARE(t.record.at(Event::Consume).layer, id(t.a));
    QCOMPARE(t.record.at(Event::Consume, 1).layer, id(t.b));
}
