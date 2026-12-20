#ifndef QCHARTABSTRACTWIDGET_H
#define QCHARTABSTRACTWIDGET_H

#include <QWidget>
#include <QRectF>
#include <QColor>
#include <QList>
#include <QPointer>
#include <memory>

#include "ChartDimension.h"
#include "ConfigurationTrace.h"
namespace s2 { struct ConfigurationAccess; }
#include <functional>
namespace qchart_test { struct WidgetAccess; }
class QChartAbstractLayer;
class QChartAbstractProjection;
class QPainterChartRenderer;
class QOpenGLChartRenderer;
class GlPlotWidget;
class QChartPlotAreaLayout;

class QPainter;
class QPaintDevice;
class QPaintEvent;
class QResizeEvent;
class QMouseEvent;
class QWheelEvent;

class QChartAbstractWidget : public QWidget
{
    Q_OBJECT

public:
    enum class RenderBackend {
        QPainter,
        OpenGL
    };

    ~QChartAbstractWidget() override;
    const QChartAbstractProjection* projection() const { return m_config.current.projection.mapping.get(); }

    void setRenderBackend(RenderBackend backend);
    RenderBackend renderBackend() const { return m_renderBackend; }
    ChartDimension dimension() const { return m_dimension; }
    ChartConfiguration configuration() const { return m_current; }
    WidgetConfiguration pendingConfiguration() const {
        auto pending = m_config.pending;
        pending.layout.plotArea.reset();
        return pending;
    }
    void setLayer(QChartAbstractLayer* layer);
    void unsetLayer();
    QChartAbstractLayer* layer() const;
    QRectF plotArea() const { return m_config.current.layout.plotArea.value_or(QRectF{}); }

    void setInteractionEnabled(bool on);
    bool isInteractionEnabled() const { return m_interactionEnabled; }

    void setMargins(qreal left, qreal top, qreal right, qreal bottom);
    qreal marginLeft() const { return m_config.current.layout.margins.left(); }
    qreal marginTop() const { return m_config.current.layout.margins.top(); }
    qreal marginRight() const { return m_config.current.layout.margins.right(); }
    qreal marginBottom() const { return m_config.current.layout.margins.bottom(); }

signals:
    void dataBoundsChanged();
    void viewChanged();
    void extensionChanged(std::type_index block);
    void plotAreaChanged(const QRectF& newPlotArea);
    void projectionChanged(const QChartAbstractProjection* newProjection);

protected:
    template<class T> const T* configuration() const { return m_config.current.extensions.get<T>(); }
    template<class T, class Edit> void updateConfiguration(Edit edit) {
        if (!canEdit()) return;
        m_config.pending.extensions.update<T>(edit, m_changedBlocks);
        reserve();
    }
    void scheduleRepaint();
    virtual void drawExternalContent(QPainter& painter);
    virtual QColor sceneBackgroundColor() const { return Qt::white; }
    virtual void onMousePress(QMouseEvent* e) { Q_UNUSED(e); }
    virtual void onMouseMove(QMouseEvent* e) { Q_UNUSED(e); }
    virtual void onMouseRelease(QMouseEvent* e) { Q_UNUSED(e); }
    virtual void onWheel(QWheelEvent* e) { Q_UNUSED(e); }

private:
    friend class GlPlotWidget;
    friend class QChartWidget;
    friend class QChartWidget3D;
    friend struct qchart_test::WidgetAccess;

    explicit QChartAbstractWidget(ChartDimension dimension, QWidget* parent = nullptr);
    bool structureLocked() const;
    virtual void resolveCamera(CameraConfiguration& camera, const QRectF& newPlotArea, bool fit) = 0;

    virtual bool acceptsLayer(QChartAbstractLayer*) const = 0;
    virtual void endInteraction() = 0;
    template<class Callback>
    auto forAttachment(Callback callback)
    {
        return [this, id = m_attachmentId, callback](auto... args) {
            if (id == m_attachmentId && validateBinding()) callback(args...);
        };
    }
    void track(QMetaObject::Connection connection) { m_bindings.append(connection); }
    QRectF calculatePlotArea() const;
    void renderLayers(QPaintDevice* device);
    void renderLayersGL(QPaintDevice* device);

    QPointer<QChartAbstractLayer> m_layer;
    bool m_layoutDirty = true;
    bool m_interactionEnabled = true;


    std::unique_ptr<QPainterChartRenderer> m_cpuRenderer;
    std::unique_ptr<QOpenGLChartRenderer> m_glRenderer;
    std::unique_ptr<GlPlotWidget> m_glHost;
    QChartPlotAreaLayout* m_plotAreaLayout = nullptr;
    RenderBackend m_renderBackend = RenderBackend::QPainter;

    const ChartDimension m_dimension;
    friend class QChartAbstractLayer;
    friend struct s2::ConfigurationAccess;
    using Phase = chart_config::Phase;
    using Event = chart_config::Event;
    Phase m_phase = Phase::I1;
    ChartConfiguration m_current;
    ConfigurationState<WidgetConfiguration> m_config;
    QPointer<QChartAbstractLayer> m_target;
    QVector<std::type_index> m_changedBlocks;
    chart_config::Delta m_delta;
    bool m_published = false;
    bool canEdit() const { return m_phase != Phase::C0; }
    void reserve();
    void transition(Phase phase);
    void commit();
    void attach(QChartAbstractLayer* target);
    void replaceProjection(std::shared_ptr<const QChartAbstractProjection> next);
    QPointer<QObject> m_observer;
    std::function<void(chart_config::Sample)> m_trace;
    void trace(Event, const QChartAbstractSeries* = nullptr, QRectF input = {});
    void observeConfigurationForTest(QObject* context, std::function<void(chart_config::Sample)> cb)
    { m_observer = context; m_trace = std::move(cb); }
    Phase configurationPhaseForTest() const { return m_phase; }
    bool tryFrameForTest() { return runFrame(this, false); }
    QList<QMetaObject::Connection> m_bindings;
    quint64 m_attachmentId = 0;
    bool validateBinding();
    bool m_inFrame = false;
    bool m_repaintQueued = false;
    bool runFrame(QPaintDevice* device, bool gl);
    void paintContents();
    void detach();

    void paintEvent(QPaintEvent*) override final;
    void resizeEvent(QResizeEvent*) override final;
    void mousePressEvent(QMouseEvent*) override final;
    void mouseMoveEvent(QMouseEvent*) override final;
    void mouseReleaseEvent(QMouseEvent*) override final;
    void wheelEvent(QWheelEvent*) override final;

    void layoutGlHost();

};

#endif
