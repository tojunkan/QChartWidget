// QChartAbstractWidget.cpp —— 图表抽象基类实现（S0+批次 A：纯容器）
#include "QChartAbstractWidget.h"
#include "QChartAbstractLayer.h"
#include "QChartAxis.h"   // 4a：层列表改抽象层类型
#include "QChartPlotAreaLayout.h"   // t82：GL 宿主几何改由布局阶段应用
#include "QPainterChartRenderer.h"
#include "QOpenGLChartRenderer.h"
#include "QChartGL.h"
#include <QOpenGLWidget>
#include <QOpenGLContext>
#include <QOpenGLFunctions_4_3_Core>
#include <QOpenGLVersionFunctionsFactory>
#include <QPainter>
#include <QScopedValueRollback>
#include <QImage>
#include <QtMath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(logAbstractWidget, "chart.abstractwidget")

// t14(HiDPI)：GL 渲染器 DPR 注入通道（定义于 QOpenGLChartRenderer.cpp；头文件不动——
// 正式 setPixelRatio API 随渲染器配置阶段落头）
extern void qchartSetGLPixelRatio(qreal);

// ===== GlPlotWidget：plotArea 对齐的 QOpenGLWidget 子控件（替换旧全窗 GlHost）=====
// GL 只画 plotArea 内；plotArea 外（边框轴 drawAtEdge/标题）由外层 widget QPainter 画，互不遮挡。
// 旧 GlHost（全窗覆盖 + legend overlay）已整体后置，随图例/Phase-1 恢复。
// （类名保持全局可见：QChartAbstractWidget 以 friend 授予渲染编排访问）
class GlPlotWidget : public QOpenGLWidget
{
public:
    explicit GlPlotWidget(QChartAbstractWidget* owner)
        : QOpenGLWidget(owner)
        , m_owner(owner)
    {
        setFormat(QChartGL::surfaceFormat());
        setAttribute(Qt::WA_TransparentForMouseEvents);   // 交互事件仍由外层 widget 统一分发
        hide();                                            // setRenderBackend(OpenGL) 时显示
    }

protected:
    void initializeGL() override { m_ready = true; }

    void paintGL() override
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

    void resizeGL(int w, int h) override {
        Q_UNUSED(w); Q_UNUSED(h);   // 视口每次 paintGL 设置
    }

private:
    QChartAbstractWidget* m_owner;
    bool m_ready = false;
};

// ===== 构造 / 析构 =====

QChartAbstractWidget::QChartAbstractWidget(ChartDimension dimension, QWidget* parent)
    : QWidget(parent), m_dimension(dimension)
{
    setMouseTracking(true);
    setMinimumSize(200, 150);
    m_cpuRenderer = std::make_unique<QPainterChartRenderer>();

    // t82（第一步）：GL 宿主几何改由 QLayout 在**布局阶段**应用（不再在绘制回调里 setGeometry）。
    // 布局常驻（CPU 后端下无宿主 = 空转），故障边界见 QChartPlotAreaLayout 头注释。
    m_plotAreaLayout = new QChartPlotAreaLayout(nullptr, this);
    setLayout(m_plotAreaLayout);
}

QChartAbstractWidget::~QChartAbstractWidget()
{
    // 释放 GL 批次资源（上下文仍存活时），随后成员按声明逆序析构（glHost → glRenderer）
    detach();
    if (m_glHost && m_glRenderer) {
        m_glHost->makeCurrent();
        m_glRenderer->clearBatches();
    }
    // t82：宿主即将销毁 → 先从布局摘除（布局项不得引用已销毁控件）
    if (m_plotAreaLayout)
        m_plotAreaLayout->setHost(nullptr);
}

// ===== 渲染后端 =====

