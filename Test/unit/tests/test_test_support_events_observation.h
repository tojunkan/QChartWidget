// test_test_support_events_observation.h —— support 自测：事件/等待/重绘计数/日志
#pragma once

#include <QObject>

class TestSupportEventsObservation : public QObject
{
    Q_OBJECT
private slots:
    void mouseDrag();
    void wheelKey();
    void waitForPredicate();
    void repaintCounter();
    void logCapture();
    void batchParser();
};
