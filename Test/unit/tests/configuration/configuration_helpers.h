#pragma once

#include <QtTest>
#include <algorithm>
#include <cmath>
#include <type_traits>
#include <functional>
#include <optional>
#include <typeindex>
#include <memory>
#include "Events.h"
#include "Assertions.h"
#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include "QChartCamera.h"
#include "QChartCamera3D.h"
#include "QCartesianProjection.h"
#include "QPolarProjection.h"
#include "QScatterSeries.h"

namespace s2 {

// Test-side vocabulary. Bind only this observer to the future diagnostic
// interface. Never reconstruct a frame or its delta from live getters.
using namespace chart_config;

inline quintptr id(const QObject* p) { return reinterpret_cast<quintptr>(p); }

// The product may grant this one test adapter access to its private hooks.
// No public diagnostic methods or direct writes to the scheduler are needed.
struct ConfigurationAccess {
    template<class W, class Callback>
    static void watch(W& w, QObject* context, Callback callback)
    { w.observeConfigurationForTest(context, std::move(callback)); }

    template<class W>
    static Phase phase(const W& w) { return w.configurationPhaseForTest(); }

    template<class W>
    static bool tryNestedFrame(W& w) { return w.tryFrameForTest(); }
};

struct Recorder : QObject {
    QVector<Sample> log;
    std::function<void(Sample)> hook;

    explicit Recorder(QChartAbstractWidget& w)
    {
        // Proposed scoped test observer: synchronous, no replay, disconnect
        // on receiver destruction. input records the actual calculation input.
        ConfigurationAccess::watch(w, this, [this](const Sample& sample) {
            log.append(sample);
            if (hook) hook(sample);
        });
    }

    int count(Event e) const
    {
        return int(std::count_if(log.begin(), log.end(),
            [e](const Sample& s) { return s.event == e; }));
    }

    bool wait(Event e = Event::Consume, int n = 1)
    {
        return qchart_test::waitFor([&] { return count(e) >= n; }, 2500);
    }

    Sample at(Event e, int index = 0) const
    {
        for (const auto& s : log)
            if (s.event == e && index-- == 0) return s;
        QTest::qFail("Required observation missing", __FILE__, __LINE__);
        return {};
    }

    QVector<Phase> transitions() const
    {
        QVector<Phase> result;
        for (const auto& s : log)
            if (s.event == Event::Transition) result.append(s.phase);
        return result;
    }

    void clear() { log.clear(); }
};

inline const QRectF first{1, 2, 40, 30}, second{10, 20, 80, 60}, third{30, 40, 20, 15};

template<class W, class L>
struct Window {
    W w;
    L* a = new L(&w);
    L* b = new L(&w);
    Recorder record{w};

    Window() {
        w.resize(480, 360);
        // Isolate publication of exact rectangles from Preserve adaptation.
        if constexpr (std::is_same_v<L, QChartLayer>) {
            a->camera()->setFitMode(ViewRectFitMode::Stretch);
            b->camera()->setFitMode(ViewRectFitMode::Stretch);
        }
    }

    bool show()
    {
        w.show();
        return record.wait() && record.count(Event::Publish) > 0;
    }

    bool start()
    {
        w.setLayer(a);
        if constexpr (std::is_same_v<L, QChartLayer>) {
            a->camera()->setFitMode(ViewRectFitMode::Stretch);
            a->camera()->setViewRect(first);
        }
        if (!show() || w.layer() != a) return false;
        record.clear();
        return true;
    }
};

using Chart = Window<QChartWidget, QChartLayer>;
using Space = Window<QChartWidget3D, QChartLayer3D>;

inline void dimensions()
{
    QTest::addColumn<bool>("three");
    QTest::newRow("2D") << false;
    QTest::newRow("3D") << true;
}

class CartesianOnly final : public QChartLayer {
public:
    explicit CartesianOnly(QChartWidget* w) : QChartLayer(w) {}
protected:
    bool acceptsProjection(const QChartAbstractProjection& p) const override
    { return dynamic_cast<const QCartesianProjection*>(&p) != nullptr; }
};

class MissingInverse final : public QCartesianProjection {
public:
    bool isIdentityMapping() const override { return false; }
    QRectF computeDataBounds(const QRectF&) const override { return {}; }
};

} // namespace s2
