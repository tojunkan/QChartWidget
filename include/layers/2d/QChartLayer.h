#pragma once
#include "QChartAbstractLayer.h"
#include "QChartCamera.h"

class QChartWidget;

class QChartLayer : public QChartAbstractLayer
{
    Q_OBJECT
public:
    explicit QChartLayer(QChartWidget* parent);
    QChartCamera* camera() { return &m_camera; }
    const QChartCamera* camera() const { return &m_camera; }
    QRectF viewRect() const { return m_camera.viewRect(); }
    void setViewRect(const QRectF& view);
    QRectF dataBounds() const;
    bool fitToNumericBounds(const QRectF& bounds);

private:
    void invalidateTransform() override final { m_camera.m_config.current.transformValid = false; }
    CameraConfiguration cameraInput() const override final { return m_camera.pendingConfiguration(); }
    void publishCamera(const CameraConfiguration& value) override final { m_camera.m_config.publish(value); }
    const QChartAbstractCamera* sceneCamera() const final { return &m_camera; }
    QChartCamera m_camera;
};
