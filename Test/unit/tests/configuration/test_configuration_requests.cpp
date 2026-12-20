#include "test_configuration_requests.h"
#include "configuration_helpers.h"

using namespace s2;

void TestConfigurationRequests::F07_order_data()
{
    QTest::addColumn<bool>("projectionFirst");
    QTest::newRow("Q-B") << true;
    QTest::newRow("B-Q") << false;
}

void TestConfigurationRequests::F07_order()
{
    QFETCH(bool, projectionFirst);
    Chart t;
    auto* restricted = new CartesianOnly(&t.w);
    t.w.setLayer(t.a);
    QVERIFY(t.show());
    const auto generation = t.record.at(Event::Consume).attachment;
    t.record.clear();
    if (projectionFirst) {
        t.w.setProjection(std::make_unique<QPolarProjection>());
        t.w.setLayer(restricted);
    } else {
        t.w.setLayer(restricted);
        t.w.setProjection(std::make_unique<QPolarProjection>());
    }
    QCOMPARE(t.w.layer(), t.a);
    QVERIFY(t.record.wait());
    QCOMPARE(t.w.layer(), projectionFirst ? t.a : restricted);
    QCOMPARE(dynamic_cast<const QPolarProjection*>(t.w.projection()) != nullptr, projectionFirst);
    QCOMPARE(t.record.count(Event::Attach), projectionFirst ? 0 : 1);
    const auto published = t.record.at(Event::Consume).attachment;
    if (projectionFirst) QCOMPARE(published, generation);
    else QVERIFY(published != generation);
}

void TestConfigurationRequests::F08_returnOrReplace_data() { dimensions(); }
void TestConfigurationRequests::F08_returnOrReplace()
{
    QFETCH(bool, three);
    auto check = [](auto& t) {
        QVERIFY(t.start());
        t.w.setLayer(t.b);
        t.w.setLayer(t.a);
        t.w.update();
        QVERIFY(t.record.wait());
        QCOMPARE(t.w.layer(), t.a);
        QCOMPARE(t.record.count(Event::Attach), 0);
        QVERIFY(!t.record.at(Event::Consume).has(Layer));
        t.record.clear();
        t.w.unsetLayer();
        t.w.setLayer(t.b);
        QVERIFY(t.record.wait());
        QCOMPARE(t.w.layer(), t.b);
        QCOMPARE(t.record.count(Event::Attach), 1);
        QCOMPARE(t.record.at(Event::Attach).layer, id(t.b));
    };
    if (three) { Space t; check(t); } else { Chart t; check(t); }
}

void TestConfigurationRequests::F09_beforeShow()
{
    Chart t;
    t.w.setLayer(t.a);
    t.a->camera()->setViewRect(second);
    t.w.setLayer(t.b);
    QVERIFY(t.show());
    QCOMPARE(t.record.count(Event::Attach), 1);
    QCOMPARE(t.record.at(Event::Attach).layer, id(t.b));
    t.record.clear();
    t.w.setLayer(t.a);
    QVERIFY(t.record.wait());
    QCOMPARE(t.a->camera()->viewRect(), second);
}

void TestConfigurationRequests::F10_departingLayer()
{
    Chart t;
    QVERIFY(t.start());
    t.b->camera()->setViewRect(third);
    t.a->camera()->setViewRect(second);
    t.w.setLayer(t.b);
    QVERIFY(t.record.wait());
    QCOMPARE(t.b->camera()->viewRect(), third);
    QCOMPARE(t.a->camera()->pendingConfiguration().viewRect.value_or(QRectF{}), second);
    t.record.clear();
    t.w.setLayer(t.a);
    QVERIFY(t.record.wait());
    QCOMPARE(t.a->camera()->viewRect(), second);
}

void TestConfigurationRequests::F11_inactive()
{
    Chart t;
    QVERIFY(t.start());
    const auto original = t.b->camera()->viewRect();
    t.b->camera()->setViewRect(first);
    t.b->camera()->panViewCartesian(2, -3);
    t.b->camera()->panViewCartesian(-1, 4);
    QCOMPARE(t.b->camera()->pendingConfiguration().viewRect.value(), first.translated(1, 1));
    QCOMPARE(t.b->camera()->viewRect(), original);
    t.b->camera()->zoomViewCartesian(0, 0, 2, 3);
    const QRectF expected((first.x()+1)*2, (first.y()+1)*3, first.width()*2, first.height()*3);
    QCOMPARE(t.b->camera()->pendingConfiguration().viewRect.value(), expected);
    QCOMPARE(t.b->camera()->viewRect(), original);
    for (auto rect : {first, second, third}) t.b->camera()->setViewRect(rect);
    QCOMPARE(t.b->camera()->pendingConfiguration().viewRect.value_or(QRectF{}), third);
    QCOMPARE(ConfigurationAccess::phase(t.w), Phase::I0);
    QCOMPARE(t.record.count(Event::Reserve), 0);
    QCOMPARE(t.a->camera()->viewRect(), first);
    t.w.setLayer(t.b);
    QVERIFY(t.record.wait());
    QCOMPARE(t.b->camera()->viewRect(), third);
    QCOMPARE(t.record.count(Event::Commit), 1);
}

void TestConfigurationRequests::F12_parameterAdmission()
{
    QSKIP("S3: Wave [A,k] required. Reject bad index, NaN and wrong length between legal writes");
}

void TestConfigurationRequests::F13_destroyPending_data() { dimensions(); }
void TestConfigurationRequests::F13_destroyPending()
{
    QFETCH(bool, three);
    auto check = [](auto& t) {
        QVERIFY(t.start());
        t.w.setLayer(t.b);
        QPointer<QObject> guard(t.b);
        delete t.b;
        t.b = nullptr;
        QVERIFY(!guard);
        t.w.update();
        QVERIFY(t.record.wait());
        QCOMPARE(t.w.layer(), t.a);
        QCOMPARE(t.record.count(Event::Attach), 0);
        for (const auto& s : t.record.log)
            if (s.event == Event::Consume) QCOMPARE(s.layer, id(t.a));
    };
    if (three) { Space t; check(t); } else { Chart t; check(t); }
}

void TestConfigurationRequests::F13_independentRequests_data()
{
    QTest::addColumn<bool>("restricted");
    QTest::newRow("retain-compatible-projection") << false;
    QTest::newRow("restore-incompatible-projection") << true;
}

void TestConfigurationRequests::F13_independentRequests()
{
    QFETCH(bool, restricted);
    Chart t;
    if (restricted) t.a = new CartesianOnly(&t.w);
    QVERIFY(t.start());
    const auto* old = t.w.projection();
    t.w.setLayer(t.b);
    t.w.setProjection(std::make_unique<QPolarProjection>());
    t.w.setMargins(31,32,33,34);
    QVERIFY(dynamic_cast<const QPolarProjection*>(t.w.pendingConfiguration().projection.mapping.get()));
    delete t.b;
    t.b = nullptr;
    QVERIFY(t.record.wait());
    QCOMPARE(t.w.layer(), t.a);
    QCOMPARE(t.record.count(Event::Attach), 0);
    const auto consumed = t.record.at(Event::Consume);
    QVERIFY(!consumed.has(Layer));
    QCOMPARE(consumed.has(Projection), !restricted);
    if (restricted) QCOMPARE(t.w.projection(), old);
    else QVERIFY(dynamic_cast<const QPolarProjection*>(t.w.projection()));
    QCOMPARE(t.w.configuration().widget.layout.margins, QMarginsF(31,32,33,34));
    QCOMPARE(t.w.plotArea().topLeft(), QPointF(31,32));
}
