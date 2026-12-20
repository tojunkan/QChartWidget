#pragma once
#include <QObject>

class TestConfigurationRequests final : public QObject {
    Q_OBJECT
private slots:
    void F07_order_data();
    void F07_order();
    void F08_returnOrReplace_data();
    void F08_returnOrReplace();
    void F09_beforeShow();
    void F10_departingLayer();
    void F11_inactive();
    void F12_parameterAdmission();
    void F13_destroyPending_data();
    void F13_destroyPending();
    void F13_independentRequests_data();
    void F13_independentRequests();
};
