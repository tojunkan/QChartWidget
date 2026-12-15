#include "QBarSeries.h"
#include <cmath>

QBarSeries::QBarSeries(const QString& name, QObject* parent)
    : QChartSeries(name, parent) {
    m_themeColor = QColor("#2196F3");
}

void QBarSeries::append(qreal left, qreal top, qreal right, qreal bottom) {
    if (!canEditData()) return;
    m_rects.append(QRectF(QPointF(left, bottom), QPointF(right, top)));
    emit dataChanged();
}

void QBarSeries::append(const QRectF& rect) {
    if (!canEditData()) return;
    m_rects.append(rect);
    emit dataChanged();
}

void QBarSeries::replace(int i, const QRectF& rect) {
    if (!canEditData()) return;
    if (i < 0 || i >= m_rects.size()) return;
    m_rects[i] = rect;
    emit dataChanged();
}

void QBarSeries::remove(int i) {
    if (!canEditData()) return;
    if (i < 0 || i >= m_rects.size()) return;
    m_rects.removeAt(i);
    emit dataChanged();
}

void QBarSeries::clear() {
    if (m_rects.isEmpty() && !hasDataProvider()) return;
    resetProvider();
    m_rects.clear();
    emit dataChanged();
}

void QBarSeries::collectPrimitives(QChartSegment& seg) const {

    const QColor fill = m_fillColor.isValid() ? m_fillColor : color();
    const bool hasBorder = (m_pen.style() != Qt::NoPen);
    const QColor border = hasBorder ? m_pen.color() : fill;
    const qreal penW = hasBorder ? qMax(1.0, m_pen.widthF()) : 1.0;

    for (const QRectF& r : rectangles()) {

        const qreal l = r.left();
        const qreal rr = r.right();
        const qreal b = r.bottom();
        const qreal t = r.top();
        if (!std::isfinite(l) || !std::isfinite(rr) || !std::isfinite(b) || !std::isfinite(t))
            continue;

        QChartPrimitive p;
        p.type = QChartPrimitive::Type::Rect;

        p.numRect = QRectF(QPointF(qMin(l, rr), qMin(b, t)),
                           QPointF(qMax(l, rr), qMax(b, t))).normalized();
        p.fillColor = fill;
        p.color = border;
        p.penWidth = static_cast<float>(penW);
        seg.prims.append(p);
    }
}
