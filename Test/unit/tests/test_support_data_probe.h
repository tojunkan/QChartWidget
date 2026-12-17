// test_support_data_probe.h —— support 自测：数据/探针渲染器
#pragma once

#include <QObject>

class TestSupportDataProbe : public QObject
{
    Q_OBJECT
private slots:
    void dataGenerators();
    void probeRenderer();
};
