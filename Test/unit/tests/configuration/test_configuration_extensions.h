#pragma once
#include <QObject>

class TestConfigurationExtensions final : public QObject {
    Q_OBJECT
private slots:
    void F31_noExtension();
    void F32_mergeFields();
    void F33_twoBlocks();
    void F34_isolation();
    void F35_notifyWrites();
};
