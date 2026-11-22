// test_test_support_pixels.cpp —— support 自测：ink / bounds / DPR / logical↔device
#include "test_test_support_pixels.h"

#include <QtTest>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QWidget>
#include <QtMath>

#include "Artifacts.h"
#include "Pixels.h"

using namespace qchart_test;

namespace {

QImage whiteImage(const QSize& size)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    return image;
}

void fillBlock(QImage& image, const QRect& deviceRect, const QColor& color)
{
    // QPainter 会按 image DPR 把 logical 映射到 device；这里要写 device 像素，
    // 所以临时把 DPR 置 1，画完恢复。
    const qreal dpr = image.devicePixelRatio();
    image.setDevicePixelRatio(1.0);
    QPainter painter(&image);
    painter.fillRect(deviceRect, color);
    image.setDevicePixelRatio(dpr);
}

} // namespace

void TestSupportPixels::isInkOpaque()
{
    QVERIFY(!isInk(Qt::white));
    QVERIFY(isInk(Qt::black));
    QVERIFY(isInk(QColor(220, 220, 220)));    // 离白 35 > 25
    QVERIFY(!isInk(QColor(245, 245, 245)));   // 离白 10 <= 25
}

void TestSupportPixels::isInkAlpha()
{
    QVERIFY(!isInk(QColor(0, 0, 0, 0)));       // 透明黑 over 白 = 白
    QVERIFY(isInk(QColor(0, 0, 0, 128)));      // 50% 黑 over 白 = 灰
    QVERIFY(isInk(QColor(0, 0, 0, 255), Qt::red));
    QVERIFY(!isInk(QColor(255, 255, 255, 0), Qt::red));
}

void TestSupportPixels::inkInDevice()
{
    QImage image = whiteImage(QSize(10, 10));
    fillBlock(image, QRect(4, 4, 2, 2), Qt::black);

    QCOMPARE(inkIn(image, QRect(4, 4, 2, 2)), 4);
    QCOMPARE(inkIn(image, QRect(0, 0, 2, 2)), 0);
    QCOMPARE(inkIn(image, QRect(3, 3, 4, 4)), 4);
    QCOMPARE(inkIn(image, QRect(-5, -5, 100, 100)), 4);   // clamp
}

void TestSupportPixels::inkInLogicalDpr()
{
    QImage image2x = whiteImage(QSize(20, 20));
    image2x.setDevicePixelRatio(2.0);
    fillBlock(image2x, QRect(8, 8, 4, 4), Qt::black);   // device 4×4
    QCOMPARE(inkInLogical(image2x, QRectF(4, 4, 2, 2), 2.0), 16);
    QCOMPARE(inkInLogical(image2x, QRectF(4, 4, 2, 2), 0.0), 16);   // 用 image DPR

    QImage image1x = whiteImage(QSize(20, 20));
    fillBlock(image1x, QRect(4, 4, 2, 2), Qt::black);
    QCOMPARE(inkInLogical(image1x, QRectF(4, 4, 2, 2), 1.0), 4);
}

void TestSupportPixels::inkAllBounds()
{
    QImage image = whiteImage(QSize(10, 10));
    fillBlock(image, QRect(4, 4, 2, 2), Qt::black);

    QCOMPARE(inkAll(image), 4);
    QCOMPARE(inkBounds(image), QRect(4, 4, 2, 2));

    QImage blank = whiteImage(QSize(10, 10));
    QCOMPARE(inkAll(blank), 0);
    QVERIFY(inkBounds(blank).isNull());
}

void TestSupportPixels::dprRectRounding()
{
    QCOMPARE(dprRect(QRectF(10, 20, 100, 50), 1.5), QRect(15, 30, 150, 75));
    QCOMPARE(dprRect(QRectF(10.4, 20.6, 100, 50), 1.5), QRect(15, 30, 151, 76));
    QCOMPARE(dprRect(QRectF(110, 70, -100, -50), 1.5), QRect(15, 30, 150, 75));
}

void TestSupportPixels::dprPointMapping()
{
    QCOMPARE(qchart_test::dprPoint(QPointF(10.4, 20.6), 1.5), QPoint(15, 30));
}

void TestSupportPixels::diffDeviceLogical()
{
    QImage a = whiteImage(QSize(20, 20));
    QImage b = a;
    b.setPixelColor(8, 8, Qt::black);

    QCOMPARE(diffInRect(a, b, QRect(0, 0, 20, 20)), 1);
    QCOMPARE(diffInRect(a, b, QRect(0, 0, 4, 4)), 0);
    QCOMPARE(diffInLogicalRect(a, b, QRectF(4, 4, 2, 2), 2.0), 1);
    QCOMPARE(diffInLogicalRect(a, b, QRectF(0, 0, 2, 2), 2.0), 0);

    QImage smaller(10, 10, QImage::Format_ARGB32_Premultiplied);
    smaller.fill(Qt::white);
    QCOMPARE(diffInRect(a, smaller, QRect(0, 0, 10, 10)), -1);
}

void TestSupportPixels::grabWidgetSize()
{
    QWidget widget;
    widget.resize(100, 80);
    widget.show();
    QCoreApplication::processEvents();

    const QImage image = grabWidget(&widget);
    const qreal dpr = widget.devicePixelRatioF();
    QVERIFY(!image.isNull());
    // 顶层窗口可能被平台强制最小尺寸（Windows 实测宽度 100→120），
    // 因此用实际 widget 尺寸断言，而不是请求尺寸。
    QCOMPARE(image.size(),
             QSize(qRound(widget.width() * dpr), qRound(widget.height() * dpr)));
    QCOMPARE(image.devicePixelRatio(), dpr);
}

void TestSupportPixels::artifacts()
{
    const QString path = qchart_test::artifactPath(QStringLiteral("sub/../x.png"));
    const QFileInfo info(path);
    QCOMPARE(info.fileName(), QStringLiteral("x.png"));   // 只取 basename，防路径穿越
    QVERIFY(info.absolutePath().endsWith(QStringLiteral("test_artifacts")));
    QVERIFY(info.absoluteDir().exists());

    const QString temp = qchart_test::tempDir();
    qInfo().noquote() << "tempDir:" << temp;
    QVERIFY2(QDir(temp).exists(), qPrintable(temp));
}