void QChartAbstractWidget::setRenderBackend(RenderBackend backend)
{
    if (structureLocked() || m_renderBackend == backend) return;

    if (backend == RenderBackend::OpenGL) {
        // ---- 切 GPU：创建 plotArea 对齐 GL 子控件 + GL 渲染器 ----
        if (!m_glRenderer)
            m_glRenderer = std::make_unique<QOpenGLChartRenderer>();
        if (!m_glHost) {
            m_glHost = std::make_unique<GlPlotWidget>(this);
            m_glHostWidgetRaw = m_glHost.get();
        }
        m_renderBackend = RenderBackend::OpenGL;
        m_layoutDirty = true;          // 需要重算 plotArea 并摆放子控件
        // t82：几何不再直接 setGeometry —— 交给布局（Qt 布局阶段应用）。
        // 首个 relayout 之前先给一个同源几何初值（见 resizeEvent 注释），避免宿主停在空/默认几何。
        if (m_plotAreaLayout) {
            m_plotAreaLayout->setHost(m_glHost.get());
            m_plotAreaLayout->setPlotArea(m_plotArea.isEmpty() ? calculatePlotArea().toRect()
                                                               : m_plotArea.toRect());
            m_plotAreaLayout->invalidate();
        }
        m_glHost->show();
    } else {
        // ---- 切 CPU：先把宿主从布局摘除，再销毁 GL 宿主（不创建 GL 子控件）----
        if (m_plotAreaLayout)
            m_plotAreaLayout->setHost(nullptr);
        if (m_glHost && m_glRenderer) {
            m_glHost->makeCurrent();
            m_glRenderer->clearBatches();
        }
        m_glHost.reset();
        m_glHostWidgetRaw = nullptr;
        m_glRenderer.reset();
        m_renderBackend = RenderBackend::QPainter;
    }
    scheduleRepaint();
}

// ===== 图层管理 =====

QChartAbstractLayer* QChartAbstractWidget::layer() const
{
    return m_layer.data();
}


// ===== 布局 =====

void QChartAbstractWidget::setMargins(qreal left, qreal top, qreal right, qreal bottom)
{
    m_marginLeft = left; m_marginTop = top; m_marginRight = right; m_marginBottom = bottom;
    m_layoutDirty = true;
    QCHART_DIRTY_MSG(QStringLiteral("widget: setMargins(%1,%2,%3,%4) -> m_layoutDirty")
                         .arg(left).arg(top).arg(right).arg(bottom));
    scheduleRepaint();
}

void QChartAbstractWidget::relayout()
{
    m_layoutDirty = false;
    const QRectF oldPlotArea = m_plotArea;
    const QRectF newPlotArea = calculatePlotArea();
    if (newPlotArea != m_plotArea) {
        QCHART_DIRTY_MSG(QStringLiteral("widget: relayout -> plotArea %1,%2 %3x%4 → %5,%6 %7x%8")
                             .arg(oldPlotArea.x()).arg(oldPlotArea.y())
                             .arg(oldPlotArea.width()).arg(oldPlotArea.height())
                             .arg(newPlotArea.x()).arg(newPlotArea.y())
                             .arg(newPlotArea.width()).arg(newPlotArea.height()));
        m_plotArea = newPlotArea;
        emit plotAreaChanged(m_plotArea);
    }
    if ((m_fitPending || oldPlotArea != m_plotArea) && m_plotArea.isValid() && !axes().isEmpty()) {
        m_fitPending = false;
        onPlotAreaChanged(m_plotArea);   // 4e：像素侧驱动（子类重 fit 相机）
    }
    layoutGlHost();
}

void QChartAbstractWidget::layoutGlHost()
{
    // t82（第一步）：**不再**在绘制回调里直接 setGeometry —— 只把目标矩形交给布局并 invalidate()；
    // 真正的几何应用发生在 Qt 的**布局阶段**（事件阶段）的 QChartPlotAreaLayout::setGeometry()。
    // 内容脏模型与 plotArea 计算时机均不变（见 QChartPlotAreaLayout 头注释的边界说明）。
    if (m_plotAreaLayout) {
        m_plotAreaLayout->setPlotArea(m_plotArea.toRect());
        m_plotAreaLayout->invalidate();
    }
}

// ===== 上下文推送 / 渲染编排 =====

void QChartAbstractWidget::pushContextToLayers()
{
    const QChartAbstractProjection* proj = projection();
    const QColor bg = sceneBackgroundColor();
    if (!m_layer) return;
    m_layer->setSceneProjection(proj);
    m_layer->setScenePlotArea(m_plotArea);
    m_layer->setSceneBackground(bg);
}

