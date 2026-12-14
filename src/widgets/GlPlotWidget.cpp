#include "GlPlotWidget.h"
#include "QChartAbstractWidget.h"
#include "QChartGL.h"
#include <QOpenGLContext>
#include <QOpenGLFunctions_4_3_Core>
#include <QOpenGLVersionFunctionsFactory>
#include <QtMath>

extern void qchartSetGLPixelRatio(qreal);

GlPlotWidget::GlPlotWidget(QChartAbstractWidget* owner)
    : QOpenGLWidget(owner)
    , m_owner(owner)
{
    setFormat(QChartGL::surfaceFormat());
    setAttribute(Qt::WA_TransparentForMouseEvents);   // 交互事件仍由外层 widget 统一分发
    hide();                                            // setRenderBackend(OpenGL) 时显示
}

void GlPlotWidget::initializeGL() { m_ready = true; }

void GlPlotWidget::paintGL()
{
    if (!m_ready) return;

    // ★ t13(HiDPI 修复)：视口必须用设备像素尺寸（FBO/默认帧缓冲按 devicePixelRatio
    // 分配：Windows DPR=1.5 时 FBO=498x416 而逻辑尺寸 332x277）。用逻辑尺寸会令
    // GL 内容只占 FBO 左下、中心采样落空。逻辑中心 → 设备中心由视口变换保证
    // （u_viewProj 的 aspect 与逻辑/设备一致——等比缩放不改变中心/几何比例）。
    auto* f = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_3_Core>(context());
    if (!f) return;
    const int vpW = qRound(width() * devicePixelRatioF());
    const int vpH = qRound(height() * devicePixelRatioF());
    f->glViewport(0, 0, vpW, vpH);
    f->glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // t14(HiDPI)：每帧向 GL 渲染器注入宿主 DPR（点尺寸/线宽按设备像素放大，
    // 保持与 CPU QPainter 逻辑像素语义对等）；DPR=1 时注入 1 → 零变化。
    qchartSetGLPixelRatio(devicePixelRatioF());

    // plotArea 内内容：各 layer 快照 → GL 渲染（标签 QPainter 覆盖层由 renderer 完成）
    m_owner->runFrame(this, true);
}

void GlPlotWidget::resizeGL(int w, int h) {
    Q_UNUSED(w); Q_UNUSED(h);   // 视口每次 paintGL 设置
}
