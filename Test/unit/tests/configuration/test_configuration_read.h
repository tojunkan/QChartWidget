#pragma once
#include <QObject>

class TestConfigurationRead final : public QObject {
    Q_OBJECT
private slots:
    void F01_hidden_data();
    void F01_hidden();
    void F02_pendingMargins_data();
    void F02_pendingMargins();
    void F03_manual();
    void F03_numeric();
    void F04_oldSnapshot();
    void F04_parameterValues();
    void F05_unset_data();
    void F05_unset();
    void F06_sharedConsumer();
};
