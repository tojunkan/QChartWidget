#include "QGridSeries.h"
#include "QChartParameters.h"
#include "QChartAbstractProjection.h"

#include <QDebug>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr int kDefaultTickTarget = 6;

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

QVector<qreal> defaultTicks(qreal lo, qreal hi)
{
    if (!(hi > lo) || !std::isfinite(lo) || !std::isfinite(hi))
        return {};

    const qreal rough = (hi - lo) / kDefaultTickTarget;
    const qreal magnitude = std::pow(10.0, std::floor(std::log10(rough)));
    if (!(magnitude > 0.0) || !std::isfinite(magnitude))
        return {};

    const qreal normalized = rough / magnitude;
    const qreal step = magnitude
        * (normalized <= 1.0 ? 1.0 : normalized <= 2.0 ? 2.0 :
           normalized <= 5.0 ? 5.0 : 10.0);
    if (!(step > 0.0) || !std::isfinite(step))
        return {};

    const qreal eps = 1e-9 * qMax(1.0, qMax(qAbs(lo), qAbs(hi)));
    const qreal first = std::ceil((lo - eps) / step) * step;
    QVector<qreal> ticks;
    for (int i = 0; i < 10000; ++i) {
        const qreal value = first + i * step;
        if (value > hi + eps)
            break;
        if (value >= lo - eps)
            ticks.append(qBound(lo, value, hi));
    }
    return ticks;
}

QVector<qreal> cleanTicks(QVector<qreal> values, qreal lo, qreal hi)
{
    const qreal eps = 1e-9 * qMax(1.0, qMax(qAbs(lo), qAbs(hi)));
    QVector<qreal> result;
    result.reserve(values.size());
    for (qreal value : values) {
        if (!std::isfinite(value))
            continue;
        if (value < lo - eps || value > hi + eps)
            continue;
        result.append(qBound(lo, value, hi));
    }
    std::sort(result.begin(), result.end());
    int write = 0;
    for (int i = 0; i < result.size(); ++i) {
        if (write == 0
            || qAbs(result[i] - result[write - 1]) > eps) {
            result[write++] = result[i];
        }
    }
    result.resize(write);
    return result;
}

QVector<qreal> ticksFor(const QGridSeries::TickRule& rule, qreal lo, qreal hi, int dimension)
{
    if (!(hi > lo) || !std::isfinite(lo) || !std::isfinite(hi))
        return {};
    return cleanTicks(rule ? rule(lo, hi, dimension) : defaultTicks(lo, hi), lo, hi);
}

QVector3D vec(qreal x, qreal y, qreal z)
{
    return QVector3D(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
}

void appendLine(QVector<QChartPrimitive>& out, const QVector3D& a, const QVector3D& b,
                const QColor& color, qreal width)
{
    QChartPrimitive p;
    p.type = QChartPrimitive::Type::Path;
    p.numVerts = {a, b};
    p.color = color;
    p.penWidth = static_cast<float>(width);
    out.append(p);
}

} // namespace

QGridSeries::QGridSeries(const QChartParameters* parameters)
    : QChartAbstractSeries(QStringLiteral("grid"), nullptr),
      m_parameters(parameters)
{
    m_themeColor = QColor("#DCDCDC");
    if (m_parameters) {
        auto* parameters = const_cast<QChartParameters*>(m_parameters);
        connect(parameters, &QChartParameters::dataBoundsChanged, this, [this] { invalidate(); });
        connect(parameters, &QChartParameters::projectionChanged, this, [this] {
            m_boxWarningEmitted = false;
            invalidate();
        });
    }
}

void QGridSeries::setMode(Mode mode)
{
    if (m_mode == mode)
        return;
    m_mode = mode;
    m_boxWarningEmitted = false;
    invalidate();
}

QGridSeries::Mode QGridSeries::effectiveMode() const
{
    if (m_mode != Mode::Box)
        return m_mode;
    const auto* projection = m_parameters ? m_parameters->projection() : nullptr;
    return projection && projection->isIdentityMapping() ? Mode::Box : Mode::FaceLine;
}

void QGridSeries::setTickRule(TickRule rule)
{
    m_tickRule = std::move(rule);
    invalidate();
}

void QGridSeries::setLineWidth(qreal width)
{
    width = qMax(0.5, width);
    if (qFuzzyCompare(m_lineWidth, width))
        return;
    m_lineWidth = width;
    invalidate();
}

int QGridSeries::count() const
{
    return buildPrimitives(false).size();
}

