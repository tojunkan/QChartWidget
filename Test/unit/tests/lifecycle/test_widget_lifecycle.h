#pragma once
#include <QObject>

class TestWidgetLifecycle : public QObject
{
    Q_OBJECT
private slots:
    void rejectParentlessLayer_data();
    void rejectParentlessLayer();
    void layerReplacementDisconnectsOldView();
    void layerBoundToForeignAxes_data();
    void layerBoundToForeignAxes();
    void replaceLayerWithDifferentAxes();
    void attachOnce();
    void unsetKeepsChildren();
    void reattachUsesAxisRange();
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
};
