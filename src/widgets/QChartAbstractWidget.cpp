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

bool hasValidWindow(const QChartAbstractWidget& widget,
                    const QChartAbstractLayer& layer,
                    const QChartAbstractProjection& projection)
{
    if (widget.dimension() == ChartDimension::D2) {
        const auto* l = dynamic_cast<const QChartLayer*>(&layer);
        const auto* p = dynamic_cast<const QChartProjection*>(&projection);
        if (!l || !p) return false;
        return finiteRect(p->computeDataBounds(l->viewRect()));
    }
    const auto* l = dynamic_cast<const QChartLayer3D*>(&layer);
    const auto* p = dynamic_cast<const QChartProjection3D*>(&projection);
    if (!l || !p) return false;
    return finiteCube(p->computeDataBounds(l->viewCube()));
}

} // namespace

QChartAbstractWidget::QChartAbstractWidget(ChartDimension dimension, QWidget* parent)
    : QWidget(parent), m_dimension(dimension)
{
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
            m_plotAreaLayout->setPlotArea(m_plotArea.isEmpty() ? calculatePlotArea().toRect()
                                                               : m_plotArea.toRect());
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
    m_marginLeft = left; m_marginTop = top; m_marginRight = right; m_marginBottom = bottom;
    m_layoutDirty = true;
    QCHART_DIRTY_MSG(QStringLiteral("widget: setMargins(%1,%2,%3,%4) -> m_layoutDirty")
                         .arg(left).arg(top).arg(right).arg(bottom));
    scheduleRepaint();
}

void QChartAbstractWidget::relayout()
{
    m_layoutDirty = false;
    const QRectF oldPlotArea = m_plotArea;
    const QRectF newPlotArea = calculatePlotArea();
    if (newPlotArea != m_plotArea) {
        QCHART_DIRTY_MSG(QStringLiteral("widget: relayout -> plotArea %1,%2 %3x%4 → %5,%6 %7x%8")
                             .arg(oldPlotArea.x()).arg(oldPlotArea.y())
                             .arg(oldPlotArea.width()).arg(oldPlotArea.height())
                             .arg(newPlotArea.x()).arg(newPlotArea.y())
                             .arg(newPlotArea.width()).arg(newPlotArea.height()));
        m_plotArea = newPlotArea;
        emit plotAreaChanged(m_plotArea);
    }
    if ((m_fitPending || oldPlotArea != m_plotArea) && m_plotArea.isValid() && m_layer) {
        m_fitPending = false;
        onPlotAreaChanged(m_plotArea);
    }
    layoutGlHost();
}

void QChartAbstractWidget::layoutGlHost()
{

    if (m_plotAreaLayout) {
        m_plotAreaLayout->setPlotArea(m_plotArea.toRect());
        m_plotAreaLayout->invalidate();
    }
}

void QChartAbstractWidget::renderLayers(QPaintDevice* device)
{
    if (!m_cpuRenderer || !validateBinding()) return;
    auto scene = m_layer->collect(m_plotArea, sceneBackgroundColor());
    if (m_layer) m_cpuRenderer->render(scene, device);
}