void QGridSeries::collectPrimitives(QChartSegment& seg) const
{
    const auto primitives = buildPrimitives(true);
    seg.prims.reserve(seg.prims.size() + primitives.size());
    for (const QChartPrimitive& primitive : primitives)
        seg.prims.append(primitive);
}

QVector<QChartPrimitive> QGridSeries::buildPrimitives(bool reportBoxFallback) const
{
    QVector<QChartPrimitive> out;
    if (!m_parameters)
        return out;

    const auto* projection = m_parameters->projection();
    if (!projection)
        return out;

    const QColor lineColor = color();
    const auto addLine = [&](const QVector3D& a, const QVector3D& b) {
        appendLine(out, a, b, lineColor, m_lineWidth);
    };

    if (m_parameters->dimension() == ChartDimension::D2) {
        const QRectF bounds = m_parameters->dataBounds();
        if (!finiteRect(bounds))
            return out;
        const qreal u0 = bounds.left();
        const qreal u1 = bounds.right();
        const qreal v0 = bounds.top();
        const qreal v1 = bounds.bottom();
        const auto uTicks = ticksFor(m_tickRule, u0, u1, 0);
        const auto vTicks = ticksFor(m_tickRule, v0, v1, 1);
        for (qreal b : vTicks)
            addLine(vec(u0, b, 0), vec(u1, b, 0));
        for (qreal a : uTicks)
            addLine(vec(a, v0, 0), vec(a, v1, 0));
        return out;
    }

    const QCube box = m_parameters->dataBounds3D();
    if (!finiteCube(box))
        return out;
    const qreal u0 = box.min.x();
    const qreal u1 = box.max.x();
    const qreal v0 = box.min.y();
    const qreal v1 = box.max.y();
    const qreal w0 = box.min.z();
    const qreal w1 = box.max.z();

    Mode mode = m_mode;
    if (mode == Mode::Box && !projection->isIdentityMapping()) {
        if (reportBoxFallback && !m_boxWarningEmitted) {
            m_boxWarningEmitted = true;
            qWarning("QGridSeries: Box requires identity mapping; falling back to FaceLine");
        }
        mode = Mode::FaceLine;
    }

    if (mode == Mode::Box) {
        for (qreal y : {v0, v1})
            for (qreal z : {w0, w1})
                addLine(vec(u0, y, z), vec(u1, y, z));
        for (qreal x : {u0, u1})
            for (qreal z : {w0, w1})
                addLine(vec(x, v0, z), vec(x, v1, z));
        for (qreal x : {u0, u1})
            for (qreal y : {v0, v1})
                addLine(vec(x, y, w0), vec(x, y, w1));

        const auto uTicks = ticksFor(m_tickRule, u0, u1, 0);
        const auto vTicks = ticksFor(m_tickRule, v0, v1, 1);
        for (qreal b : vTicks)
            addLine(vec(u0, b, w0), vec(u1, b, w0));
        for (qreal a : uTicks)
            addLine(vec(a, v0, w0), vec(a, v1, w0));
        return out;
    }

    if (mode == Mode::FaceLine) {
        const qreal uc = (u0 + u1) / 2.0;
        const qreal vc = (v0 + v1) / 2.0;
        const qreal wc = (w0 + w1) / 2.0;
        const int samples = qMax(2, projection->samplingSegmentsHint());
        const int rows = samples;
        const int cols = samples;
        QVector<QVector3D> verts;
        verts.reserve(rows * cols);
        for (int r = 0; r < rows; ++r) {
            const qreal v = v0 + (v1 - v0) * r / (rows - 1);
            for (int c = 0; c < cols; ++c) {
                const qreal u = u0 + (u1 - u0) * c / (cols - 1);
                verts.append(vec(u, v, wc));
            }
        }
        QColor faceColor = lineColor;
        faceColor.setAlpha(qMin(90, lineColor.alpha()));
        out.append(generatePrimitive(QChartPrimitive::Type::Grid, verts, faceColor, rows, cols));
        addLine(vec(uc, vc, w0), vec(uc, vc, w1));
        return out;
    }

    const auto uTicks = ticksFor(m_tickRule, u0, u1, 0);
    const auto vTicks = ticksFor(m_tickRule, v0, v1, 1);
    const auto wTicks = ticksFor(m_tickRule, w0, w1, 2);
    for (qreal b : vTicks)
        for (qreal c : wTicks)
            addLine(vec(u0, b, c), vec(u1, b, c));
    for (qreal a : uTicks)
        for (qreal c : wTicks)
            addLine(vec(a, v0, c), vec(a, v1, c));
    for (qreal a : uTicks)
        for (qreal b : vTicks)
            addLine(vec(a, b, w0), vec(a, b, w1));
    return out;
}
