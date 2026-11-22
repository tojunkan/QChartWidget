// test_test_support_fixtures_data_probe.h —— support 自测：夹具/数据/探针渲染器
#pragma once

#include <QObject>

class TestSupportFixturesDataProbe : public QObject
{
    Q_OBJECT
private slots:
    void primBuilders();
    void layer2DFixture();
    void layer3DFixture();
    void widgetFixtures();
    void sceneFixture();
    void dataGenerators();
    void probeRenderer();
};
