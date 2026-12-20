#pragma once
#include "QChartAbstractLayer.h"
#include "QChartCamera3D.h"

class QChartWidget3D;

class QChartLayer3D : public QChartAbstractLayer
{
    Q_OBJECT
public:
    enum class GridMode { Box, FaceLine, Lattice };
    void setGridMode(GridMode mode);
    GridMode gridMode() const;
    GridMode effectiveGridMode() const;
    explicit QChartLayer3D(QChartWidget3D* parent);
    QChartCamera3D* camera3D() { return &m_camera; }
    const QChartCamera3D* camera3D() const { return &m_camera; }
    QCube viewCube() const { return m_camera.viewCube(); }
    void setViewCube(const QCube& view);
    QCube dataBounds() const;
    bool fitToNumericBounds(const QCube& bounds);

private:
    void invalidateTransform() override final { m_camera.m_config.current.transformValid = false; }
    CameraConfiguration cameraInput() const override final { return m_camera.pendingConfiguration(); }
    void publishCamera(const CameraConfiguration& value) override final { m_camera.m_config.publish(value); }
    const QChartAbstractCamera* sceneCamera() const final { return &m_camera; }
    QChartCamera3D m_camera;
};
