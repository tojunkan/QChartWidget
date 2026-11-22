// ProbeRenderer.cpp —— 测试 support：暴露 QPainterChartRenderer 的受保护阶段并计数
#include "ProbeRenderer.h"

namespace qchart_test {

void ProbePainterRenderer::resetCounts()
{
    m_transformCount = 0;
    m_cullCount = 0;
    m_drawPrimitivesCount = 0;
    m_drawLabelsCount = 0;
}

void ProbePainterRenderer::transformNumericToCartesian(QChartScene& scene)
{
    ++m_transformCount;
    QPainterChartRenderer::transformNumericToCartesian(scene);
}

void ProbePainterRenderer::cullAndResolveLabels(QChartScene& scene)
{
    ++m_cullCount;
    QPainterChartRenderer::cullAndResolveLabels(scene);
}

void ProbePainterRenderer::drawPrimitives(QChartScene& scene, QPaintDevice* device)
{
    ++m_drawPrimitivesCount;
    QPainterChartRenderer::drawPrimitives(scene, device);
}

void ProbePainterRenderer::drawLabels(QChartScene& scene, QPaintDevice* device)
{
    ++m_drawLabelsCount;
    QPainterChartRenderer::drawLabels(scene, device);
}

} // namespace qchart_test
