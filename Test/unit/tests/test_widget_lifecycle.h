// test_widget_lifecycle.h —— S0：2D/3D 生命周期矩阵（W1–W17）
#pragma once

#include <QObject>

class TestWidgetLifecycle : public QObject
{
    Q_OBJECT
private slots:
    void widgetOwnsLayerAndAxes();              // W1：父子持有，正常析构
    void layerDestroyedBeforeWidget();          // W2：layer 先于 widget 析构
    void layerDestroyedWithPendingPaint();      // W3：layer 先销毁，widget 仍有 paint
    void axisDestroyedBeforeLayerCollect();     // W4：axis 先于 layer，随后 collect
    void axisDestroyedBeforeWidgetRelayout();   // W5：axis 先于 widget，随后 relayout
    void seriesDestroyedBeforeLayerCollect();   // W6：series 先于 layer，随后 collect
    void seriesDestroyedWithPendingPaint();     // W7：series 先销毁，随后 paint
    void widgetDestroyedBeforeLayer();          // W8：widget 先于 layer 销毁
    void layerReplacementDisconnectsOldView();  // W9：换层后旧层不再驱动新层轴
    void projectionReplacedWithPendingPaint();  // W10：换 projection + paint
    void glHostDestroyedWithWidget();           // W11：GL host/renderer 生命周期
    void widget3DOwnsLayerAndAxes();            // W12：3D 父子持有，正常析构
    void widget3DLayerDestroyedBeforeWidget();  // W13：3D layer 先于 widget，随后 paint
    void widget3DSeriesDestroyedBeforeCollect();// W14：3D series 先于 layer，随后 collect
    void parentAndMemberDoubleOwnership();      // W15：GL host unique_ptr + QObject parent 单次销毁
    void layerBoundToForeignAxes();             // W17：外来轴被拒绝 + QWARNING
};