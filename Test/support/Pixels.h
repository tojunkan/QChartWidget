// Pixels.h —— 测试 support：ink / bounds / DPR / logical↔device / grab
// 语义（与 docs/testing/test_architecture.md 一致）：
//   · plotArea / QWidget 坐标 / camera.project 是 logical 像素；
//   · QImage/QPixmap 存储、FBO 读回是 device 像素；
//   · inkIn/diffInRect 收 device QRect；inkInLogical/diffInLogicalRect 收 logical QRectF；
//   · QRect 的 right()/bottom() 含端点；越界 clamp；
//   · dprRect 用 floor(left/top)、ceil(right/bottom)，覆盖所有被部分碰到的像素。
#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRectF>

class QWidget;

namespace qchart_test {

/// 先 source-over 合成到 background，再取最大通道差 > threshold
bool isInk(const QColor& color, const QColor& background = Qt::white, int threshold = 25);

/// deviceRect 是 device 像素；QRect 的 right()/bottom() 含端点
int inkIn(const QImage& image, const QRect& deviceRect,
          const QColor& background = Qt::white, int threshold = 25);

/// logicalRect 是 logical 像素；dpr<=0 时用 image.devicePixelRatio()
int inkInLogical(const QImage& image, const QRectF& logicalRect, qreal dpr = 0.0,
                 const QColor& background = Qt::white, int threshold = 25);

int inkAll(const QImage& image, const QColor& background = Qt::white, int threshold = 25);

/// 返回 device 像素包围盒（QRect 含端点）；无 ink 返回 null QRect
QRect inkBounds(const QImage& image, const QRect& deviceRect = QRect(),
                const QColor& background = Qt::white, int threshold = 25);

/// 尺寸不同返回 -1
int diffInRect(const QImage& a, const QImage& b, const QRect& deviceRect,
               int channelTolerance = 0, const QColor& background = Qt::white);

int diffInLogicalRect(const QImage& a, const QImage& b, const QRectF& logicalRect,
                      qreal dpr = 0.0, int channelTolerance = 0,
                      const QColor& background = Qt::white);

/// logical → device：floor(left/top)、ceil(right/bottom)
QRect dprRect(const QRectF& logical, qreal dpr);

/// logical 点 → 所在 device 像素（floor）
QPoint dprPoint(const QPointF& logical, qreal dpr);

/// 返回 device-pixel image；devicePixelRatio 取 widget 的 DPR
QImage grabWidget(QWidget* widget);

} // namespace qchart_test
