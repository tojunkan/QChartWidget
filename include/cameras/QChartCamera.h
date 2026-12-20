// QChartCamera.h —— 2D 相机（退化特例）
#ifndef QCHARTCAMERA_H
#define QCHARTCAMERA_H

#include "QChartAbstractCamera.h"
#include <functional>
#include "CameraConfiguration.h"
#include "ConfigurationState.h"
#include <QRectF>
#include <QPointF>



class QChartCamera : public QChartAbstractCamera {
    Q_OBJECT
    Q_PROPERTY(QRectF viewRect READ viewRect WRITE setViewRect NOTIFY viewChanged)
    Q_PROPERTY(QPointF center READ center WRITE setCenter NOTIFY viewChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY viewChanged)

public:
    explicit QChartCamera(QObject* parent = nullptr);

    // ---- 2D 特有状态 ----
    QRectF viewRect() const { return m_config.current.viewRect.value(); }
    void setViewRect(const QRectF& r);

    QPointF center() const { return m_config.current.viewRect.value().center(); }
    void setCenter(const QPointF& c);

    qreal zoom() const { return m_config.current.viewRect.value().width(); }
    void setZoom(qreal z);

    // ---- 交互操作（数据空间）----
    void panViewCartesian(qreal dx, qreal dy);
    void zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY);

    // ---- 像素级交互（像素 → 数据的换算在相机内完成，widget 只传像素）----
    void panByPixels(const QPointF& pixelDelta, const QRectF& plotArea);
    void zoomAtPixel(const QPointF& pixel, qreal factor, const QRectF& plotArea);

    // ---- fit 相关 ----
    bool fitToPlotArea(const QRectF& plotArea) override;
    void setFitMode(ViewRectFitMode mode) {
        if (m_admit && !m_admit()) return;
        editable().fitMode = mode;
    }
    ViewRectFitMode fitMode() const { return m_config.current.fitMode; }
    void setFitStrategy(FitStrategy strategy) {
        if (m_admit && !m_admit()) return;
        editable().strategy = strategy;
    }
    FitStrategy fitStrategy() const { return m_config.current.strategy; }
    void setScale(qreal ratio) {
        if (m_admit && !m_admit()) return;
        editable().scale = ratio;
    }
    qreal scale() const { return m_config.current.scale; }

    // ---- 实现统一矩阵接口 ----
    QMatrix4x4 viewMatrix() const override;
    QMatrix4x4 projectionMatrix(qreal aspect) const override;
    QChartProjectedPoint project(const QVector3D& cart, const QRectF& plotArea) const override;
    Ray unproject(const QPointF& pixel, const QRectF& plotArea) const override;


    CameraConfiguration configuration() const { return m_config.current; }
    CameraConfiguration pendingConfiguration() const {
        auto result = m_admit ? m_config.pending : m_config.current;
        result.transformValid = false;
        return result;
    }

private:
    friend class QChartLayer;
    friend class QChartWidget;
    ConfigurationState<CameraConfiguration> m_config;
    std::function<bool()> m_admit;
    CameraConfiguration& editable() { return m_admit ? m_config.pending : m_config.current; }

    // Pure reads and edits on an explicit value. Commit bypasses request admission.
    static void computeSetViewRect(CameraConfiguration& state, bool& notify, const QRectF& r);
    static void computeSetCenter(CameraConfiguration& state, bool& notify, const QPointF& c);
    static void computeSetZoom(CameraConfiguration& state, bool& notify, qreal z);
    static void computePanViewCartesian(CameraConfiguration& state, bool& notify, qreal dx, qreal dy);
    static void computeZoomViewCartesian(CameraConfiguration& state, bool& notify, qreal cx, qreal cy, qreal factorX, qreal factorY);
    static void computePanByPixels(CameraConfiguration& state, bool& notify, const QPointF& pixelDelta, const QRectF& plotArea);
    static void computeZoomAtPixel(CameraConfiguration& state, bool& notify, const QPointF& pixel, qreal factor, const QRectF& plotArea);
    static bool computeFitToPlotArea(CameraConfiguration& state, bool& notify, const QRectF& plotArea);
    static QMatrix4x4 computeViewMatrix(const CameraConfiguration& state);
    static QMatrix4x4 computeProjectionMatrix(const CameraConfiguration& state, qreal aspect);
    static QChartProjectedPoint computeProject(const CameraConfiguration& state, const QVector3D& cart, const QRectF& plotArea);
    static Ray computeUnproject(const CameraConfiguration& state, const QPointF& pixel, const QRectF& plotArea);
};
#endif
