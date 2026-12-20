#include "QChartAbstractWidget.h"
#include "QChartDebug.h"
#include "QChartAbstractLayer.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include "QChartProjection.h"
#include "QChartProjection3D.h"
#include "QChartPlotAreaLayout.h"
#include "QPainterChartRenderer.h"
#include "QOpenGLChartRenderer.h"
#include "GlPlotWidget.h"
#include <QPainter>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <QImage>
#include <QtMath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QLoggingCategory>
#include <cmath>

Q_LOGGING_CATEGORY(logAbstractWidget, "chart.abstractwidget")

namespace {

bool finiteRect(const QRectF& r)
{
    return r.isValid() && std::isfinite(r.left()) && std::isfinite(r.top())
        && std::isfinite(r.width()) && std::isfinite(r.height());
}

bool finiteCube(const QCube& c)
{
    return c.isValid()
        && std::isfinite(c.min.x()) && std::isfinite(c.min.y()) && std::isfinite(c.min.z())
        && std::isfinite(c.max.x()) && std::isfinite(c.max.y()) && std::isfinite(c.max.z());
}

} // namespace

#include "QCartesianProjection.h"
#include "QCartesianProjection3D.h"

using namespace chart_config;

QChartAbstractWidget::QChartAbstractWidget(ChartDimension dimension, QWidget* parent)
    : QWidget(parent), m_dimension(dimension)
{
    m_config.current.dimension = dimension;
    if (dimension == ChartDimension::D2)
        m_config.current.projection.mapping = std::make_shared<QCartesianProjection>();
    else
        m_config.current.projection.mapping = std::make_shared<QCartesianProjection3D>();
    m_current.widget = m_config.pending = m_config.current;
    setMouseTracking(true);
    setMinimumSize(200, 150);
    m_cpuRenderer = std::make_unique<QPainterChartRenderer>();

    m_plotAreaLayout = new QChartPlotAreaLayout(nullptr, this);
    setLayout(m_plotAreaLayout);
}

QChartAbstractWidget::~QChartAbstractWidget()
{

    detach();
    if (m_glHost && m_glRenderer) {
        m_glHost->makeCurrent();
        m_glRenderer->clearBatches();
    }

    if (m_plotAreaLayout)
        m_plotAreaLayout->setHost(nullptr);
}

void QChartAbstractWidget::setInteractionEnabled(bool on)
{
    if (m_interactionEnabled == on) return;
    m_interactionEnabled = on;
    if (!on) endInteraction();
}

void QChartAbstractWidget::setRenderBackend(RenderBackend backend)
{
    if (structureLocked() || m_renderBackend == backend) return;

    if (backend == RenderBackend::OpenGL) {

        if (!m_glRenderer)
            m_glRenderer = std::make_unique<QOpenGLChartRenderer>();
        if (!m_glHost) {
            m_glHost = std::make_unique<GlPlotWidget>(this);
        }
        m_renderBackend = RenderBackend::OpenGL;
        m_layoutDirty = true;

        if (m_plotAreaLayout) {
            m_plotAreaLayout->setHost(m_glHost.get());
            m_plotAreaLayout->setPlotArea(plotArea().isEmpty() ? calculatePlotArea().toRect()
                                                               : plotArea().toRect());
            m_plotAreaLayout->invalidate();
        }
        m_glHost->show();
    } else {

        if (m_plotAreaLayout)
            m_plotAreaLayout->setHost(nullptr);
        if (m_glHost && m_glRenderer) {
            m_glHost->makeCurrent();
            m_glRenderer->clearBatches();
        }
        m_glHost.reset();
        m_glRenderer.reset();
        m_renderBackend = RenderBackend::QPainter;
    }
    scheduleRepaint();
}

QChartAbstractLayer* QChartAbstractWidget::layer() const
{
    return m_layer.data();
}

void QChartAbstractWidget::setMargins(qreal left, qreal top, qreal right, qreal bottom)
{
    if (!canEdit() || !qIsFinite(left) || !qIsFinite(top)
        || !qIsFinite(right) || !qIsFinite(bottom)) return;
    m_config.pending.layout.margins = QMarginsF(left, top, right, bottom);
    reserve();
}


void QChartAbstractWidget::layoutGlHost()
{

    if (m_plotAreaLayout) {
        m_plotAreaLayout->setPlotArea(plotArea().toRect());
        m_plotAreaLayout->invalidate();
    }
}

void QChartAbstractWidget::renderLayers(QPaintDevice* device)
{
    if (!plotArea().isValid() || !m_cpuRenderer || !validateBinding()) return;
    auto scene = m_layer->collect(plotArea(), sceneBackgroundColor());
    if (m_layer) m_cpuRenderer->render(scene, device);
}

