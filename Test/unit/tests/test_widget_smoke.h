// test_widget_smoke.h —— S0 竖线冒烟：CPU widget→layer→axis→renderer→像素
#pragma once

#include <QObject>

class TestWidgetSmoke : public QObject
{
    Q_OBJECT
private slots:
    void cpuContainerRenders();
    void widgetExtensions();
    void projectionRoundTrip();
    void deferredInvalidation();
};
