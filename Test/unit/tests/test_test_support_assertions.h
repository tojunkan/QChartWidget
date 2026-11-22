// test_test_support_assertions.h —— support 自测：相等/角度/颜色/图像差
#pragma once

#include <QObject>

class TestSupportAssertions : public QObject
{
    Q_OBJECT
private slots:
    void absRelNear();
    void nanInf();
    void anglePixel();
    void pointVecRect();
    void colorImage();
};