void QChartAbstractWidget::renderLayers(QPaintDevice* device)
{
    if (!m_cpuRenderer || axes().isEmpty()) return;
    pushContextToLayers();   // plotArea/投影/背景 → 层场景（渲染前恒同步，幂等）
    // 收集只由脏表驱动；脏则重建相应段（新段 cartValid=false → renderer 只算这些段）
    m_layer->collectPending();
    m_cpuRenderer->render(m_layer->scene(), device);
}

void QChartAbstractWidget::renderLayersGL(QPaintDevice* device)
{
    if (!m_glRenderer || !validateBinding()) return;
    pushContextToLayers();

    // ★ F1(t8)：GL 标签覆盖层经透明位图合成到宿主（child-local）。
    // 背景：标签统一经透明 QImage 中间层（renderer 内 translate(-plotArea.topLeft)
    // 使锚点落在局部坐标）再 SourceOver 合成。
    // t14(HiDPI)：QImage 改设备分辨率（plotArea 逻辑 × 宿主 dpr）+ setDevicePixelRatio(dpr)——
    // QPainter 仍画逻辑坐标由 Qt 自动映射到设备像素，文字不再被二次放大（清晰度）；
    // 合成 drawImage 以逻辑尺寸上屏，Qt painter 按 dpr 映射，无二次缩放。DPR=1 时与现状逐位一致。
    qreal labelDpr = 1.0;
    if (const QWidget* wgt = dynamic_cast<const QWidget*>(device))
        labelDpr = wgt->devicePixelRatioF();
    const QSize devSize(qMax(1, qCeil(m_plotArea.width() * labelDpr)),
                        qMax(1, qCeil(m_plotArea.height() * labelDpr)));
    QImage labelDev(devSize, QImage::Format_ARGB32_Premultiplied);
    labelDev.setDevicePixelRatio(labelDpr);
    labelDev.fill(Qt::transparent);

    // 同 CPU 路径：收集只由脏表驱动
    m_layer->collectPending();
    m_glRenderer->render(m_layer->scene(), &labelDev);   // 图元→当前 GL FBO；标签→labelDev
    QPainter overlay(device);
    overlay.setRenderHint(QPainter::Antialiasing, true);
    overlay.setCompositionMode(QPainter::CompositionMode_SourceOver);
    overlay.drawImage(QPoint(0, 0), labelDev);
}

// ===== 事件分发（final）=====

bool QChartAbstractWidget::structureLocked() const
{
    return m_inFrame || (m_layer && m_layer->busy());
}

void QChartAbstractWidget::paintEvent(QPaintEvent*)
{
    runFrame(this, false);
}

void QChartAbstractWidget::runFrame(QPaintDevice* device, bool gl)
{
    if (structureLocked()) return;
    validateBinding();
    QScopedValueRollback<bool> frame(m_inFrame, true);
    if (!m_layer) {
        if (!gl) paintContents();
        return;
    }
    QScopedValueRollback<bool> rendering(m_layer->m_rendering, true);
    if (gl) renderLayersGL(device);
    else paintContents();
}

void QChartAbstractWidget::paintContents()
{
    validateBinding();
    if (m_layoutDirty) {
        relayout();
    }
    onBeforePaint();

    // ---- CPU 后端：不建 GL 子控件，paintEvent 全量 QPainter 出图 ----
    if (m_renderBackend == RenderBackend::QPainter) {
        {
            QPainter bg(this);
            bg.fillRect(rect(), sceneBackgroundColor());
        }
        pushContextToLayers();
        renderLayers(this);
        QPainter ext(this);
        drawExternalContent(ext);
        return;
    }

    // ---- GPU 后端：外层只画 plotArea 外内容；plotArea 内由 GlPlotWidget::paintGL ----
    if (m_glHost && m_glHost->isVisible() && m_glRenderer) {
        {
            QPainter bg(this);
            bg.fillRect(rect(), sceneBackgroundColor());
        }
        pushContextToLayers();
        QPainter ext(this);
        drawExternalContent(ext);
        return;
    }

    // GPU 激活但宿主尚未就绪：退化为 CPU 全量绘制（不建 GL 子控件路径之外的安全兜底）
    {
        QPainter bg(this);
        bg.fillRect(rect(), sceneBackgroundColor());
    }
    pushContextToLayers();
    renderLayers(this);
}

