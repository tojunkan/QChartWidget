#pragma once
#include "ChartConfiguration.h"
class QChartAbstractSeries;
namespace chart_config {
enum class Phase { I0, I1, C0, N0, N1 };
enum class Event { Transition, Reserve, Commit, Layout, Fit, Inverse,
                   Publish, Notify, Collect, Grid, Consume, Attach, Mode };
struct Sample {
    Event event;
    Phase phase;
    quint64 attachment = 0;
    const QChartAbstractSeries* source = nullptr; // compare identity only
    quintptr layer = 0; // identity only, never dereference after destruction
    int changes = 0;
    QRectF view, input;
    std::optional<QRectF> bounds;
    bool has(Change bit) const { return (changes & bit) != 0; }
};

}