void QChartAbstractWidget::renderLayersGL(QPaintDevice* device)
{
    if (!m_glRenderer || !validateBinding()) return;

    qreal labelDpr = 1.0;
    if (const QWidget* wgt = dynamic_cast<const QWidget*>(device))
        labelDpr = wgt->devicePixelRatioF();
    const QSize devSize(qMax(1, qCeil(m_plotArea.width() * labelDpr)),
                        qMax(1, qCeil(m_plotArea.height() * labelDpr)));
    QImage labelDev(devSize, QImage::Format_ARGB32_Premultiplied);
    labelDev.setDevicePixelRatio(labelDpr);
    labelDev.fill(Qt::transparent);

    auto scene = m_layer->collect(m_plotArea, sceneBackgroundColor());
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

void QChartAbstractWidget::runFrame(QPaintDevice* device, bool gl)
{
    if (structureLocked()) return;
    validateBinding();
    QScopedValueRollback<bool> frame(m_inFrame, true);
    auto active = m_layer;
    if (active) active->m_rendering = true;
    auto finish = qScopeGuard([active] {
        if (active) active->m_rendering = false;
    });
    // A GL child can paint before its parent. Both backends need the final
    // plot area and camera before asking a Series to read its parameters.
    if (m_layoutDirty) relayout();
    if (gl) renderLayersGL(device);
    else paintContents();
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
    QCHART_DIRTY_MSG(QStringLiteral("widget: resizeEvent 控件 %1x%2 -> m_layoutDirty")
                         .arg(width()).arg(height()));

    if (m_plotAreaLayout && m_plotArea.isEmpty())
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

QRectF QChartAbstractWidget::calculatePlotArea() const
{
    QRectF area = QRectF(rect());
    if (area.width() <= 0.0 || area.height() <= 0.0) return QRectF();

    qreal l = m_marginLeft, t = m_marginTop, r = m_marginRight, b = m_marginBottom;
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

bool QChartAbstractWidget::validateBinding()
{
    if (!m_layer) return false;
    if (m_layer->parent() == this) return true;
    endInteraction();
    auto previous = m_layer;
    detach();
    scheduleRepaint();
    notifyBindingChanged(previous);
    return false;
}

void QChartAbstractWidget::detach()
{
    ++m_attachmentId;
    for (const auto& connection : std::as_const(m_bindings)) disconnect(connection);
    m_bindings.clear();
    if (m_layer) m_layer->m_projection = nullptr;
    m_layer.clear();
    m_fitPending = false;
    m_layoutDirty = true;
}

void QChartAbstractWidget::unsetLayer()
{
    if (structureLocked() || !m_layer) return;
    endInteraction();
    auto previous = m_layer;
    detach();
    scheduleRepaint();
    notifyBindingChanged(previous);
}

// Notify only after the entire switch, so readers never see a temporary empty slot.
void QChartAbstractWidget::notifyBindingChanged(QChartAbstractLayer* previous)
{
    auto current = m_layer;
    QPointer<QChartAbstractWidget> guard(this);
    const auto id = m_attachmentId;
    if (previous) previous->m_parameters.bindingChanged();
    if (guard && id == m_attachmentId && current) current->m_parameters.bindingChanged();
    if (guard && id == m_attachmentId) m_parameters.bindingChanged();
}

bool QChartAbstractWidget::replaceProjection(const QChartAbstractProjection* next)
{
    if (!next || structureLocked()) return false;
    if (validateBinding()) {
        if (!m_layer->acceptsProjection(*next))
            return false;
        if (!hasValidWindow(*this, *m_layer, *next))
            return false;
        m_layer->m_projection = next;
    }
    return true;
}

void QChartAbstractWidget::setLayer(QChartAbstractLayer* candidate)
{
    if (structureLocked() || !candidate || candidate->busy()) return;
    validateBinding();
    if (candidate == m_layer) return;
    const auto* mapping = projection();
    if (candidate->parent() != this || candidate->dimension() != dimension()
        || !acceptsLayer(candidate) || !mapping
        || !candidate->acceptsProjection(*mapping)
        || !hasValidWindow(*this, *candidate, *mapping)) {
        qWarning("Cannot attach incompatible layer");
        return;
    }

    endInteraction();
    auto previous = m_layer;
    detach();
    m_layer = candidate;
    m_fitPending = true;
    candidate->m_projection = projection();
    track(connect(candidate->parameters(), &QChartParameters::viewChanged, this,
                  forAttachment([this] { emit m_parameters.viewChanged(); })));
    track(connect(this, &QChartAbstractWidget::plotAreaChanged, &candidate->m_parameters,
                  &QChartParameters::plotAreaChanged));
    track(connect(this, &QChartAbstractWidget::projectionChanged, &candidate->m_parameters,
                  &QChartParameters::projectionChanged));
    track(connect(candidate, &QChartAbstractLayer::invalidated, this,
                  forAttachment([this] { scheduleRepaint(); })));
    track(connect(candidate, &QObject::destroyed, this, [this] {
        endInteraction();
        detach();
        scheduleRepaint();
        notifyBindingChanged(nullptr);
    }));
    scheduleRepaint();
    notifyBindingChanged(previous);
}
