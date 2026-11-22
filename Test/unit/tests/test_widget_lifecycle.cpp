// test_widget_lifecycle.cpp —— S0：2D/3D 生命周期矩阵（W1–W15、W17）
// 新契约：2D attached 轴必须是 widget 的子对象；addAxis/addLayer 拒绝违规构造并 qWarning。
#include "test_widget_lifecycle.h"

#include <QtTest>
#include <QImage>
#include <QPointer>
#include <QRegularExpression>
#include <QVector3D>
#include <memory>

#include "Events.h"
#include "GL.h"
#include "Pixels.h"
#include "QCube.h"
#include "QChartCamera.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include "QChartScatterSeries3D.h"
#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QPolarProjection.h"
#include "QScatterSeries.h"
#include "QValueAxis.h"

using namespace qchart_test;

namespace {

const char* kAxisDestroyedWarning =
    "QChartWidget: axis.*destroyed while still registered/attached.*";

void configure2D(QValueAxis& axisX, QValueAxis& axisY,
                 qreal xMin = -10.0, qreal xMax = 10.0,
                 qreal yMin = -10.0, qreal yMax = 10.0)
{
    axisX.setRange(xMin, xMax);
    axisY.setRange(yMin, yMax);
    axisX.setTickCount(5);
    axisY.setTickCount(5);
    axisX.setColor(Qt::black);
    axisY.setColor(Qt::black);
}

void configure3D(QValueAxis& axisX, QValueAxis& axisY, QValueAxis& axisZ)
{
    axisX.setRange(-3.0, 3.0);
    axisY.setRange(-3.0, 3.0);
    axisZ.setRange(-3.0, 3.0);
    for (QValueAxis* axis : {&axisX, &axisY, &axisZ}) {
        axis->setTickCount(5);
        axis->setColor(Qt::black);
    }
}

} // namespace

void TestWidgetLifecycle::widgetOwnsLayerAndAxes()
{
    // W1：layer/axes 都是 widget 的 QObject 子对象；widget 销毁时一并销毁。
    auto* widget = new QChartWidget;
    auto* axisX = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY, widget);
    layer->setGridVisible(true);

    widget->addAxis(axisX);
    widget->addAxis(axisY);
    widget->addLayer(layer);

    widget->resize(400, 300);
    widget->show();
    processEvents(50);
    QVERIFY(!grabWidget(widget).isNull());

    QPointer<QChartLayer> layerGuard(layer);
    delete widget;
    QVERIFY(layerGuard.isNull());
}

void TestWidgetLifecycle::layerDestroyedBeforeWidget()
{
    // W2：layer 无 parent 且先于 widget 销毁；m_layer 是 QPointer。
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget.addAxis(axisX);
    widget.addAxis(axisY);
    widget.addLayer(layer);

    QPointer<QChartLayer> layerGuard(layer);
    delete layer;
    QVERIFY(layerGuard.isNull());

    // 作用域结束：widget 析构看到 m_layer 为空，不再访问已释放 layer。
}

void TestWidgetLifecycle::layerDestroyedWithPendingPaint()
{
    // W3：layer 先销毁，widget 仍有 paint；m_layer 为空后 paint 安全返回。
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget.addAxis(axisX);
    widget.addAxis(axisY);
    widget.addLayer(layer);

    widget.resize(400, 300);
    widget.show();
    processEvents(50);

    QPointer<QChartLayer> layerGuard(layer);
    delete layer;
    QVERIFY(layerGuard.isNull());

    widget.update();
    processEvents(0);
    QVERIFY(!grabWidget(&widget).isNull());
}

void TestWidgetLifecycle::axisDestroyedBeforeLayerCollect()
{
    // W4：attached axis 先销毁 → QWARNING + registry 撤轴 + layer QPointer 置空 + collect 降级。
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget.addAxis(axisX);
    widget.addAxis(axisY);
    widget.addLayer(layer);

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QString::fromLatin1(kAxisDestroyedWarning)));
    delete axisX;

    QVERIFY(layer->axisX() == nullptr);
    layer->collectAxisPrimitives();   // 空轴降级，不崩

    delete layer;   // 先于 widget；widget 仍拥有 axisY
}

void TestWidgetLifecycle::axisDestroyedBeforeWidgetRelayout()
{
    // W5：attached axis 先销毁 → QWARNING + relayout/paint 不崩。
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget.addAxis(axisX);
    widget.addAxis(axisY);
    widget.addLayer(layer);

    widget.resize(400, 300);
    widget.show();
    processEvents(50);

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QString::fromLatin1(kAxisDestroyedWarning)));
    delete axisX;
    QVERIFY(layer->axisX() == nullptr);

    widget.resize(420, 320);
    QVERIFY(!grabWidget(&widget).isNull());

    delete layer;
}