void QChartAbstractWidget::resizeEvent(QResizeEvent*)
{
    m_layoutDirty = true;
    QCHART_DIRTY_MSG(QStringLiteral("widget: resizeEvent 控件 %1x%2 -> m_layoutDirty")
                         .arg(width()).arg(height()));
    // t82：为布局提供**几何初值**——在首个 relayout（发生在首个 paint）之前，宿主不应停留在
    // 默认/空几何（否则"同一调用栈里 grab→relayout→抓 FBO"这类外部时序会看到未落位的宿主）。
    // 这里只做**纯像素计算**喂给布局：不写 m_plotArea、不发 plotAreaChanged、不调 onPlotAreaChanged、
    // 不改 relayout() 的调用时机与内容脏模型（4e 驱动链零触碰；首个 relayout 仍是权威来源，
    // 初值与权威值同源同值 ⇒ 通常不产生额外 apply）。
    if (m_plotAreaLayout && m_plotArea.isEmpty())
        m_plotAreaLayout->setPlotArea(calculatePlotArea().toRect());
    scheduleRepaint();
}

// 4f：事件分发统一先过交互开关——关闭时鼠标事件零效果（不调用钩子）
void QChartAbstractWidget::mousePressEvent(QMouseEvent* e)    { if (!m_interactionEnabled || !validateBinding()) return; onMousePress(e); }
void QChartAbstractWidget::mouseMoveEvent(QMouseEvent* e)     { if (!m_interactionEnabled || !validateBinding()) return; onMouseMove(e); }
void QChartAbstractWidget::mouseReleaseEvent(QMouseEvent* e)  { if (!m_interactionEnabled || !validateBinding()) return; onMouseRelease(e); }
void QChartAbstractWidget::wheelEvent(QWheelEvent* e)         { if (!m_interactionEnabled || !validateBinding()) return; onWheel(e); }

// ===== 外部内容 / 重绘调度 =====

void QChartAbstractWidget::drawExternalContent(QPainter&)
{
    // 基类为空；边框轴 drawAtEdge/标题由子类（QChartWidget）实现
}

void QChartAbstractWidget::scheduleRepaint()
{
    if (m_inFrame) {
        if (!m_repaintQueued) {
            m_repaintQueued = true;
            QMetaObject::invokeMethod(this, [this] {
                m_repaintQueued = false;
                scheduleRepaint();
            }, Qt::QueuedConnection);
        }
        return;
    }
    if (m_renderBackend == RenderBackend::OpenGL && m_glHost && m_glHost->isVisible()) {
        // t74（①修复）：GL 模式下 plotArea **内**由 GL 宿主自绘，而 plotArea **外**的边框轴
        // （drawAtEdge）/标题由**外层 widget** 用 QPainter 画（见 paintEvent 的 GPU 分支）。
        // 旧实现只 update() 宿主、从不调度外层 ⇒ 边框轴刻度/标签从第二帧起冻结（t70 §1：
        // 真实交互期间 外层 Paint=0 / GL 宿主 Paint=1，左侧边框带 1442px、下侧 1714px 的应有
        // 差异从未出现）。此处补一次外层 update()：
        //   · 只在**脏驱动调用点**（视图/内容/尺寸变化）执行 ⇒ 空闲时无人调用 ⇒ 空闲零重绘；
        //   · 无定时器、无每帧无条件重绘；
        //   · 不触碰 drawExternalContent / 边框轴绘制逻辑，外层重绘只画 plotArea 外内容，
        //     GL 宿主位图复用（不重跑 paintGL），故无重复渲染。
        m_glHost->update();
        update();
    } else {
        update();
    }
}

