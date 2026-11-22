// test_test_support_assertions.cpp —— support 自测：相等/角度/颜色/图像差
#include "test_test_support_assertions.h"

#include <QtTest>
#include <QImage>
#include <QPainter>
#include <cmath>
#include <limits>

#include "Assertions.h"

using namespace qchart_test;

void TestSupportAssertions::absRelNear()
{
    QVERIFY(absEq(1.0, 1.0 + 1e-10, 1e-9));
    QVERIFY(!absEq(1.0, 1.0 + 1e-8, 1e-9));

    QVERIFY(relEq(1e6, 1e6 + 1.0, 1e-6));
    QVERIFY(!relEq(1e6, 1e6 + 2.0, 1e-6));

    QVERIFY(near(0.0, 1e-10, 1e-9, 1e-9));
    QVERIFY(!near(1e6, 1e6 + 2.0, 1e-9, 1e-6));

    // 组合容差：绝对值在近零点生效，相对值在大数处生效
    QVERIFY(near(0.0, 1e-8, 1e-7, 1e-12));
    QVERIFY(near(1e6, 1e6 + 0.5, 1e-9, 1e-6));
}

void TestSupportAssertions::nanInf()
{
    const qreal nan = std::numeric_limits<qreal>::quiet_NaN();
    const qreal inf = std::numeric_limits<qreal>::infinity();

    QVERIFY(!near(nan, nan));
    QVERIFY(!near(nan, 1.0));
    QVERIFY(near(inf, inf));
    QVERIFY(near(-inf, -inf));
    QVERIFY(!near(inf, -inf));
    QVERIFY(!near(inf, 1.0));
}

void TestSupportAssertions::anglePixel()
{
    QVERIFY(angleEq(359.0, 1.0, 2.0));
    QVERIFY(!angleEq(359.0, 1.0, 1.0));
    QVERIFY(angleEq(-1.0, 1.0, 2.0));
    QVERIFY(angleEq(0.0, 360.0, 1e-9));

    QVERIFY(pixelEq(10.0, 10.4, 0.5));
    QVERIFY(!pixelEq(10.0, 10.6, 0.5));
}

void TestSupportAssertions::pointVecRect()
{
    QVERIFY(near(QPointF(1.0, 2.0), QPointF(1.0 + 1e-10, 2.0), 1e-9, 1e-9));
    QVERIFY(!near(QPointF(1.0, 2.0), QPointF(1.0 + 1e-8, 2.0), 1e-9, 1e-9));

    QVERIFY(near(QVector3D(1.0f, 2.0f, 3.0f),
                 QVector3D(1.0f + 1e-7f, 2.0f, 3.0f)));
    QVERIFY(!near(QVector3D(1.0f, 2.0f, 3.0f),
                  QVector3D(1.0f + 1e-5f, 2.0f, 3.0f)));

    QVERIFY(near(QRectF(0, 0, 10, 10), QRectF(0, 0, 10 + 1e-10, 10), 1e-9, 1e-9));
    QVERIFY(!near(QRectF(0, 0, 10, 10), QRectF(0, 0, 10 + 1e-8, 10), 1e-9, 1e-9));
}

void TestSupportAssertions::colorImage()
{
    QVERIFY(colorNear(QColor(255, 0, 0), QColor(250, 0, 0), 5));
    QVERIFY(!colorNear(QColor(255, 0, 0), QColor(250, 0, 0), 4));

    QVERIFY(colorNear(QColor(255, 0, 0, 128), QColor(255, 0, 0, 255), 0, false));
    QVERIFY(!colorNear(QColor(255, 0, 0, 128), QColor(255, 0, 0, 255), 0, true));

    QImage a(10, 10, QImage::Format_ARGB32_Premultiplied);
    a.fill(Qt::white);
    QImage b = a;
    b.setPixelColor(4, 4, Qt::black);

    PixelDiff diff = compareImages(a, b, QRect(0, 0, 10, 10), 0);
    QVERIFY(!diff.sizeMismatch);
    QCOMPARE(diff.total, 100);
    QCOMPARE(diff.differing, 1);
    QCOMPARE(diff.bounds, QRect(4, 4, 1, 1));

    QCOMPARE(compareImages(a, b, QRect(0, 0, 10, 10), 255).differing, 0);

    // rect 外的那一个像素不应被计入
    QCOMPARE(compareImages(a, b, QRect(0, 0, 3, 3), 0).differing, 0);

    QImage smaller(5, 5, QImage::Format_ARGB32_Premultiplied);
    smaller.fill(Qt::white);
    QVERIFY(compareImages(a, smaller, QRect(0, 0, 5, 5), 0).sizeMismatch);
}
