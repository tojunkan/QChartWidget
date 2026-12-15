#ifndef QCHARTABSTRACTWIDGET_H
#define QCHARTABSTRACTWIDGET_H

#include <QWidget>
#include <QRectF>
#include <QColor>
#include <QList>
#include <QPointer>
#include <memory>

#include "ChartDimension.h"
#include "QChartParameters.h"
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
    virtual const QChartAbstractProjection* projection() const = 0;

    void setRenderBackend(RenderBackend backend);
    RenderBackend renderBackend() const { return m_renderBackend; }
    ChartDimension dimension() const { return m_dimension; }
    const QChartParameters* parameters() const { return &m_parameters; }
    void setLayer(QChartAbstractLayer* layer);
    void unsetLayer();
    QChartAbstractLayer* layer() const;
    QRectF plotArea() const { return m_plotArea; }

    void setInteractionEnabled(bool on);
    bool isInteractionEnabled() const { return m_interactionEnabled; }

    void setMargins(qreal left, qreal top, qreal right, qreal bottom);
    qreal marginLeft() const { return m_marginLeft; }
    qreal marginTop() const { return m_marginTop; }
    qreal marginRight() const { return m_marginRight; }
    qreal marginBottom() const { return m_marginBottom; }

signals:
    void plotAreaChanged(const QRectF& newPlotArea);
    void projectionChanged(const QChartAbstractProjection* newProjection);

protected:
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
    void relayout();
    bool structureLocked() const;
    virtual void onPlotAreaChanged(const QRectF& newPlotArea) = 0;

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
    QRectF m_plotArea;
    bool m_layoutDirty = true;
    bool m_interactionEnabled = true;

    qreal m_marginLeft   = 20.0;
    qreal m_marginTop    = 20.0;
    qreal m_marginRight  = 20.0;
    qreal m_marginBottom = 20.0;

    std::unique_ptr<QPainterChartRenderer> m_cpuRenderer;
    std::unique_ptr<QOpenGLChartRenderer> m_glRenderer;
    std::unique_ptr<GlPlotWidget> m_glHost;
    QChartPlotAreaLayout* m_plotAreaLayout = nullptr;
    RenderBackend m_renderBackend = RenderBackend::QPainter;

    const ChartDimension m_dimension;
    QChartParameters m_parameters{this};
    QList<QMetaObject::Connection> m_bindings;
    quint64 m_attachmentId = 0;
    bool validateBinding();
    bool m_inFrame = false;
    bool m_repaintQueued = false;
    void runFrame(QPaintDevice* device, bool gl);
    void paintContents();
    bool m_fitPending = false;
    void detach();
    void notifyBindingChanged(QChartAbstractLayer* previous);
    bool replaceProjection(const QChartAbstractProjection* projection);

    void paintEvent(QPaintEvent*) override final;
    void resizeEvent(QResizeEvent*) override final;
    void mousePressEvent(QMouseEvent*) override final;
    void mouseMoveEvent(QMouseEvent*) override final;
    void mouseReleaseEvent(QMouseEvent*) override final;
    void wheelEvent(QWheelEvent*) override final;

    void layoutGlHost();

};

#endif
