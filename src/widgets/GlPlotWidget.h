#pragma once

#include <QOpenGLWidget>

class QChartAbstractWidget;

// Internal plot surface. The chart owns it and handles all input.
class GlPlotWidget final : public QOpenGLWidget
{
public:
    explicit GlPlotWidget(QChartAbstractWidget* owner);

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;

private:
    QChartAbstractWidget* const m_owner;
    bool m_ready = false;
};