void QChartAbstractWidget::renderLayersGL(QPaintDevice* device)
{
    if (!plotArea().isValid() || !m_glRenderer || !validateBinding()) return;

    qreal labelDpr = 1.0;
    if (const QWidget* wgt = dynamic_cast<const QWidget*>(device))
        labelDpr = wgt->devicePixelRatioF();
    const QSize devSize(qMax(1, qCeil(plotArea().width() * labelDpr)),
                        qMax(1, qCeil(plotArea().height() * labelDpr)));
    QImage labelDev(devSize, QImage::Format_ARGB32_Premultiplied);
    labelDev.setDevicePixelRatio(labelDpr);
    labelDev.fill(Qt::transparent);

    auto scene = m_layer->collect(plotArea(), sceneBackgroundColor());
    if (!m_layer) return;
    m_glRenderer->render(scene, &labelDev);
    QPainter overlay(device);
    overlay.setRenderHint(QPainter::Antialiasing, true);
    overlay.setCompositionMode(QPainter::CompositionMode_SourceOver);
    overlay.drawImage(QPoint(0, 0), labelDev);
}

bool QChartAbstractWidget::structureLocked() const
{
    return m_inFrame || (m_layer && m_layer->busy());
}

void QChartAbstractWidget::paintEvent(QPaintEvent*)
{
    runFrame(this, false);
}

bool QChartAbstractWidget::runFrame(QPaintDevice* device, bool gl)
{
    if (structureLocked()) return false;
    validateBinding();
    QScopedValueRollback<bool> frame(m_inFrame, true);
    if (m_phase == Phase::I1) commit();
    auto active = m_layer;
    if (active) active->m_rendering = true;
    auto finish = qScopeGuard([active] {
        if (active) active->m_rendering = false;
    });
    // A GL child can paint before its parent. Both backends need the final
    // plot area and camera before asking a Series to read its parameters.
    if (gl) renderLayersGL(device);
    else paintContents();
    // The outer GL widget only paints decorations. Keep changes for its host.
    if (gl || m_renderBackend == RenderBackend::QPainter || !m_glHost || !m_glHost->isVisible()) {
        trace(Event::Consume);
        m_delta = {};
    }
    return true;
}

void QChartAbstractWidget::paintContents()
{
    validateBinding();

    if (m_renderBackend == RenderBackend::QPainter) {
        {
            QPainter bg(this);
            bg.fillRect(rect(), sceneBackgroundColor());
        }
        renderLayers(this);
        QPainter ext(this);
        drawExternalContent(ext);
        return;
    }

    if (m_glHost && m_glHost->isVisible() && m_glRenderer) {
        {
            QPainter bg(this);
            bg.fillRect(rect(), sceneBackgroundColor());
        }
        QPainter ext(this);
        drawExternalContent(ext);
        return;
    }

    {
        QPainter bg(this);
        bg.fillRect(rect(), sceneBackgroundColor());
    }
    renderLayers(this);
}

void QChartAbstractWidget::resizeEvent(QResizeEvent*)
{
    m_layoutDirty = true;
    reserve();
    QCHART_DIRTY_MSG(QStringLiteral("widget: resizeEvent 控件 %1x%2 -> m_layoutDirty")
                         .arg(width()).arg(height()));

    if (m_plotAreaLayout && plotArea().isEmpty())
        m_plotAreaLayout->setPlotArea(calculatePlotArea().toRect());
    scheduleRepaint();
}

void QChartAbstractWidget::mousePressEvent(QMouseEvent* e)    { if (!m_interactionEnabled || !validateBinding()) return; onMousePress(e); }
void QChartAbstractWidget::mouseMoveEvent(QMouseEvent* e)     { if (!m_interactionEnabled || !validateBinding()) return; onMouseMove(e); }
void QChartAbstractWidget::mouseReleaseEvent(QMouseEvent* e)  { if (!m_interactionEnabled || !validateBinding()) return; onMouseRelease(e); }
void QChartAbstractWidget::wheelEvent(QWheelEvent* e)         { if (!m_interactionEnabled || !validateBinding()) return; onWheel(e); }

void QChartAbstractWidget::drawExternalContent(QPainter&)
{

}

void QChartAbstractWidget::scheduleRepaint()
{
    if (m_inFrame) {
        if (!m_repaintQueued) {
            m_repaintQueued = true;
            QMetaObject::invokeMethod(this, [this] {
                m_repaintQueued = false;
                scheduleRepaint();
            }, Qt::QueuedConnection);
        }
        return;
    }
    if (m_renderBackend == RenderBackend::OpenGL && m_glHost && m_glHost->isVisible()) {

        m_glHost->update();
        update();
    } else {
        update();
    }
}

