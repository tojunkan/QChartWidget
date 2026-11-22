// DataGenerators.cpp —— 测试 support：确定性测试数据
#include "DataGenerators.h"

#include <QRandomGenerator>
#include <QtMath>
#include <cmath>

namespace qchart_test {

QVector<QDataPoint> sineWave(int n, qreal x0, qreal x1, qreal amp, qreal freq)
{
    QVector<QDataPoint> out;
    if (n <= 0) return out;
    out.reserve(n);

    const qreal den = (n > 1) ? qreal(n - 1) : 1.0;
    const qreal span = x1 - x0;
    for (int i = 0; i < n; ++i) {
        const qreal x = x0 + span * qreal(i) / den;
        const qreal phase = qFuzzyIsNull(span)
            ? 0.0
            : 2.0 * M_PI * freq * (x - x0) / span;
        out.append(QDataPoint(x, amp * qSin(phase)));
    }
    return out;
}

QVector<QDataPoint> lineWithNaN(int n, qreal x0, qreal x1)
{
    QVector<QDataPoint> out;
    if (n <= 0) return out;
    out.reserve(n);

    const qreal den = (n > 1) ? qreal(n - 1) : 1.0;
    const int nanA = (n >= 3) ? n / 3 : -1;
    const int nanB = (n >= 3) ? (2 * n) / 3 : -1;

    for (int i = 0; i < n; ++i) {
        if (i == nanA || i == nanB) {
            out.append(QDataPoint(qQNaN(), qQNaN()));
            continue;
        }
        const qreal x = x0 + (x1 - x0) * qreal(i) / den;
        out.append(QDataPoint(x, qSin(x)));
    }
    return out;
}

QVector<QDataPoint> scatterCloud(int n, qreal x0, qreal x1,
                                 qreal y0, qreal y1, quint32 seed)
{
    QVector<QDataPoint> out;
    if (n <= 0) return out;
    out.reserve(n);

    QRandomGenerator rng(seed);
    const qreal xSpan = x1 - x0;
    const qreal ySpan = y1 - y0;
    for (int i = 0; i < n; ++i) {
        const qreal x = x0 + rng.generateDouble() * xSpan;
        const qreal y = y0 + rng.generateDouble() * ySpan;
        out.append(QDataPoint(x, y));
    }
    return out;
}

QVector<QDataPoint3D> sphericalCloud(int n, qreal radius)
{
    QVector<QDataPoint3D> out;
    if (n <= 0) return out;
    out.reserve(n);

    const qreal goldenAngle = 2.399963229728653;   // π(3-√5)
    for (int i = 0; i < n; ++i) {
        const qreal u = 1.0 - 2.0 * (qreal(i) + 0.5) / qreal(n);   // [-1,1]
        const qreal rho = std::sqrt(qMax<qreal>(0.0, 1.0 - u * u));
        const qreal theta = goldenAngle * qreal(i);
        out.append(QDataPoint3D(radius * rho * qCos(theta),
                                radius * rho * qSin(theta),
                                radius * u));
    }
    return out;
}

QVector<QDataPoint3D> surfaceGrid(int rows, int cols,
                                  qreal x0, qreal x1, qreal y0, qreal y1,
                                  std::function<qreal(qreal, qreal)> z)
{
    QVector<QDataPoint3D> out;
    if (rows <= 0 || cols <= 0) return out;
    out.reserve(rows * cols);

    const qreal rowDen = (rows > 1) ? qreal(rows - 1) : 1.0;
    const qreal colDen = (cols > 1) ? qreal(cols - 1) : 1.0;
    for (int r = 0; r < rows; ++r) {
        const qreal v = y0 + (y1 - y0) * qreal(r) / rowDen;
        for (int c = 0; c < cols; ++c) {
            const qreal u = x0 + (x1 - x0) * qreal(c) / colDen;
            const qreal zValue = z ? z(u, v) : 0.0;
            out.append(QDataPoint3D(u, v, zValue));
        }
    }
    return out;
}

} // namespace qchart_test
