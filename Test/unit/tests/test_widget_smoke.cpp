// test_widget_smoke.cpp —— S0 竖线冒烟：CPU widget→layer→axis→renderer→像素
#include "test_widget_smoke.h"

#include <QtTest>
#include <QImage>
#include <QtMath>

#include "Events.h"
#include "Pixels.h"
#include "QChartLayer.h"
#include "QChartWidget.h"
#include "QValueAxis.h"

using namespace qchart_test;

void TestWidgetSmoke::cpuContainerRenders()
{
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    axisX->setRange(-10.0, 10.0);
    axisX->setTickCount(5);
    axisX->setColor(Qt::black);
    axisY->setRange(-10.0, 10.0);
    axisY->setTickCount(5);
    axisY->setColor(Qt::black);

    auto* layer = new QChartLayer(axisX, axisY, &widget);
    layer->setGridVisible(true);

    widget.addAxis(axisX);
    widget.addAxis(axisY);
    widget.addLayer(layer);
    widget.resize(400, 300);
    widget.show();
    processEvents(100);

    QVERIFY(widget.isVisible());
    const QRectF plotArea = widget.plotArea();
    QVERIFY(!plotArea.isEmpty());
    QVERIFY(QRectF(widget.rect()).contains(plotArea));

    const qreal dpr = widget.devicePixelRatioF();
    const QImage image = grabWidget(&widget);
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(),
             QSize(qRound(widget.width() * dpr), qRound(widget.height() * dpr)));

    // plotArea 内必须有墨（网格/轴脊）
    QVERIFY(inkIn(image, dprRect(plotArea, dpr)) > 0);

    // 左边框轴带、下边框轴带必须有墨（外层 drawExternalContent 绘制）
    const QRectF leftBand(0.0, plotArea.top(), plotArea.left(), plotArea.height());
    const QRectF bottomBand(plotArea.left(), plotArea.bottom(),
                            plotArea.width(), widget.height() - plotArea.bottom());
    QVERIFY(inkIn(image, dprRect(leftBand, dpr)) > 0);
    QVERIFY(inkIn(image, dprRect(bottomBand, dpr)) > 0);

    // 右下 5×5 logical 角落应保持纯背景（无边框轴墨迹）
    const QRectF corner(widget.width() - 5.0, widget.height() - 5.0, 5.0, 5.0);
    QCOMPARE(inkIn(image, dprRect(corner, dpr)), 0);

    QCOMPARE(widget.renderBackend(), QChartAbstractWidget::RenderBackend::QPainter);
    QVERIFY(widget.glHostWidget() == nullptr);
    QVERIFY(layer->collectCount() >= 1);
}
