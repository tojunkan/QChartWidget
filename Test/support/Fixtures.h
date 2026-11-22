// Fixtures.h —— 测试 support：图元构造器与常用夹具
// 约定：
//   · 夹具按生产路径组装（真实轴/层/相机/投影），不 mock 核心类；
//   · 夹具不自带断言，期望留在具体测试；
//   · plotArea 一律 logical；renderCpu 返回 device-pixel image。
#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVector>
#include <QVector3D>
#include <memory>

#include "QCube.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include "QChartPrimitive.h"
#include "QChartScene.h"
#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QValueAxis.h"
#include "QCartesianProjection.h"
#include "QCartesianProjection3D.h"

class QChartProjection;

namespace qchart_test {

struct Prim {
    static QChartPrimitive point(const QVector3D& num, const QColor& color,
                                 float markerSize = 4.0f);
    static QChartPrimitive path(const QVector<QVector3D>& verts, const QColor& color,
                                float penWidth = 1.0f);
    static QChartPrimitive rect(const QRectF& numRect, const QColor& fill,
                                float penWidth = 1.0f);
    static QChartPrimitive grid(const QVector<QVector3D>& verts, int rows, int cols,
                                const QColor& fill);
};

/// 2D 轴 + 层 + 投影；轴是 layer 的构造参数，故轴必须声明在 layer 之前。
struct Layer2DFixture
{
    QValueAxis axisX;
    QValueAxis axisY;
    QChartLayer layer;
    std::unique_ptr<QChartProjection> projection;

    explicit Layer2DFixture(qreal xMin = -10.0, qreal xMax = 10.0,
                            qreal yMin = -10.0, qreal yMax = 10.0,
                            int tickCount = 5);
    ~Layer2DFixture();

    Layer2DFixture(const Layer2DFixture&) = delete;
    Layer2DFixture& operator=(const Layer2DFixture&) = delete;

    void setProjection(std::unique_ptr<QChartProjection> proj);
    void setPlotArea(const QRectF& plotArea);
    void collectAxis();
    void collectSeries();

    const QChartScene& scene() const { return layer.scene(); }
    QImage renderCpu(const QSize& deviceSize, qreal dpr = 1.0,
                     const QColor& background = Qt::white);
    QPointF projectToPixel(const QVector3D& numeric) const;
};

/// 3D 三轴 + layer3D + 直角投影；域盒 / 网格模式在构造时设定。
struct Layer3DFixture
{
    QValueAxis axisX;
    QValueAxis axisY;
    QValueAxis axisZ;
    QChartLayer3D layer;
    QCartesianProjection3D projection;

    explicit Layer3DFixture(const QCube& domain = QCube(QVector3D(-3, -3, -3),
                                                       QVector3D(3, 3, 3)),
                            QChartLayer3D::GridMode mode = QChartLayer3D::GridMode::FaceLine);
    ~Layer3DFixture();

    Layer3DFixture(const Layer3DFixture&) = delete;
    Layer3DFixture& operator=(const Layer3DFixture&) = delete;

    void collectAxis();
    void collectSeries();

    const QChartScene& scene() const { return layer.scene3D(); }
    QImage renderCpu(const QSize& deviceSize, qreal dpr = 1.0,
                     const QColor& background = Qt::white);
    QPointF worldToPixel(const QVector3D& world) const;
};

/// QChartWidget + 双轴 + layer；轴/层由 widget 持有。
struct WidgetFixture
{
    std::unique_ptr<QChartWidget> widget;
    QValueAxis* axisX = nullptr;
    QValueAxis* axisY = nullptr;
    QChartLayer* layer = nullptr;

    explicit WidgetFixture(const QSize& logicalSize = QSize(400, 300),
                           qreal xMin = -10.0, qreal xMax = 10.0,
                           qreal yMin = -10.0, qreal yMax = 10.0,
                           int tickCount = 5);
    ~WidgetFixture();

    WidgetFixture(const WidgetFixture&) = delete;
    WidgetFixture& operator=(const WidgetFixture&) = delete;

    QChartWidget* chartWidget() const { return widget.get(); }
    QImage grab();
};

/// QChartWidget3D + 直角投影 + 域盒。
struct Widget3DFixture
{
    QCartesianProjection3D projection;
    std::unique_ptr<QChartWidget3D> widget;

    explicit Widget3DFixture(const QSize& logicalSize = QSize(400, 300));
    ~Widget3DFixture();

    Widget3DFixture(const Widget3DFixture&) = delete;
    Widget3DFixture& operator=(const Widget3DFixture&) = delete;

    QChartWidget3D* chartWidget3D() const { return widget.get(); }
    QImage grab();
};

/// 手工装配的渲染场景（不经过 layer），供 renderer 级测试使用。
struct SceneFixture
{
    QChartCamera camera;
    std::unique_ptr<QChartProjection> projection;
    QChartScene scene;

    explicit SceneFixture(const QRectF& viewRect = QRectF(-10, -10, 20, 20),
                          const QRectF& plotArea = QRectF(0, 0, 400, 400));
    ~SceneFixture();

    SceneFixture(const SceneFixture&) = delete;
    SceneFixture& operator=(const SceneFixture&) = delete;

    int addAxisSegment(QObject* owner = nullptr);
    int addSeriesSegment(QObject* owner = nullptr);
    QChartSegment& axisSegment(int index);
    QChartSegment& seriesSegment(int index);

    QChartCamera& chartCamera() { return camera; }
    QChartScene& chartScene() { return scene; }

    QImage renderCpu(const QSize& deviceSize, qreal dpr = 1.0,
                     const QColor& background = Qt::white);
};

} // namespace qchart_test
