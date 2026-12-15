#pragma once
#include "QChartAbstractSeries.h"
#include <QVector>
#include "QChartLayer3D.h"

class QChartParameters;

// Grid geometry owned by a Layer. It reads the layer's read-only Parameters
// directly and publishes ordinary read-only primitives; it is not a member of
// the external series list.
class QGridSeries : public QChartAbstractSeries
{
    Q_OBJECT
public:
    using Mode = QChartLayer3D::GridMode;
    using TickRule = QChartAbstractLayer::GridTickRule;

    const QChartParameters* parameters() const { return m_parameters; }

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);
    Mode effectiveMode() const;

    TickRule tickRule() const { return m_tickRule; }
    void setTickRule(TickRule rule);

    qreal lineWidth() const { return m_lineWidth; }
    void setLineWidth(qreal width);

    int count() const override;
    void collectPrimitives(QChartSegment& seg) const override;

private:
    friend class QChartAbstractLayer;
    explicit QGridSeries(const QChartParameters* parameters);

    QVector<QChartPrimitive> buildPrimitives(bool reportBoxFallback) const;

    const QChartParameters* m_parameters = nullptr;
    Mode m_mode = Mode::FaceLine;
    TickRule m_tickRule;
    qreal m_lineWidth = 1.0;
    mutable bool m_boxWarningEmitted = false;
};
