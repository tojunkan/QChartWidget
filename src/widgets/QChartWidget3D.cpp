// QChartWidget3D.cpp —— 3D 图表控件实现（批次 B2：轻量 3D 容器）
#include "QChartWidget3D.h"
#include "QCartesianProjection3D.h"
#include <QScopedValueRollback>
#include "QChartCamera3D.h"
#include "QChartProjection3D.h"
#include "QPainterChartRenderer.h"
#include "QOpenGLChartRenderer.h"
#include <QImage>
#include <QPainter>
#include <QMouseEvent>     // 4f：交互接线
#include <QWheelEvent>
#include <QtMath>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(logWidget3D, "chart.widget3d")

// ===== 构造 / 析构 =====

QChartWidget3D::QChartWidget3D(QWidget* parent)
    : QChartAbstractWidget(ChartDimension::D3, parent), m_projection3D(std::make_unique<QCartesianProjection3D>())
{
    // 默认三轴（2D QValueAxis 实例，3D 数值化共用）
    auto* axisX = new QValueAxis(this, Qt::AlignBottom);
    auto* axisY = new QValueAxis(this, Qt::AlignLeft);
    auto* axisZ = new QValueAxis(this, Qt::AlignBottom);
    for (QValueAxis* a : {axisX, axisY, axisZ}) {
        a->setRange(0.0, 10.0);
        a->setTickCount(5);
        a->setColor(Qt::black);
    }
    setLayer(new QChartLayer3D(axisX, axisY, axisZ, this));
}

QChartWidget3D::~QChartWidget3D() { unsetLayer(); }

QChartAbstractWidget::Attachment QChartWidget3D::prepareAttachment(QChartAbstractLayer* candidate)
{
    auto* target = dynamic_cast<QChartLayer3D*>(candidate);
    if (!target || !target->axes3D()) return {};
    const auto box = target->axes3D()->dataBounds();
    if (!box.isValid()) return {};
    const auto view = m_projection3D->computeViewCube(box.min, box.max);
    if (!view.isValid()) return {};
    return [this, target, view] {
        target->setProjection3D(m_projection3D.get());
        track(connect(target, &QChartLayer3D::viewChanged, this, forAttachment([this](const QCube& cube) { updateAxes(cube); })));
        for (auto* axis : axes())
            track(connect(axis, &QChartAxis::rangeChanged, this, forAttachment([this](qreal, qreal) {
                if (m_cameraTriggered || axes().isEmpty()) return;
                const auto box = dataBounds3D();
                const auto view = m_projection3D->computeViewCube(box.min, box.max);
                if (view.isValid()) layer3D()->setViewCube(view);
            })));
        target->setViewCube(view);
    };
}

void QChartWidget3D::setProjection3D(std::unique_ptr<QChartProjection3D> proj)
{
    if (structureLocked() || !proj) return;
    if (auto* target = layer3D()) {
        target->setSceneProjection(proj.get());
        for (auto& seg : target->scene().seriesSegments) seg.cartValid = false;
        target->invalidateAxis();
    }
    m_projection3D = std::move(proj);
    if (!axes().isEmpty()) updateAxes(viewCube());
    emit projectionChanged(m_projection3D.get());
    scheduleRepaint();
}

QChartAxis* QChartWidget3D::axisX3D() const { return axes().value(0); }
QChartAxis* QChartWidget3D::axisY3D() const { return axes().value(1); }
QChartAxis* QChartWidget3D::axisZ3D() const { return axes().value(2); }

// ===== 域盒 =====

void QChartWidget3D::setDataBounds3D(const QCube& box)
{
    if (axes().isEmpty() || !box.isValid()) return;
    {
        QScopedValueRollback<bool> guard(m_cameraTriggered, true);
        layer3D()->setDataBounds(box);
    }   // 4c：QCube 主签名（数值落三轴范围）
    fitWorld();
}

QCube QChartWidget3D::dataBounds3D() const
{
    // 4c：数据域访问器（QCube）——按需从 layer3D 的三轴组装，无长期持有
    return (layer3D() && layer3D()->axes3D()) ? layer3D()->axes3D()->dataBounds() : QCube();
}

void QChartWidget3D::clearDataBounds3D()
{
    if (layer3D())
        layer3D()->setDataBounds(QCube(QVector3D(0, 0, 0), QVector3D(10, 10, 10)));   // 4c：QCube 默认盒
    fitWorld();
}

