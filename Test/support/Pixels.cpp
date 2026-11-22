// Pixels.cpp —— 测试 support：ink / bounds / DPR / logical↔device / grab
#include "Pixels.h"
#include "Assertions.h"

#include <QPixmap>
#include <QWidget>
#include <QtMath>

namespace qchart_test {

bool isInk(const QColor& color, const QColor& background, int threshold)
{
    const QColor composed = compositeOver(color, background);
    const int diff = qMax(qAbs(composed.red() - background.red()),
                          qMax(qAbs(composed.green() - background.green()),
                               qAbs(composed.blue() - background.blue())));
    return diff > qMax(0, threshold);
}

int inkIn(const QImage& image, const QRect& deviceRect,
          const QColor& background, int threshold)
{
    if (image.isNull() || deviceRect.isEmpty()) return 0;
    const QRect rect = deviceRect.intersected(image.rect());
    if (rect.isEmpty()) return 0;

    int count = 0;
    for (int y = rect.top(); y <= rect.bottom(); ++y) {
        for (int x = rect.left(); x <= rect.right(); ++x) {
            if (isInk(image.pixelColor(x, y), background, threshold))
                ++count;
        }
    }
    return count;
}

int inkInLogical(const QImage& image, const QRectF& logicalRect, qreal dpr,
                 const QColor& background, int threshold)
{
    if (image.isNull()) return 0;
    const qreal scale = (dpr > 0.0) ? dpr : image.devicePixelRatio();
    return inkIn(image, dprRect(logicalRect, scale), background, threshold);
}

int inkAll(const QImage& image, const QColor& background, int threshold)
{
    if (image.isNull()) return 0;
    return inkIn(image, image.rect(), background, threshold);
}

QRect inkBounds(const QImage& image, const QRect& deviceRect,
                const QColor& background, int threshold)
{
    if (image.isNull()) return QRect();
    const QRect rect = deviceRect.isNull()
        ? image.rect()
        : deviceRect.intersected(image.rect());
    if (rect.isEmpty()) return QRect();

    int minX = rect.right() + 1, minY = rect.bottom() + 1;
    int maxX = rect.left() - 1, maxY = rect.top() - 1;
    for (int y = rect.top(); y <= rect.bottom(); ++y) {
        for (int x = rect.left(); x <= rect.right(); ++x) {
            if (!isInk(image.pixelColor(x, y), background, threshold)) continue;
            minX = qMin(minX, x);
            minY = qMin(minY, y);
            maxX = qMax(maxX, x);
            maxY = qMax(maxY, y);
        }
    }
    if (maxX < minX || maxY < minY) return QRect();
    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}

int diffInRect(const QImage& a, const QImage& b, const QRect& deviceRect,
               int channelTolerance, const QColor& background)
{
    const PixelDiff diff = compareImages(a, b, deviceRect, channelTolerance, background);
    return diff.sizeMismatch ? -1 : diff.differing;
}

int diffInLogicalRect(const QImage& a, const QImage& b, const QRectF& logicalRect,
                      qreal dpr, int channelTolerance, const QColor& background)
{
    if (a.isNull() || b.isNull()) return -1;
    const qreal scale = (dpr > 0.0) ? dpr : a.devicePixelRatio();
    return diffInRect(a, b, dprRect(logicalRect, scale), channelTolerance, background);
}

QRect dprRect(const QRectF& logical, qreal dpr)
{
    if (dpr <= 0.0) return QRect();
    const QRectF r = logical.normalized();
    if (r.isEmpty()) return QRect();

    const int left   = qFloor(r.left() * dpr);
    const int top    = qFloor(r.top() * dpr);
    const int right  = qCeil(r.right() * dpr);
    const int bottom = qCeil(r.bottom() * dpr);
    return QRect(left, top, right - left, bottom - top);
}

QPoint dprPoint(const QPointF& logical, qreal dpr)
{
    if (dpr <= 0.0) return QPoint();
    return QPoint(qFloor(logical.x() * dpr), qFloor(logical.y() * dpr));
}

QImage grabWidget(QWidget* widget)
{
    if (!widget) return QImage();
    const QPixmap pm = widget->grab();
    if (pm.isNull()) return QImage();
    QImage image = pm.toImage();
    image.setDevicePixelRatio(pm.devicePixelRatio());
    return image;
}

} // namespace qchart_test
