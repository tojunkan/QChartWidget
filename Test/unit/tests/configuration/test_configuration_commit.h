#pragma once
#include <QObject>

class TestConfigurationCommit final : public QObject {
    Q_OBJECT
private slots:
    void F14_initial_data();
    void F14_initial();
    void F15_coalesce_data();
    void F15_coalesce();
    void F16_commitGuard();
    void F17_nextRequest();
    void F18_relative();
    void F19_recursive_data();
    void F19_recursive();
    void F20_switchDuringCollection();
};
