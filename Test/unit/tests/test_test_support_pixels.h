// test_test_support_pixels.h —— support 自测：ink / bounds / DPR / logical↔device
#pragma once

#include <QObject>

class TestSupportPixels : public QObject
{
    Q_OBJECT
private slots:
    void isInkOpaque();
    void isInkAlpha();
    void inkInDevice();
    void inkInLogicalDpr();
    void inkAllBounds();
    void dprRectRounding();
    void dprPointMapping();
    void diffDeviceLogical();
    void grabWidgetSize();
    void artifacts();
};
