#pragma once

#include "QChartWidget3D.h"
#include "../../src/widgets/GlPlotWidget.h"

namespace qchart_test {
// Observations for tests and demo screenshots only. Never retain the returned
// host across a backend switch.
struct WidgetAccess final
{
    static std::function<void()> guardAttachment(QChartAbstractWidget& w, std::function<void()> cb)
    {
        return w.forAttachment(std::move(cb));
    }
    static QWidget* glHostWidget(const QChartAbstractWidget& w) { return w.m_glHost.get(); }
    static QChartPlotAreaLayout* plotAreaLayout(const QChartAbstractWidget& w) { return w.m_plotAreaLayout; }
    static void relayout(QChartAbstractWidget& w) { w.layoutGlHost(); }
    static int plotAreaFitCount(const QChartWidget3D& w) { return w.m_plotAreaFitCount; }
    static int plotAreaFitChangeCount(const QChartWidget3D& w) { return w.m_plotAreaFitChangeCount; }
    static int interactionFitCount(const QChartWidget3D& w) { return w.m_interactionFitCount; }
    static void resetDriveCounters(QChartWidget3D& w)
    {
        w.m_plotAreaFitCount = w.m_plotAreaFitChangeCount = w.m_interactionFitCount = 0;
    }
};
} // namespace qchart_test