static QRectF availableArea(const QRect& geometry, const QMarginsF& margins)
{
    QRectF area = QRectF(geometry);
    if (area.width() <= 0.0 || area.height() <= 0.0) return QRectF();

    qreal l = margins.left(), t = margins.top(), r = margins.right(), b = margins.bottom();
    if (l + r >= area.width() || t + b >= area.height()) return {};
    const qreal minSide = 40.0;
    if (l + r > area.width() - minSide) {
        const qreal k = (area.width() - minSide) / (l + r);
        l *= k; r *= k;
    }
    if (t + b > area.height() - minSide) {
        const qreal k = (area.height() - minSide) / (t + b);
        t *= k; b *= k;
    }
    return area.adjusted(l, t, -r, -b);
}


QRectF QChartAbstractWidget::calculatePlotArea() const
{
    return availableArea(rect(), m_config.current.layout.margins);
}

void QChartAbstractWidget::trace(Event e, const QChartAbstractSeries* source, QRectF input)
{
    if (!m_observer) return;
    Sample sample{e, m_phase};
    sample.source = source;
    sample.input = input;
    sample.attachment = m_attachmentId;
    sample.changes = m_delta.flags;
    sample.layer = reinterpret_cast<quintptr>(layer());
    if (m_current.layer) {
        sample.view = m_current.camera->viewRect.value_or(QRectF{});
        const auto& bounds = m_current.layer->dataBounds;
        if (bounds && dimension() == ChartDimension::D2) sample.bounds = bounds->rect();
    }
    m_trace(sample);
}

void QChartAbstractWidget::transition(Phase next)
{
    m_phase = next;
    trace(Event::Transition);
}

void QChartAbstractWidget::reserve()
{
    if (m_phase != Phase::I0 && m_phase != Phase::N0) return;
    transition(m_phase == Phase::N0 ? Phase::N1 : Phase::I1);
    trace(Event::Reserve);
    scheduleRepaint();
}

bool QChartAbstractWidget::validateBinding()
{
    if (!m_layer) return false;
    if (m_layer->parent() == this) return true;
    endInteraction();
    detach();
    reserve();
    return false;
}

void QChartAbstractWidget::detach()
{
    for (const auto& connection : std::as_const(m_bindings)) disconnect(connection);
    m_bindings.clear();
    if (m_layer) {
        m_layer->m_projection = nullptr;
        m_layer->m_area = {};
        m_layer->m_config.current.dataBounds.reset();
        m_layer->invalidateTransform();
    }
    m_layer.clear();
}

void QChartAbstractWidget::attach(QChartAbstractLayer* target)
{
    endInteraction();
    detach();
    ++m_attachmentId;
    m_layer = target;
    if (!target) return;
    track(connect(target, &QChartAbstractLayer::invalidated, this,
                  forAttachment([this] { scheduleRepaint(); })));
    track(connect(target, &QObject::destroyed, this, [this] {
        endInteraction();
        detach();
        reserve();
    }));
    trace(Event::Attach);
}

void QChartAbstractWidget::unsetLayer()
{
    if (!canEdit() || !m_config.pending.activeLayer) return;
    m_target.clear();
    m_config.pending.activeLayer.reset();
    reserve();
}

void QChartAbstractWidget::replaceProjection(std::shared_ptr<const QChartAbstractProjection> next)
{
    if (!canEdit() || !next || (m_target && !m_target->acceptsProjection(*next))) return;
    m_config.pending.projection = {std::move(next), {}};
    reserve();
}

void QChartAbstractWidget::setLayer(QChartAbstractLayer* target)
{
    if (!canEdit() || !target || target == m_target) return;
    if (target->parent() != this || target->dimension() != dimension()
        || !acceptsLayer(target) || !target->acceptsProjection(*m_config.pending.projection.mapping)) {
        qWarning("Cannot attach incompatible layer");
        return;
    }
    m_target = target;
    m_config.pending.activeLayer = target->m_identity;
    reserve();
}

