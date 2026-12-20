#pragma once
#include <QObject>

class TestConfigurationChanges final : public QObject {
    Q_OBJECT
private slots:
    void F21_degenerate();
    void F22_layout_data();
    void F22_layout();
    void F23_manualPolicy();
    void F23_numericPolicy();
    void F24_restoredMapping();
    void F25_sameFamily();
    void F25_changeSlot();
    void F26_yaw();
    void F27_lostBounds();
    void F28_finalInput();
    void F29_sameView();
    void F30_contentOnly();
};
