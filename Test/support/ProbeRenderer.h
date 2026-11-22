// ProbeRenderer.h —— 测试 support：暴露 QPainterChartRenderer 的受保护阶段并计数
#pragma once

#include "QPainterChartRenderer.h"

namespace qchart_test {

class ProbePainterRenderer : public QPainterChartRenderer
{
public:
    using QPainterChartRenderer::QPainterChartRenderer;

    void runTransform(QChartScene& scene) { transformNumericToCartesian(scene); }
    void runCull(QChartScene& scene) { cullAndResolveLabels(scene); }
    void runDrawPrimitives(QChartScene& scene, QPaintDevice* device)
    {
        drawPrimitives(scene, device);
    }
    void runDrawLabels(QChartScene& scene, QPaintDevice* device)
    {
        drawLabels(scene, device);
    }

    int transformCount() const { return m_transformCount; }
    int cullCount() const { return m_cullCount; }
    int drawPrimitivesCount() const { return m_drawPrimitivesCount; }
    int drawLabelsCount() const { return m_drawLabelsCount; }
    void resetCounts();

protected:
    void transformNumericToCartesian(QChartScene& scene) override;
    void cullAndResolveLabels(QChartScene& scene) override;
    void drawPrimitives(QChartScene& scene, QPaintDevice* device) override;
    void drawLabels(QChartScene& scene, QPaintDevice* device) override;

private:
    int m_transformCount = 0;
    int m_cullCount = 0;
    int m_drawPrimitivesCount = 0;
    int m_drawLabelsCount = 0;
};

} // namespace qchart_test
