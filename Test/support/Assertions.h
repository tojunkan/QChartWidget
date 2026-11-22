// Assertions.h —— 测试 support：相等/角度/颜色/图像差
// 语义（与 docs/testing/test_architecture.md 一致）：
//   absEq  : |a-b| <= eps
//   relEq  : |a-b| <= relEps * max(|a|,|b|)
//   near   : |a-b| <= max(absEps, relEps * max(|a|,|b|))
//   fuzzyEq: near 的类型化别名（qreal/点/向量/矩形分量逐项）
//   angleEq: 归一化后最短角差 min(|a-b|, 360-|a-b|)
//   pixelEq: 屏幕位置的绝对像素容差
// NaN 一律不相等；Inf 只与同号 Inf 相等。
// compareImages 的 rect 是 **device 像素**；两张图先合成到同一背景，再逐通道绝对差。
#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QVector3D>

namespace qchart_test {

// ---------- 浮点相等 ----------
bool absEq(qreal a, qreal b, qreal eps);
bool relEq(qreal a, qreal b, qreal relEps);
bool near(qreal a, qreal b, qreal absEps = 1e-9, qreal relEps = 1e-9);

bool near(const QPointF& a, const QPointF& b, qreal absEps = 1e-9, qreal relEps = 1e-9);
bool near(const QVector3D& a, const QVector3D& b, qreal absEps = 1e-6, qreal relEps = 1e-6);
bool near(const QRectF& a, const QRectF& b, qreal absEps = 1e-9, qreal relEps = 1e-9);

inline bool fuzzyEq(qreal a, qreal b) { return near(a, b); }
inline bool fuzzyEq(const QPointF& a, const QPointF& b) { return near(a, b); }
inline bool fuzzyEq(const QVector3D& a, const QVector3D& b) { return near(a, b); }
inline bool fuzzyEq(const QRectF& a, const QRectF& b) { return near(a, b); }

/// 归一化到 [0,360) 后的最短角差 <= epsDeg
bool angleEq(qreal aDeg, qreal bDeg, qreal epsDeg = 1e-6);

/// 屏幕位置专用：绝对像素容差
bool pixelEq(qreal a, qreal b, qreal epsPx = 0.5);

// ---------- 颜色/图像 ----------
/// source-over 合成到背景（背景不透明）；alpha=255 时原样返回
QColor compositeOver(const QColor& color, const QColor& background);

/// 逐通道整数绝对差；默认忽略 alpha
bool colorNear(const QColor& actual, const QColor& expected,
               int channelTolerance = 0, bool includeAlpha = false);

struct PixelDiff {
    int differing = 0;        // 超容差的像素数
    int total = 0;            // 参与比较的像素数
    QRect bounds;             // 差异像素的包围盒（无差异为 null）
    bool sizeMismatch = false;// 两张图 device 尺寸不一致（此时 total=0）
};

/// rect 是 device 像素；两图先合成到 background，再逐通道绝对差。
PixelDiff compareImages(const QImage& a, const QImage& b, const QRect& deviceRect,
                        int channelTolerance = 0, const QColor& background = Qt::white);

// ---------- 失败信息 ----------
QString toString(const QPointF& p);
QString toString(const QVector3D& v);
QString toString(const QRectF& r);

} // namespace qchart_test
