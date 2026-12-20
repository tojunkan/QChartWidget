#pragma once
#include "ChartDimension.h"
#include "QChartScene.h"
#include "ChartConfiguration.h"
#include <QObject>
#include <QHash>
#include <functional>
#include <memory>
namespace qchart_test { struct LayerAccess; }

class QChartAbstractWidget;
class QChartAbstractSeries;
class QGridSeries;

// Membership is independent of QObject ownership. Everything runs on the GUI thread.
class QChartAbstractLayer : public QObject
{
    Q_OBJECT
public:
    ChartDimension dimension() const { return m_dimension; }
    LayerConfiguration configuration() const { return m_config.current; }
    LayerConfiguration pendingConfiguration() const;
    QRectF plotArea() const { return m_area; }
    QRectF numericRect() const { return m_config.current.dataBounds && dimension() == ChartDimension::D2 ? m_config.current.dataBounds->rect() : QRectF(); }
    QCube numericCube() const { return m_config.current.dataBounds && dimension() == ChartDimension::D3 ? m_config.current.dataBounds->cube() : QCube(); }
    const QChartAbstractProjection* projection() const { return m_projection; }

    bool addSeries(QChartAbstractSeries* series);
    void removeSeries(QChartAbstractSeries* series);
    void clearSeries();
    QList<QChartAbstractSeries*> seriesList() const { return m_series; }
    ~QChartAbstractLayer() override;
    using GridTickRule = std::function<QVector<qreal>(qreal, qreal, int)>;
    bool isGridVisible() const;
    void setGridVisible(bool visible);
    QColor gridColor() const;
    void setGridColor(const QColor& color);
    qreal gridLineWidth() const;
    void setGridLineWidth(qreal width);
    void setGridTickRule(GridTickRule rule);

signals:
    void invalidated();
    void viewChanged();
    void projectionChanged();
    void plotAreaChanged();
    void dataBoundsChanged();
    void extensionChanged(std::type_index block);

protected:
    template<class T> const T* configuration() const { return m_config.current.extensions.get<T>(); }
    template<class T, class Edit> void updateConfiguration(Edit edit) {
        if (requestChange()) m_config.pending.extensions.update<T>(edit, m_changedBlocks);
    }
    virtual bool acceptsProjection(const QChartAbstractProjection&) const { return true; }

private:
    friend class QChartAbstractWidget;
    friend class QChartWidget;
    friend class QChartWidget3D;
    friend class QChartLayer;
    friend class QChartLayer3D;
    friend struct qchart_test::LayerAccess;

    explicit QChartAbstractLayer(ChartDimension dimension, QChartAbstractWidget* parent);
    virtual const QChartAbstractCamera* sceneCamera() const = 0;
    QChartScene collect(const QRectF& area, const QColor& background) const;
    void unregisterSeries(QChartAbstractSeries* series);
    bool busy() const { return m_rendering; }

    struct Subscription {
        QMetaObject::Connection changed;
        QMetaObject::Connection destroyed;
    };
    const ChartDimension m_dimension;
    bool requestChange();
    virtual void invalidateTransform() = 0;
    virtual CameraConfiguration cameraInput() const = 0;
    virtual void publishCamera(const CameraConfiguration&) = 0;
    quint64 m_identity;
    ConfigurationState<LayerConfiguration> m_config;
    QVector<std::type_index> m_changedBlocks;
    QRectF m_area;
    const QChartAbstractProjection* m_projection = nullptr;
    std::unique_ptr<QGridSeries> m_grid;
    QList<QChartAbstractSeries*> m_series;
    QHash<QChartAbstractSeries*, Subscription> m_connections;
    bool m_rendering = false;
};
