// Fixtures.cpp —— 测试 support：图元构造器与常用夹具
#include "Fixtures.h"
#include "Pixels.h"

#include "QChartCamera.h"
#include "QChartCamera3D.h"
#include "QPainterChartRenderer.h"

#include <QImage>
#include <QtGlobal>

namespace qchart_test {

QChartPrimitive Prim::point(const QVector3D& num, const QColor& color, float markerSize)
{
    QChartPrimitive p;
    p.type = QChartPrimitive::Type::Point;
    p.numA = num;
    p.color = color;
    p.markerSize = markerSize;
    return p;
}

QChartPrimitive Prim::path(const QVector<QVector3D>& verts, const QColor& color,
                           float penWidth)
{
    QChartPrimitive p;
    p.type = QChartPrimitive::Type::Path;
    p.numVerts = verts;
    p.color = color;
    p.penWidth = penWidth;
    return p;
}

QChartPrimitive Prim::rect(const QRectF& numRect, const QColor& fill, float penWidth)
{
    QChartPrimitive p;
    p.type = QChartPrimitive::Type::Rect;
    p.numRect = numRect;
    p.fillColor = fill;
    p.color = fill;   // 不区分 fill/border 的后端兜底
    p.penWidth = penWidth;
    return p;
}

QChartPrimitive Prim::grid(const QVector<QVector3D>& verts, int rows, int cols,
                           const QColor& fill)
{
    QChartPrimitive p;
    p.type = QChartPrimitive::Type::Grid;
    p.numVerts = verts;
    p.rows = rows;
    p.cols = cols;
    p.fillColor = fill;
    p.color = fill;
    return p;
}

// ===== Layer2DFixture =====

Layer2DFixture::Layer2DFixture(qreal xMin, qreal xMax, qreal yMin, qreal yMax,
                               int tickCount)
    : axisX(nullptr, Qt::AlignBottom)
    , axisY(nullptr, Qt::AlignLeft)
    , layer(&axisX, &axisY)
{
    axisX.setRange(xMin, xMax);
    axisX.setTickCount(tickCount);
    axisX.setColor(Qt::black);
    axisY.setRange(yMin, yMax);
    axisY.setTickCount(tickCount);
    axisY.setColor(Qt::black);

    layer.setGridVisible(true);
    layer.setScenePlotArea(QRectF(0, 0, 400, 400));
    layer.setSceneBackground(Qt::white);
    layer.camera()->setViewRect(QRectF(xMin, yMin, xMax - xMin, yMax - yMin));

    projection = std::make_unique<QCartesianProjection>();
    layer.setSceneProjection(projection.get());
}

Layer2DFixture::~Layer2DFixture() = default;

void Layer2DFixture::setProjection(std::unique_ptr<QChartProjection> proj)
{
    projection = std::move(proj);
    if (!projection)
        projection = std::make_unique<QCartesianProjection>();
    layer.setSceneProjection(projection.get());
}

void Layer2DFixture::setPlotArea(const QRectF& plotArea)
{
    layer.setScenePlotArea(plotArea);
}

void Layer2DFixture::collectAxis()
{
    layer.collectAxisPrimitives();
}

void Layer2DFixture::collectSeries()
{
    layer.collectSeriesPrimitives();
}

QImage Layer2DFixture::renderCpu(const QSize& deviceSize, qreal dpr,
                                 const QColor& background)
{
    const QSize size(qMax(1, deviceSize.width()), qMax(1, deviceSize.height()));
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(qMax<qreal>(0.01, dpr));
    image.fill(background);

    QPainterChartRenderer renderer;
    renderer.render(layer.scene(), &image);
    return image;
}

QPointF Layer2DFixture::projectToPixel(const QVector3D& numeric) const
{
    return layer.camera()->project(numeric, layer.scene().plotArea).screen;
}

// ===== Layer3DFixture =====

Layer3DFixture::Layer3DFixture(const QCube& domain, QChartLayer3D::GridMode mode)
    : axisX(nullptr, Qt::AlignBottom)
    , axisY(nullptr, Qt::AlignLeft)
    , axisZ(nullptr, Qt::AlignBottom)
    , layer(&axisX, &axisY, &axisZ)
{
    axisX.setRange(domain.min.x(), domain.max.x());
    axisY.setRange(domain.min.y(), domain.max.y());
    axisZ.setRange(domain.min.z(), domain.max.z());
    for (QValueAxis* axis : {&axisX, &axisY, &axisZ}) {
        axis->setTickCount(5);
        axis->setColor(Qt::black);
    }

    layer.setProjection3D(&projection);
    layer.setDataBounds(domain);
    layer.setGridMode(mode);
    layer.setScene3DProjection(&projection);
    layer.setScene3DPlotArea(QRectF(0, 0, 400, 400));
    layer.setScene3DBackground(Qt::white);
    layer.camera3D()->setViewCube(domain);
    layer.camera3D()->fitCameraConfig(QRectF(0, 0, 400, 400), FitConstraint::FixedFov);
}

Layer3DFixture::~Layer3DFixture() = default;

void Layer3DFixture::collectAxis()
{
    layer.collectAxisPrimitives();
}

void Layer3DFixture::collectSeries()
{
    layer.collectSeriesPrimitives();
}

QImage Layer3DFixture::renderCpu(const QSize& deviceSize, qreal dpr,
                                 const QColor& background)
{
    const QSize size(qMax(1, deviceSize.width()), qMax(1, deviceSize.height()));
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(qMax<qreal>(0.01, dpr));
    image.fill(background);

    QPainterChartRenderer renderer;
    renderer.render(layer.scene3D(), &image);
    return image;
}

QPointF Layer3DFixture::worldToPixel(const QVector3D& world) const
{
    return layer.camera3D()->project(world, layer.scene3D().plotArea).screen;
}

// ===== WidgetFixture =====

WidgetFixture::WidgetFixture(const QSize& logicalSize, qreal xMin, qreal xMax,
                             qreal yMin, qreal yMax, int tickCount)
{
    widget = std::make_unique<QChartWidget>();
    axisX = new QValueAxis(widget.get(), Qt::AlignBottom);
    axisY = new QValueAxis(widget.get(), Qt::AlignLeft);
    axisX->setRange(xMin, xMax);
    axisX->setTickCount(tickCount);
    axisX->setColor(Qt::black);
    axisY->setRange(yMin, yMax);
    axisY->setTickCount(tickCount);
    axisY->setColor(Qt::black);

    layer = new QChartLayer(axisX, axisY, widget.get());
    layer->setGridVisible(true);

    widget->addAxis(axisX);
    widget->addAxis(axisY);
    widget->addLayer(layer);
    widget->resize(logicalSize);
}

WidgetFixture::~WidgetFixture() = default;

QImage WidgetFixture::grab()
{
    return grabWidget(widget.get());
}

// ===== Widget3DFixture =====

Widget3DFixture::Widget3DFixture(const QSize& logicalSize)
{
    widget = std::make_unique<QChartWidget3D>();
    widget->setProjection3D(&projection);
    widget->setDataBounds3D(QCube(QVector3D(-3, -3, -3), QVector3D(3, 3, 3)));
    widget->setGridMode3D(QChartLayer3D::GridMode::FaceLine);
    widget->resize(logicalSize);
}

Widget3DFixture::~Widget3DFixture() = default;

QImage Widget3DFixture::grab()
{
    return grabWidget(widget.get());
}

// ===== SceneFixture =====

SceneFixture::SceneFixture(const QRectF& viewRect, const QRectF& plotArea)
{
    projection = std::make_unique<QCartesianProjection>();
    camera.setViewRect(viewRect);
    scene.camera = &camera;
    scene.projection = projection.get();
    scene.plotArea = plotArea;
    scene.backgroundColor = Qt::white;
}

SceneFixture::~SceneFixture() = default;

int SceneFixture::addAxisSegment(QObject* owner)
{
    QChartSegment segment;
    segment.owner = owner;
    scene.axisSegments.append(segment);
    return scene.axisSegments.size() - 1;
}

int SceneFixture::addSeriesSegment(QObject* owner)
{
    QChartSegment segment;
    segment.owner = owner;
    scene.seriesSegments.append(segment);
    return scene.seriesSegments.size() - 1;
}

QChartSegment& SceneFixture::axisSegment(int index)
{
    Q_ASSERT(index >= 0 && index < scene.axisSegments.size());
    return scene.axisSegments[index];
}

QChartSegment& SceneFixture::seriesSegment(int index)
{
    Q_ASSERT(index >= 0 && index < scene.seriesSegments.size());
    return scene.seriesSegments[index];
}

QImage SceneFixture::renderCpu(const QSize& deviceSize, qreal dpr,
                               const QColor& background)
{
    const QSize size(qMax(1, deviceSize.width()), qMax(1, deviceSize.height()));
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(qMax<qreal>(0.01, dpr));
    image.fill(background);

    QPainterChartRenderer renderer;
    renderer.render(scene, &image);
    return image;
}

} // namespace qchart_test
