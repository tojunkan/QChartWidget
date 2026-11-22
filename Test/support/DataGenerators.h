// DataGenerators.h —— 测试 support：确定性测试数据
// 约定：
//   · 所有生成器确定性；scatterCloud 用显式 seed；
//   · surfaceGrid 行主序（r*cols+c）；
//   · lineWithNaN 在 n>=3 时把下标 n/3 与 2n/3 的点置为 (NaN,NaN)。
#pragma once

#include <QVector>
#include <functional>

#include "QDataPoint.h"
#include "QDataPoint3D.h"

namespace qchart_test {

QVector<QDataPoint> sineWave(int n, qreal x0, qreal x1, qreal amp, qreal freq);

QVector<QDataPoint> lineWithNaN(int n, qreal x0, qreal x1);

QVector<QDataPoint> scatterCloud(int n, qreal x0, qreal x1,
                                 qreal y0, qreal y1, quint32 seed = 1);

QVector<QDataPoint3D> sphericalCloud(int n, qreal radius);

QVector<QDataPoint3D> surfaceGrid(int rows, int cols,
                                  qreal x0, qreal x1, qreal y0, qreal y1,
                                  std::function<qreal(qreal, qreal)> z);

} // namespace qchart_test