void TestWidgetLifecycle::seriesDestroyedBeforeLayerCollect()
{
    // W6：series 生命周期尚未纳入新契约（仍为裸指针），预期继续红。
    QValueAxis axisX(nullptr, Qt::AlignBottom);
    QValueAxis axisY(nullptr, Qt::AlignLeft);
    configure2D(axisX, axisY);

    QChartLayer layer(&axisX, &axisY);
    layer.setScenePlotArea(QRectF(0, 0, 400, 400));

    auto* series = new QScatterSeries(QStringLiteral("s"));
    series->append(0.0, 0.0);
    layer.addSeries(series);

    QPointer<QChartSeries> seriesGuard(series);
    delete series;
    QVERIFY(seriesGuard.isNull());

    layer.collectSeriesPrimitives();   // 预期红：m_series 里仍是悬垂指针
}

void TestWidgetLifecycle::seriesDestroyedWithPendingPaint()
{
    // W7：series 先销毁，随后 paint；预期继续红（series 未纳入新契约）。
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget.addAxis(axisX);
    widget.addAxis(axisY);
    widget.addLayer(layer);

    auto* series = new QScatterSeries(QStringLiteral("s"));
    series->append(0.0, 0.0);
    layer->addSeries(series);

    widget.resize(400, 300);
    widget.show();
    processEvents(50);

    layer->invalidateSeries(series);
    QPointer<QChartSeries> seriesGuard(series);
    delete series;
    QVERIFY(seriesGuard.isNull());

    widget.update();
    processEvents(0);
    QVERIFY(!grabWidget(&widget).isNull());   // 预期红：collectSeriesPrimitives 读悬垂 series

    delete layer;
}

void TestWidgetLifecycle::widgetDestroyedBeforeLayer()
{
    // W8：widget 先于 layer 销毁；teardown 静默，layer 之后置脏不回调 widget。
    auto* widget = new QChartWidget;
    auto* axisX = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget->addAxis(axisX);
    widget->addAxis(axisY);
    widget->addLayer(layer);

    delete widget;

    QVERIFY(layer->axisX() == nullptr);   // 轴是 widget 子对象，已随 widget 销毁
    QVERIFY(layer->axisY() == nullptr);
    layer->invalidateAxis();              // scheduleRepaint 已解绑
    delete layer;
}

void TestWidgetLifecycle::layerReplacementDisconnectsOldView()
{
    // W9：同轴换层；旧层 viewChanged 必须断开，不得驱动新层轴。
    QChartWidget widget;
    auto* axisX = new QValueAxis(&widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(&widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY, -10.0, 10.0, -10.0, 10.0);

    QChartLayer layerA(axisX, axisY);
    QChartLayer layerB(axisX, axisY);
    widget.addLayer(&layerA);
    widget.addLayer(&layerB);

    const QRectF before = layerB.numericBoundsFromAxes();
    layerA.camera()->panViewCartesian(1.0, 0.0);
    QCOMPARE(layerB.numericBoundsFromAxes(), before);
}

void TestWidgetLifecycle::projectionReplacedWithPendingPaint()
{
    // W10：换 projection 后仍有 paint。
    auto* widget = new QChartWidget;
    auto* axisX = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY);   // 无 parent
    widget->addAxis(axisX);
    widget->addAxis(axisY);
    widget->addLayer(layer);

    widget->resize(400, 300);
    widget->show();
    processEvents(50);

    widget->setProjection(std::make_unique<QPolarProjection>());
    widget->update();
    processEvents(0);
    QVERIFY(!grabWidget(widget).isNull());

    delete widget;   // layer 仍活着；轴随 widget 销毁
    delete layer;
}

void TestWidgetLifecycle::glHostDestroyedWithWidget()
{
    // W11：GL host/renderer 随 widget 销毁；无 GL 环境跳过（环境性 skip）。
    if (!hasRealGL())
        QSKIP("no GL 4.3 Core context");

    auto* widget = new QChartWidget;
    auto* axisX = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY, widget);
    widget->addAxis(axisX);
    widget->addAxis(axisY);
    widget->addLayer(layer);

    widget->setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    widget->resize(400, 300);
    widget->show();
    processEvents(100);
    QVERIFY(!grabWidget(widget).isNull());

    delete widget;
}