QRectF QChartAbstractWidget::calculatePlotArea() const
{
    QRectF area = QRectF(rect());
    if (area.width() <= 0.0 || area.height() <= 0.0) return QRectF();

    qreal l = m_marginLeft, t = m_marginTop, r = m_marginRight, b = m_marginBottom;
    const QFont f = font();
    // 边框轴 sizeHint 占用外边距（4a：维度无关钩子——二维层用 axisX/axisY，三维层用其自身轴绑定；
    // 算术与迁移前内联逻辑逐字一致）
    if (!axes().isEmpty())
        m_layer->borderAxisSizeHint(f, l, t, r, b);

    // 防止边距吞掉整个画布
    const qreal minSide = 40.0;
    if (l + r > area.width() - minSide) {
        const qreal k = (area.width() - minSide) / (l + r);
        l *= k; r *= k;
    }
    if (t + b > area.height() - minSide) {
        const qreal k = (area.height() - minSide) / (t + b);
        t *= k; b *= k;
    }
    return area.adjusted(l, t, -r, -b);
}


QList<QChartAxis*> QChartAbstractWidget::axes() const
{
    if (!m_layer || !m_layer->hasCompleteAxes()) return {};
    return m_layer->boundAxes();
}

bool QChartAbstractWidget::validateBinding()
{
    if (!m_layer) return false;
    bool owned = m_layer->parent() == this;
    for (auto* axis : m_layer->boundAxes())
        if (axis && axis->parent() != this) owned = false;
    if (!owned) {
        qWarning("Active layer or axis changed parent; detaching");
        unsetLayer();
        return false;
    }
    return m_layer->hasCompleteAxes();
}

void QChartAbstractWidget::detach(bool keepLayer)
{
    ++m_attachmentId;
    for (const auto& connection : std::as_const(m_bindings)) disconnect(connection);
    m_bindings.clear();
    if (m_layer) {
        m_layer->scheduleRepaint = {};
        m_layer->setSceneProjection(nullptr);
        m_layer->setScenePlotArea({});
        if (keepLayer) {
            m_layer->scene().axisSegments.clear();
            m_layer->scene().seriesSegments.clear();
        }
    }
    if (!keepLayer) m_layer.clear();
    m_fitPending = false;
    m_layoutDirty = true;
}

void QChartAbstractWidget::unsetLayer()
{
    if (structureLocked()) return qWarning("Cannot unset layer during rendering");
    if (!m_layer) return;
    endInteraction();
    detach();
    scheduleRepaint();
}

void QChartAbstractWidget::setLayer(QChartAbstractLayer* candidate)
{
    if (structureLocked() || (candidate && candidate->busy()))
        return qWarning("Cannot set layer during rendering");
    validateBinding();
    if (!candidate) return qWarning("setLayer: null layer");
    if (candidate->parent() != this || candidate->dimension() != dimension())
        return qWarning("setLayer: incompatible dimension or parent");
    if (!candidate->hasCompleteAxes())
        return qWarning("setLayer: axes must be non-null and complete");
    for (auto* axis : candidate->boundAxes())
        if (axis->parent() != this) return qWarning("setLayer: axes must be children of this widget");
    if (candidate == m_layer) return;
    auto commit = prepareAttachment(candidate);
    if (!commit) return qWarning("setLayer: incompatible interface or invalid initial view");

    endInteraction();
    detach();
    m_layer = candidate;
    m_fitPending = true;
    candidate->scheduleRepaint = [this] { scheduleRepaint(); };
    candidate->setSceneProjection(projection());
    track(connect(candidate, &QObject::destroyed, this, [this] {
        endInteraction();
        detach();
        scheduleRepaint();
    }));
    candidate->invalidateAll();
    for (auto* axis : axes()) {
        auto layout = [this] { m_layoutDirty = true; scheduleRepaint(); };
        track(connect(axis, &QChartAxis::alignmentChanged, this, layout));
        track(connect(axis, &QChartAxis::visibleChanged, this, layout));
        track(connect(axis, &QObject::destroyed, this, [this, title = axis->title()] {
            qWarning() << "QChartWidget: axis" << title << "destroyed while still registered/attached";
            endInteraction();
            detach(true);
            scheduleRepaint();
        }));
    }
    commit();
    scheduleRepaint();
}
