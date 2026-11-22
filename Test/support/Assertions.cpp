// Assertions.cpp —— 测试 support：相等/角度/颜色/图像差
#include "Assertions.h"

#include <QtGlobal>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace qchart_test {

namespace {

bool sameInfinity(qreal a, qreal b)
{
    return std::isinf(a) && std::isinf(b) && (a > 0.0) == (b > 0.0);
}

qreal normalizeDeg(qreal deg)
{
    qreal v = std::fmod(deg, 360.0);
    if (v < 0.0) v += 360.0;
    return v;
}

int maxChannelDiff(const QColor& a, const QColor& b, bool includeAlpha)
{
    int d = qMax(qAbs(a.red() - b.red()),
                 qMax(qAbs(a.green() - b.green()), qAbs(a.blue() - b.blue())));
    if (includeAlpha)
        d = qMax(d, qAbs(a.alpha() - b.alpha()));
    return d;
}

} // namespace

bool absEq(qreal a, qreal b, qreal eps)
{
    if (std::isnan(a) || std::isnan(b)) return false;
    if (std::isinf(a) || std::isinf(b)) return sameInfinity(a, b);
    return std::abs(a - b) <= qMax<qreal>(0.0, eps);
}

bool relEq(qreal a, qreal b, qreal relEps)
{
    if (std::isnan(a) || std::isnan(b)) return false;
    if (std::isinf(a) || std::isinf(b)) return sameInfinity(a, b);
    const qreal scale = qMax(std::abs(a), std::abs(b));
    if (scale == 0.0) return true;   // 0 与 0 相对相等；不能用 qFuzzyIsNull（会吞掉极小非零值）
    return std::abs(a - b) <= qMax<qreal>(0.0, relEps) * scale;
}

bool near(qreal a, qreal b, qreal absEps, qreal relEps)
{
    if (std::isnan(a) || std::isnan(b)) return false;
    if (std::isinf(a) || std::isinf(b)) return sameInfinity(a, b);
    const qreal diff = std::abs(a - b);
    const qreal scale = qMax(std::abs(a), std::abs(b));
    return diff <= qMax(qMax<qreal>(0.0, absEps), qMax<qreal>(0.0, relEps) * scale);
}

bool near(const QPointF& a, const QPointF& b, qreal absEps, qreal relEps)
{
    return near(a.x(), b.x(), absEps, relEps)
        && near(a.y(), b.y(), absEps, relEps);
}

bool near(const QVector3D& a, const QVector3D& b, qreal absEps, qreal relEps)
{
    return near(qreal(a.x()), qreal(b.x()), absEps, relEps)
        && near(qreal(a.y()), qreal(b.y()), absEps, relEps)
        && near(qreal(a.z()), qreal(b.z()), absEps, relEps);
}

bool near(const QRectF& a, const QRectF& b, qreal absEps, qreal relEps)
{
    // 以 left/top/width/height 为规范字段；不在此处 normalize（由调用方决定）。
    return near(a.left(), b.left(), absEps, relEps)
        && near(a.top(), b.top(), absEps, relEps)
        && near(a.width(), b.width(), absEps, relEps)
        && near(a.height(), b.height(), absEps, relEps);
}

bool angleEq(qreal aDeg, qreal bDeg, qreal epsDeg)
{
    if (std::isnan(aDeg) || std::isnan(bDeg)) return false;
    if (std::isinf(aDeg) || std::isinf(bDeg)) return false;
    const qreal a = normalizeDeg(aDeg);
    const qreal b = normalizeDeg(bDeg);
    const qreal raw = std::abs(a - b);
    const qreal shortest = qMin(raw, 360.0 - raw);
    return shortest <= qMax<qreal>(0.0, epsDeg);
}

bool pixelEq(qreal a, qreal b, qreal epsPx)
{
    return absEq(a, b, epsPx);
}

QColor compositeOver(const QColor& color, const QColor& background)
{
    if (color.alpha() == 255) return color;
    if (color.alpha() == 0) return background;
    const qreal a = color.alphaF();
    const qreal inv = 1.0 - a;
    return QColor(qRound(color.red() * a + background.red() * inv),
                  qRound(color.green() * a + background.green() * inv),
                  qRound(color.blue() * a + background.blue() * inv),
                  255);
}

bool colorNear(const QColor& actual, const QColor& expected,
               int channelTolerance, bool includeAlpha)
{
    return maxChannelDiff(actual, expected, includeAlpha) <= qMax(0, channelTolerance);
}

PixelDiff compareImages(const QImage& a, const QImage& b, const QRect& deviceRect,
                        int channelTolerance, const QColor& background)
{
    PixelDiff diff;
    if (a.size() != b.size()) {
        diff.sizeMismatch = true;
        return diff;
    }

    const QRect imgRect = a.rect();
    const QRect rect = deviceRect.intersected(imgRect);
    if (rect.isEmpty()) return diff;

    int minX = rect.right() + 1, minY = rect.bottom() + 1;
    int maxX = rect.left() - 1, maxY = rect.top() - 1;
    const int tol = qMax(0, channelTolerance);

    for (int y = rect.top(); y <= rect.bottom(); ++y) {
        for (int x = rect.left(); x <= rect.right(); ++x) {
            ++diff.total;
            const QColor ca = compositeOver(a.pixelColor(x, y), background);
            const QColor cb = compositeOver(b.pixelColor(x, y), background);
            if (maxChannelDiff(ca, cb, false) > tol) {
                ++diff.differing;
                minX = qMin(minX, x);
                minY = qMin(minY, y);
                maxX = qMax(maxX, x);
                maxY = qMax(maxY, y);
            }
        }
    }

    if (diff.differing > 0)
        diff.bounds = QRect(QPoint(minX, minY), QPoint(maxX, maxY));
    return diff;
}

QString toString(const QPointF& p)
{
    return QStringLiteral("(%1, %2)")
        .arg(p.x(), 0, 'g', 15)
        .arg(p.y(), 0, 'g', 15);
}

QString toString(const QVector3D& v)
{
    return QStringLiteral("(%1, %2, %3)")
        .arg(qreal(v.x()), 0, 'g', 9)
        .arg(qreal(v.y()), 0, 'g', 9)
        .arg(qreal(v.z()), 0, 'g', 9);
}

QString toString(const QRectF& r)
{
    return QStringLiteral("[x=%1 y=%2 w=%3 h=%4]")
        .arg(r.x(), 0, 'g', 15)
        .arg(r.y(), 0, 'g', 15)
        .arg(r.width(), 0, 'g', 15)
        .arg(r.height(), 0, 'g', 15);
}

} // namespace qchart_test
