#include "test_configuration_extensions.h"
#include "configuration_helpers.h"

using namespace s2;

namespace {
struct Guide { double longitude = 0; bool visible = false; };
struct Weather { int level = 0; };

class Plain : public QChartLayer {
public:
    using QChartLayer::QChartLayer;
};

class MapLayer : public Plain {
public:
    using Plain::Plain;
    void setLongitude(double v)
    {
        if (!std::isfinite(v) || std::abs(v) > 180) return;
        updateConfiguration<Guide>([v](Guide& g) { g.longitude = v; });
    }
    void showGuide()
    {
        updateConfiguration<Guide>([](Guide& g) { g.visible = true; });
    }
    Guide guide() const
    {
        const auto* g = configuration<Guide>();
        return g ? *g : Guide{};
    }
};

class WeatherLayer final : public MapLayer {
public:
    using MapLayer::MapLayer;
    void setLevel(int v)
    {
        updateConfiguration<Weather>([v](Weather& w) { w.level = v; });
    }
    int level() const
    {
        const auto* p = configuration<Weather>();
        return p ? p->level : 0;
    }
};

// Public notifications only. No Recorder, diagnostic access or private hooks.
struct App {
    QVector<std::type_index> changes;
    QChartWidget w;
    WeatherLayer* a = new WeatherLayer(&w);
    WeatherLayer* b = new WeatherLayer(&w);

    bool start()
    {
        w.setLayer(a);
        w.show();
        if (!qchart_test::waitFor([&]{ return w.layer() == a; })) return false;
        QObject::connect(a, &QChartAbstractLayer::extensionChanged, &w,
            [this](std::type_index block) { changes.append(block); });
        return true;
    }
};
}

void TestConfigurationExtensions::F31_noExtension()
{
    App t;
    auto* plain = new Plain(&t.w);
    t.w.setLayer(plain);
    t.w.show();
    QVERIFY(qchart_test::waitFor([&]{ return t.w.layer() == plain; }));
    QVERIFY(!plain->configuration().extensions.get<Guide>());
    t.a->setLongitude(181);
    QVERIFY(!t.a->pendingConfiguration().extensions.get<Guide>());
    QVERIFY(!t.a->configuration().extensions.get<Guide>());
}

void TestConfigurationExtensions::F32_mergeFields()
{
    App t;
    QVERIFY(t.start());
    t.a->setLongitude(120);
    t.a->showGuide();
    QCOMPARE(t.a->guide().longitude, 0.);
    QVERIFY(!t.a->guide().visible);
    QVERIFY(qchart_test::waitFor([&]{ return t.a->guide().visible; }));
    QCOMPARE(t.a->guide().longitude, 120.);
    QCOMPARE(t.changes.count(typeid(Guide)), 1);
}

void TestConfigurationExtensions::F33_twoBlocks()
{
    QVector<int> levels;
    App t;
    QVERIFY(t.start());
    QObject::connect(t.a, &QChartAbstractLayer::extensionChanged, &t.w,
        [&](std::type_index) { levels.append(t.a->level()); });
    t.a->setLongitude(-20);
    t.a->setLevel(3);
    QVERIFY(qchart_test::waitFor([&]{ return t.changes.size() >= 2; }));
    QCOMPARE(t.a->guide().longitude, -20.);
    QCOMPARE(levels, QVector<int>({3,3}));
    QCOMPARE(t.changes.count(typeid(Guide)), 1);
    QCOMPARE(t.changes.count(typeid(Weather)), 1);
    t.changes.clear();
    t.a->setLevel(4);
    QVERIFY(qchart_test::waitFor([&]{ return t.a->level() == 4; }));
    QCOMPARE(t.changes.count(typeid(Guide)), 0);
    QCOMPARE(t.changes.count(typeid(Weather)), 1);
}

void TestConfigurationExtensions::F34_isolation()
{
    App t;
    QVERIFY(t.start());
    t.a->setLevel(1);
    t.b->setLevel(2);
    QVERIFY(qchart_test::waitFor([&]{ return t.a->level() == 1; }));
    const auto old = t.a->configuration();
    t.a->setLevel(3);
    QVERIFY(qchart_test::waitFor([&]{ return t.a->level() == 3; }));
    QCOMPARE(t.b->level(), 0);
    t.w.setLayer(t.b);
    QVERIFY(qchart_test::waitFor([&]{ return t.b->level() == 2; }));
    QVERIFY(old.extensions.get<Weather>());
    QCOMPARE(old.extensions.get<Weather>()->level, 1);
    QCOMPARE(t.a->level(), 3);
}

void TestConfigurationExtensions::F35_notifyWrites()
{
    QVector<int> published;
    int inside = -1;
    App t;
    QVERIFY(t.start());
    QObject::connect(t.a, &QChartAbstractLayer::extensionChanged, &t.w,
        [&](std::type_index block) {
            if (block != typeid(Weather)) return;
            published.append(t.a->level());
            if (published.size() == 1) {
                t.a->setLevel(2);
                inside = t.a->level();
            }
        });
    t.a->setLevel(1);
    QVERIFY(qchart_test::waitFor([&]{ return published.size() >= 2; }));
    QCOMPARE(inside, 1);
    QCOMPARE(published, QVector<int>({1,2}));
}