// ===== 投影 =====


// ===== 网格模式（批次2 B：转发 layer3D）=====

void QChartWidget3D::setGridMode3D(QChartLayer3D::GridMode m)
{
    // 置脏唯一通路：setGridMode 内 emit gridChanged → invalidateAxis
    if (layer3D())
        layer3D()->setGridMode(m);   // Box 仅 Cartesian3D：非直角投影时图层 qWarning 并回退 FaceLine
}

QChartLayer3D::GridMode QChartWidget3D::gridMode3D() const
{
    return layer3D() ? layer3D()->gridMode() : QChartLayer3D::GridMode::FaceLine;
}

// ===== fit / 坐标 =====

void QChartWidget3D::fitWorld()
{
    if (axes().isEmpty()) return;
    QChartCamera3D* cam = layer3D()->camera3D();
    if (!cam) return;

    // 4d①：autoFit 门——关闭时不做自动重算（相机零触碰，保留用户手调参数）
    if (!cam->autoFit())
        return;

    // 4d②：数据域（三轴组装）→ World 盒（非恒等投影须采样；Cartesian3D 下采样结果等于原盒）
    //       → 外扩 6% → 数据锚点 viewCube
    const QCube box = dataBounds3D();
    const QCube dataBox = box.isValid() ? box : QCube(QVector3D(0, 0, 0), QVector3D(10, 10, 10));
    QCube world = dataBox;
    if (m_projection3D)
        world = m_projection3D->computeViewCube(dataBox.min, dataBox.max);
    if (!world.isValid())
        world = dataBox;
    const QVector3D pad = world.size() * 0.06f;   // 外扩 6%（对 World 盒）

    // 本次相机变化由数值侧驱动 → 抑制反算回轴（否则外扩会写进轴范围）
    m_cameraTriggered = true;
    layer3D()->setViewCube(QCube(world.min - pad, world.max + pad));

    // 4d②：镜头解算并入相机 fitCameraConfig（近远面由相机按内切值收尾）
    cam->fitCameraConfig(plotArea(), FitConstraint::FixedFov);

    // 姿态复位（widget 策略，非相机 fit 职责）
    if (qAbs(cam->yaw() - 45.0) > 0.5) cam->setYaw(45.0);
    if (qAbs(cam->pitch() - 30.0) > 0.5) cam->setPitch(30.0);
    m_cameraTriggered = false;
}

// ===== 4e：像素侧驱动（plotArea 变化 → 仅重解算镜头）=====

void QChartWidget3D::onPlotAreaChanged(const QRectF& newPlotArea)
{
    Q_UNUSED(newPlotArea);
    QChartCamera3D* cam = layer3D() ? layer3D()->camera3D() : nullptr;
    if (!cam) return;
    if (!cam->autoFit()) return;   // 4d 开关语义一致：关闭时零触碰（保留用户手调参数）
    // 仅重解算镜头：plotArea 宽比 → 窄边临界半视角 → distance/fov/near/far（不改锚点/姿态）
    ++m_plotAreaFitCount;   // 像素侧驱动次数（hook 实跑一次解算；宽视口下常为幂等无变化）
    if (cam->fitCameraConfig(plotArea(), FitConstraint::FixedFov))
        ++m_plotAreaFitChangeCount;   // 其中真正改变镜头的次数（竖高视口 → 相机后退）
}

// ===== 4f：鼠标交互接线（事件 → 既有相机 API；不动 4a–4e 机制）=====

// 滚轮 → dolly 因子：120/格 → 1.10 倍；上滚（正值）放大（视野盒收缩 → factor < 1）
qreal QChartWidget3D::wheelDollyFactor(int angleDeltaY)
{
    if (angleDeltaY == 0) return 1.0;
    return qPow(1.10, -qreal(angleDeltaY) / 120.0);
}

void QChartWidget3D::onMousePress(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton)                       m_drag3D = Drag3D::Orbit;
    else if (e->button() == Qt::MiddleButton || e->button() == Qt::RightButton) m_drag3D = Drag3D::Pan;
    else return;
    m_lastPixel = e->position();
}