void QChartAbstractWidget::commit()
{
    transition(Phase::C0);
    trace(Event::Commit);
    const auto old = m_current;
    const auto previous = m_layer;
    ChartConfiguration resolved;
    auto& next = resolved.widget;
    next = m_config.pending;
    auto target = m_target;
    // A dead candidate is not an explicit unset. Recheck only its dependents.
    if (next.activeLayer && (!target || target->parent() != this))
        target = previous && previous->parent() == this ? previous.data() : nullptr;
    if (target && !target->acceptsProjection(*next.projection.mapping))
        next.projection = old.widget.projection;
    next.activeLayer = target ? std::optional<quint64>(target->m_identity) : std::nullopt;

    Delta delta;
    int& flags = delta.flags;
    if (next.activeLayer != old.widget.activeLayer) flags |= Layer;
    if (!m_published || typeid(*next.projection.mapping) != typeid(*old.widget.projection.mapping)
        || next.projection.parameters != old.widget.projection.parameters)
        flags |= Projection;
    else next.projection = old.widget.projection;

    const auto margins = next.layout.margins;
    next.layout.windowSize = size();
    const bool layoutChanged = m_layoutDirty || margins != old.widget.layout.margins
        || size() != old.widget.layout.windowSize;
    if (layoutChanged) trace(Event::Layout);
    const QRectF area = layoutChanged ? availableArea(rect(), margins) : plotArea();
    if (area.isValid()) next.layout.plotArea = area;
    else next.layout.plotArea.reset();
    if (next.layout.plotArea != old.widget.layout.plotArea) flags |= Plot;
    m_target = target;

    auto& state = resolved.layer;
    if (target) {
        state = target->pendingConfiguration();
        auto& camera = resolved.camera.emplace(target->cameraInput());
        if (area.isValid()) {
            const bool fit = flags & (Plot | Layer);
            if (fit) trace(Event::Fit);
            resolveCamera(camera, area, fit);
        }
        const auto& prior = old.layer;
        if (!prior || !(camera.viewRect == old.camera->viewRect)
            || !(camera.viewCube == old.camera->viewCube))
            flags |= Cartesian;
        if (area.isValid()) {
            const auto& mapping = *next.projection.mapping;
            if (prior && old.camera->transformValid && !(flags & (Cartesian | Projection))) {
                state->dataBounds = prior->dataBounds;
            } else if (camera.viewRect) {
                trace(Event::Inverse, nullptr, *camera.viewRect);
                const auto r = static_cast<const QChartProjection&>(mapping).computeDataBounds(*camera.viewRect);
                if (finiteRect(r)) state->dataBounds = NumericBounds{r};
            } else {
                trace(Event::Inverse);
                const auto box = static_cast<const QChartProjection3D&>(mapping).computeDataBounds(*camera.viewCube);
                if (finiteCube(box)) state->dataBounds = NumericBounds{box};
            }
        }
        if (!prior || camera.transformValid != old.camera->transformValid ||
            (camera.transformValid && (camera.view != old.camera->view
             || camera.projection != old.camera->projection
             || (camera.viewRect && (flags & (Cartesian | Plot)))))) flags |= Transform;
        delta.layerBlocks.swap(target->m_changedBlocks);
        if (target != previous) attach(target);
        target->publishCamera(camera);
        target->m_config.publish(*state);
        target->m_area = area;
        target->m_projection = next.projection.mapping.get();
    } else if (old.layer) {
        if (previous) attach(nullptr);
        flags |= Cartesian;
        if (old.camera->transformValid) flags |= Transform;
    }
    if (!((state ? state->dataBounds : std::nullopt) ==
          (old.layer ? old.layer->dataBounds : std::nullopt))) flags |= Bounds;
    delta.widgetBlocks.swap(m_changedBlocks);
    if (!delta.widgetBlocks.isEmpty() || !delta.layerBlocks.isEmpty()) flags |= Extension;

    m_layoutDirty = false;
    m_current = resolved;
    m_published = true;
    m_config.publish(next);
    m_target = target;
    m_delta = delta;
    if (layoutChanged) layoutGlHost();
    trace(Event::Publish);
    transition(Phase::N0);
    trace(Event::Notify);

    if (previous && previous != target) {
        emit previous->projectionChanged();
        if (previous) emit previous->dataBoundsChanged();
        if (previous) emit previous->plotAreaChanged();
    }
    if (flags & Plot) emit plotAreaChanged(plotArea());
    if (flags & Projection) emit projectionChanged(projection());
    if (target && (flags & (Projection | Layer))) emit target->projectionChanged();
    if (target && (flags & (Plot | Layer))) emit target->plotAreaChanged();
    if (target && (flags & (Bounds | Layer))) emit target->dataBoundsChanged();
    if (flags & (Bounds | Layer)) emit dataBoundsChanged();
    if (flags & (Cartesian | Transform | Layer)) {
        if (target) emit const_cast<QChartAbstractCamera*>(target->sceneCamera())->viewChanged();
        if (target) emit target->viewChanged();
        emit viewChanged();
    }
    for (auto block : delta.widgetBlocks) emit extensionChanged(block);
    for (auto block : delta.layerBlocks)
        if (target) emit target->extensionChanged(block);
    transition(m_phase == Phase::N1 ? Phase::I1 : Phase::I0);
}