void TestWidgetLifecycle::widget3DOwnsLayerAndAxes()
{
    // W12：3D widget 拥有 layer3D/axes；正常析构。
    auto* widget = new QChartWidget3D;
    widget->setDataBounds3D(QCube(QVector3D(-3, -3, -3), QVector3D(3, 3, 3)));
    widget->resize(400, 300);
    widget->show();
    processEvents(50);
    QVERIFY(!grabWidget(widget).isNull());

    QPointer<QChartLayer3D> layerGuard(widget->layer3D());
    delete widget;
    QVERIFY(layerGuard.isNull());
}

void TestWidgetLifecycle::widget3DLayerDestroyedBeforeWidget()
{
    // W13：3D layer 先于 widget 销毁，widget 随后 paint；3D 仍为裸指针，预期红。
    auto* widget = new QChartWidget3D;
    widget->resize(400, 300);
    widget->show();
    processEvents(50);

    auto* layer = widget->layer3D();
    QPointer<QChartLayer3D> layerGuard(layer);
    delete layer;
    QVERIFY(layerGuard.isNull());

    widget->update();
    processEvents(0);
    QVERIFY(!grabWidget(widget).isNull());   // 预期红：m_layer3D / m_layer 悬垂

    delete widget;
}

void TestWidgetLifecycle::widget3DSeriesDestroyedBeforeCollect()
{
    // W14：3D series 先于 layer 销毁，随后 collect；3D series 仍为裸指针，预期红。
    QValueAxis axisX(nullptr, Qt::AlignBottom);
    QValueAxis axisY(nullptr, Qt::AlignLeft);
    QValueAxis axisZ(nullptr, Qt::AlignBottom);
    configure3D(axisX, axisY, axisZ);

    QChartLayer3D layer(&axisX, &axisY, &axisZ);
    layer.setScene3DPlotArea(QRectF(0, 0, 400, 400));

    auto* series = new QChartScatterSeries3D(QStringLiteral("s"));
    series->append(0.0, 0.0, 0.0);
    layer.addSeries3D(series);

    QPointer<QChartSeries3D> seriesGuard(series);
    delete series;
    QVERIFY(seriesGuard.isNull());

    layer.collectSeriesPrimitives();   // 预期红：m_series3D 悬垂
}

void TestWidgetLifecycle::parentAndMemberDoubleOwnership()
{
    // W15：GL host 同时被 unique_ptr 与 QObject parent 持有；断言只销毁一次且 parent 正确。
    if (!hasRealGL())
        QSKIP("no GL 4.3 Core context");

    auto* widget = new QChartWidget;
    auto* axisX = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY = new QValueAxis(widget, Qt::AlignLeft);
    configure2D(*axisX, *axisY);

    auto* layer = new QChartLayer(axisX, axisY, widget);
    widget->addAxis(axisX);
    widget->addAxis(axisY);
    widget->addLayer(layer);

    widget->setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    widget->resize(400, 300);
    widget->show();
    processEvents(100);

    QWidget* host = widget->glHostWidget();
    QVERIFY(host != nullptr);
    QCOMPARE(host->parentWidget(), static_cast<QWidget*>(widget));

    QPointer<QWidget> hostGuard(host);
    delete widget;
    QVERIFY(hostGuard.isNull());
}

void TestWidgetLifecycle::layerBoundToForeignAxes()
{
    // W17：widget 已登记 Axis1/2，layer 绑定 Axis3/4 → 新契约拒绝 layer + QWARNING。
    auto* widget = new QChartWidget;
    auto* axisX1 = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY1 = new QValueAxis(widget, Qt::AlignLeft);
    auto* axisX2 = new QValueAxis(widget, Qt::AlignBottom);
    auto* axisY2 = new QValueAxis(widget, Qt::AlignLeft);
    configure2D(*axisX1, *axisY1, -10.0, 10.0, -10.0, 10.0);
    configure2D(*axisX2, *axisY2, -2.0, 2.0, -2.0, 2.0);

    QChartLayer layer(axisX2, axisY2);   // 外来轴（但 parent=widget，合法）
    widget->addAxis(axisX1);
    widget->addAxis(axisY1);

    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(QStringLiteral("QChartWidget::addLayer: registered axes do not match.*")));
    widget->addLayer(&layer);

    QVERIFY(widget->layer() == nullptr);          // layer 被拒绝，不 attach
    QVERIFY(widget->axes().size() == 2);          // registry 未被合并
    QVERIFY(widget->axes().contains(axisX1));
    QVERIFY(widget->axes().contains(axisY1));

    delete widget;   // axisX2/axisY2 随 widget 销毁；layer 栈对象随后析构
}