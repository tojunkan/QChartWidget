#pragma once
#include <QObject>

class TestObjectTeardown : public QObject
{
    Q_OBJECT
private slots:
    void widgetOwnsLayerAndAxes();
    void layerDestroyedBeforeWidget();
    void layerDestroyedWithPendingPaint();
    void axisDestroyedBeforeLayerCollect_data();
    void axisDestroyedBeforeLayerCollect();
    void axisDestroyedBeforeWidgetRelayout_data();
    void axisDestroyedBeforeWidgetRelayout();
    void seriesDestroyedBeforeLayerCollect();
    void seriesDestroyedWithPendingPaint();
    void projectionReplacedWithPendingPaint();
    void widget3DOwnsLayerAndAxes();
    void widget3DLayerDestroyedBeforeWidget();
    void widget3DSeriesDestroyedBeforeCollect();
    void axis3DDestroyed_data();
    void axis3DDestroyed();
    void inactiveObjectsDestroyed_data();
    void inactiveObjectsDestroyed();
    void reparentWhileAttached_data();
    void reparentWhileAttached();
    void seriesMembership_data();
    void seriesMembership();
    void externalSeriesSurvivesWidget();
};
