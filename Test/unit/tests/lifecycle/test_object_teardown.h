#pragma once

#include <QObject>

class TestObjectTeardown : public QObject
{
    Q_OBJECT
private slots:
    void widgetOwnsLayerAndGrid();
    void layerDestroyedBeforeWidget();
    void layerDestroyedWithPendingPaint();
    void seriesDestroyedBeforeLayerCollect();
    void seriesDestroyedWithPendingPaint();
    void projectionReplacedWithPendingPaint();
    void widget3DOwnsLayerAndGrid();
    void widget3DLayerDestroyedBeforeWidget();
    void widget3DSeriesDestroyedBeforeCollect();
    void inactiveObjectsDestroyed();
    void reparentWhileAttached();
    void seriesMembership_data();
    void seriesMembership();
    void externalSeriesSurvivesWidget();
    void destroySharedSeries_data();
    void destroySharedSeries();
    void closeOneConsumer();
    void destroyProviderContext_data();
    void destroyProviderContext();
    void destroyParameterOwner_data();
    void destroyParameterOwner();
    void destroyDuringCollection_data();
    void destroyDuringCollection();
};
