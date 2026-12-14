#ifndef QCHARTABSTRACTWIDGET_H
#define QCHARTABSTRACTWIDGET_H

#include <QWidget>
#include <QRectF>
#include <QColor>
#include <QList>
#include <QPointer>
#include <memory>

#include "ChartDimension.h"
#include <functional>
namespace qchart_test { struct WidgetAccess; }
class QChartAxis;
class QChartAbstractLayer;   // 4a：层列表改抽象层类型（二维/三维层公共基类）
class QChartAbstractProjection;
class QPainterChartRenderer;
class QOpenGLChartRenderer;
class GlPlotWidget;
class QChartPlotAreaLayout;   // t82：GL 宿主几何布局（直通式；见 QChartPlotAreaLayout.h）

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
    void setLayer(QChartAbstractLayer* layer);
    void unsetLayer();
    QList<QChartAxis*> axes() const;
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

    using Attachment = std::function<void()>;
    virtual Attachment prepareAttachment(QChartAbstractLayer*) = 0;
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
    void pushContextToLayers();

    QPointer<QChartAbstractLayer> m_layer;   // 唯一图层（非持有；QPointer 兜底先于 widget 销毁）
    QRectF m_plotArea;
    bool m_layoutDirty = true;
    bool m_interactionEnabled = true;   // 4f：最小交互开关（默认开；关闭后鼠标事件零效果）

    qreal m_marginLeft   = 20.0;
    qreal m_marginTop    = 20.0;
    qreal m_marginRight  = 20.0;
    qreal m_marginBottom = 20.0;

    std::unique_ptr<QPainterChartRenderer> m_cpuRenderer;
    std::unique_ptr<QOpenGLChartRenderer> m_glRenderer;   // OpenGL 后端激活时创建
    std::unique_ptr<GlPlotWidget> m_glHost;               // OpenGL 后端激活时创建（plotArea 对齐）
    QChartPlotAreaLayout* m_plotAreaLayout = nullptr;     // t82：宿主几何布局（常驻；归 widget 所有）
    RenderBackend m_renderBackend = RenderBackend::QPainter;

    const ChartDimension m_dimension;
    QList<QMetaObject::Connection> m_bindings;
    quint64 m_attachmentId = 0;
    bool validateBinding();
    bool m_inFrame = false;
    bool m_repaintQueued = false;
    void runFrame(QPaintDevice* device, bool gl);
    void paintContents();
    bool m_fitPending = false;
    void detach(bool keepLayer = false);

    // Qt event entry points
    void paintEvent(QPaintEvent*) override final;
    void resizeEvent(QResizeEvent*) override final;
    void mousePressEvent(QMouseEvent*) override final;
    void mouseMoveEvent(QMouseEvent*) override final;
    void mouseReleaseEvent(QMouseEvent*) override final;
    void wheelEvent(QWheelEvent*) override final;

    void layoutGlHost();

};

#endif // QCHARTABSTRACTWIDGET_H
