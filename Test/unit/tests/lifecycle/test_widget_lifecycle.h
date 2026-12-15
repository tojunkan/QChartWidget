#pragma once

#include <QObject>

class TestWidgetLifecycle : public QObject
{
    Q_OBJECT
private slots:
    void rejectParentlessLayer_data();
    void rejectParentlessLayer();
    void layerReplacementDisconnectsOldView();
    void attachOnce();
    void unsetKeepsChildren();
    void rejectNullArguments_data();
    void rejectNullArguments();
    void rejectIncompatibleLayer_data();
    void rejectIncompatibleLayer();
    void rejectIncompatibleSeries();
    void rejectInvalidWindow_data();
    void rejectInvalidWindow();
    void rejectStructuralReentry_data();
    void rejectStructuralReentry();
    void ignoreStaleCallback();
    void emptyWidget_data();
    void emptyWidget();
    void rejectProjection();
    void parameterScope();
    void shareAcrossDimensions_data();
    void shareAcrossDimensions();
    void clearKeepsGrid();
    void replaceProvider();
    void providerReentry_data();
    void providerReentry();
};
