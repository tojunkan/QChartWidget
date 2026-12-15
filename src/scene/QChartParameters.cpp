#include "QChartParameters.h"
#include "QChartAbstractWidget.h"
#include "QChartLayer.h"
#include "QChartLayer3D.h"
#include <QPointer>

QChartParameters::QChartParameters(QChartAbstractWidget* widget)
    : m_widget(widget), m_layer(nullptr)
{
    connect(widget, &QChartAbstractWidget::plotAreaChanged, this, &QChartParameters::plotAreaChanged);
    connect(widget, &QChartAbstractWidget::projectionChanged, this, &QChartParameters::projectionChanged);
    connect(this, &QChartParameters::viewChanged, this, &QChartParameters::dataBoundsChanged);
    connect(this, &QChartParameters::projectionChanged, this, &QChartParameters::dataBoundsChanged);
}

QChartParameters::QChartParameters(QChartAbstractLayer* layer)
    : m_widget(nullptr), m_layer(layer)
{
    connect(this, &QChartParameters::viewChanged, this, [this] {
        if (projection()) emit dataBoundsChanged();
    });
    connect(this, &QChartParameters::projectionChanged, this, &QChartParameters::dataBoundsChanged);
}

void QChartParameters::bindingChanged()
{
    if (m_widget) {
        emit viewChanged();
    } else {
        QPointer<QChartParameters> guard(this);
        emit projectionChanged();
        if (guard) emit plotAreaChanged();
    }
}

const QChartAbstractLayer* QChartParameters::layer() const
{
    return m_layer ? m_layer : m_widget->layer();
}

ChartDimension QChartParameters::dimension() const
{
    return m_layer ? m_layer->dimension() : m_widget->dimension();
}

QRectF QChartParameters::plotArea() const
{
    if (m_widget) return m_widget->plotArea();
    const auto* host = qobject_cast<const QChartAbstractWidget*>(m_layer->parent());
    return host && host->layer() == m_layer ? host->plotArea() : QRectF{};
}

const QChartAbstractProjection* QChartParameters::projection() const
{
    return m_layer ? m_layer->projection() : m_widget->projection();
}

QRectF QChartParameters::viewRect() const
{
    auto* l = qobject_cast<const QChartLayer*>(layer());
    return l ? l->viewRect() : QRectF{};
}

QCube QChartParameters::viewCube() const
{
    auto* l = qobject_cast<const QChartLayer3D*>(layer());
    return l ? l->viewCube() : QCube{};
}

QRectF QChartParameters::dataBounds() const
{
    auto* l = qobject_cast<const QChartLayer*>(layer());
    return l ? l->dataBounds() : QRectF{};
}

QCube QChartParameters::dataBounds3D() const
{
    auto* l = qobject_cast<const QChartLayer3D*>(layer());
    return l ? l->dataBounds() : QCube{};
}