void QChartWidget3D::onMouseMove(QMouseEvent* e)
{
    QChartCamera3D* cam = camera3D();
    if (!cam || m_drag3D == Drag3D::None) return;
    const QPointF pos = e->position();
    const QPointF d = pos - m_lastPixel;
    m_lastPixel = pos;
    if (qFuzzyIsNull(d.x()) && qFuzzyIsNull(d.y())) return;

    if (m_drag3D == Drag3D::Orbit) {
        cam->orbit(orbitYawDelta(d.x()), orbitPitchDelta(d.y()));   // 相机内部钳制 pitch ±89°
        scheduleRepaint();
        return;
    }
    // Pan（中键/右键）：平移视野盒中心（panViewCube）——不改盒尺寸、不触发 fit
    const QRectF pa = plotArea();
    if (pa.width() <= 0.0 || pa.height() <= 0.0) return;
    const QVector3D size = cam->viewCubeSize();
    const qreal kx = size.x() / pa.width();
    const qreal ky = size.y() / pa.height();
    if (qFuzzyIsNull(kx) && qFuzzyIsNull(ky)) return;
    cam->panViewCube(-d.x() * kx, d.y() * ky);   // 拖动内容：中心反向平移（屏向下 → 世界 +Y）
    scheduleRepaint();   // 相机 viewChanged 已触发层转发 → widget updateAxes 反算三轴
}

void QChartWidget3D::onMouseRelease(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton || e->button() == Qt::RightButton)
        m_drag3D = Drag3D::None;
}

void QChartWidget3D::onWheel(QWheelEvent* e)
{
    QChartCamera3D* cam = camera3D();
    if (!cam) return;
    const qreal f = wheelDollyFactor(e->angleDelta().y());
    if (qFuzzyCompare(f, 1.0)) return;
    const QCube before = cam->viewCube();

    cam->dolly(f);                                            // 改视野盒尺寸（既有入口）
    if (cam->viewCube().min == before.min && cam->viewCube().max == before.max) return;   // 无变化 → 无联动
    // autoFit 联动：开 → 既有 fit 路径重算 distance/near/far（不改锚点、不复位姿态）；关 → 保留手调参数
    if (cam->autoFit()) {
        ++m_interactionFitCount;                              // 诊断计数（每次 dolly 后一次解算）
        cam->fitCameraConfig(plotArea(), FitConstraint::FixedFov);
    }
    scheduleRepaint();   // 相机 viewChanged（dolly/fit）已触发层转发 → widget updateAxes 反算三轴
}

QPointF QChartWidget3D::worldToPixel(const QVector3D& w) const
{
    const QChartCamera3D* cam = layer3D() ? layer3D()->camera3D() : nullptr;
    if (!cam) return QPointF(qQNaN(), qQNaN());
    return cam->project(w, plotArea()).screen;
}

QCube QChartWidget3D::viewCube() const
{
    const QChartCamera3D* cam = layer3D() ? layer3D()->camera3D() : nullptr;
    return cam ? cam->viewCube() : QCube();
}

void QChartWidget3D::setViewCube(const QCube& box)
{
    if (QChartCamera3D* cam = layer3D() ? layer3D()->camera3D() : nullptr) {
        cam->setViewCube(box);
        cam->resetNearFar();
    }
}

// 相机视野盒（World 空间盒）→ 三轴范围（Numeric 空间）反算——镜像 2D QChartWidget::updateAxes。
// 由 layer3D 的 viewChanged 触发（dolly/pan/fit 后）；fitWorld 期间由 m_cameraTriggered 抑制。
void QChartWidget3D::updateAxes(const QCube& viewCube)
{
    if (m_cameraTriggered || axes().isEmpty()) return;
    QScopedValueRollback<bool> guard(m_cameraTriggered, true);
    if (!m_projection3D || !viewCube.isValid()) return;
    const QCube dataBox = m_projection3D->computeDataBounds(viewCube);   // 恒等→原盒；否则 5³ 采样
    if (!dataBox.isValid()) return;
    if (layer3D()) {
        if (auto* a = layer3D()->axisX()) a->setRange(dataBox.min.x(), dataBox.max.x());
        if (auto* a = layer3D()->axisY()) a->setRange(dataBox.min.y(), dataBox.max.y());
        if (auto* a = layer3D()->axisZ()) a->setRange(dataBox.min.z(), dataBox.max.z());
    }
    scheduleRepaint();
}
