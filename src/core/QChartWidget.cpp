// QChartWidget.cpp —— 2D 图表控件实现（S0+批次 A：纯容器）
#include "QChartWidget.h"
#include "QChartCamera.h"
#include "QCartesianProjection.h"
#include <QPainter>
#include <QLoggingCategory>
#include <QMouseEvent>     // 4f：交互接线
#include <QWheelEvent>
#include <QtMath>
#include <cmath>

Q_LOGGING_CATEGORY(logWidget, "chart.widget")

// ===== 构造 / 析构 =====

QChartWidget::QChartWidget(QWidget* parent)
    : QChartAbstractWidget(ChartDimension::D2, parent)
{
    // 容器唯一投影默认 Cartesian（恒等 Numeric↔View）；可经 setProjection 替换
    m_projection = std::make_unique<QCartesianProjection>();
}

QChartWidget::~QChartWidget() { unsetLayer(); }

QChartAbstractWidget::Attachment QChartWidget::prepareAttachment(QChartAbstractLayer* candidate)
{
    auto* target = dynamic_cast<QChartLayer*>(candidate);
    if (!target || !m_projection) return {};
    const auto view = m_projection->computeViewRect(target->numericBoundsFromAxes());
    if (!view.isValid() || !qIsFinite(view.left()) || !qIsFinite(view.top())
        || !qIsFinite(view.right()) || !qIsFinite(view.bottom())) return {};
    return [this, target, view] {
        track(connect(target, &QChartLayer::viewChanged, this, forAttachment([this](const QRectF& view) { updateAxes(view); })));
        for (auto* axis : axes())
            track(connect(axis, &QChartAxis::rangeChanged, this, forAttachment([this](qreal lo, qreal hi) { onAxisRangeChanged(lo, hi); })));
        target->setViewRect(view);
    };
}

QChartLayer* QChartWidget::layer2D() const
{
    return dynamic_cast<QChartLayer*>(m_layer.data());
}
void QChartWidget::setProjection(std::unique_ptr<QChartProjection> proj)
{
    if (structureLocked() || !proj) return;

    // ★ "切换" = 原来已经有一个投影、现在换成另一个。构造期第一次设置不算切换。
    //   判据用"旧投影是否存在"，不用相机状态（相机构造即有默认值，判不出来）。
    const bool isSwitch = (m_projection != nullptr && m_projection.get() != proj.get());

    if (layer()) layer()->setSceneProjection(proj.get());
    m_projection = std::move(proj);
    emit projectionChanged(m_projection.get());
    m_layoutDirty = true;

    QChartLayer* l = layer2D();
    if (l) {
        // 契约 S11：投影变化 = 映射改了 ⇒ 所有段的 cart 全部失效
        //（段内容没变、不需要重建，只是算出来的 Cartesian 全过时了）
        QChartScene& sc = l->scene();
        for (QChartSegment& s : sc.axisSegments) s.cartValid = false;
        for (QChartSegment& s : sc.seriesSegments) s.cartValid = false;

        if (isSwitch) {
            // ★★ 切换投影：**保相机、不保数据**。
            //   Numeric 的语义随投影变（(θ,r) vs (x,y)），所以旧 Numeric 不能拿去喂新投影；
            //   两个投影之间唯一能连起来的公共量是 **Cartesian 视图** ——
            //   相机一个字节不动，用新投影从同一个视图反算 Numeric 写回轴。
            //   （反向做法 computeViewRect(dataBounds) 会把旧语义的数字当新语义用，
            //     实测把 −6..6 污染成 −8..4.5 且切回来也不还原。）
            const QRectF vr = l->camera() ? l->camera()->viewRect() : QRectF();
            if (vr.width() > 0.0 && vr.height() > 0.0)
                updateAxes(vr);
        } else {
            // 初始化（原来没有投影）：保持既有行为 —— 数据 → 相机
            const QRectF db = dataBounds();
            if (!db.isEmpty()) l->setViewRect(m_projection->computeViewRect(db));
        }
    }
    scheduleRepaint();
}

// ===== viewRect/dataBounds 驱动链（4b：轴是范围的唯一持有者，dataBounds 按需临时组装）=====

QRectF QChartWidget::dataBounds() const
{
    // 按需从二维层的轴范围组装（正常 QRectF：left/right=dim0、top/bottom=dim1；无层/无轴→空）
    QChartLayer* l = layer2D();
    if (l && l->axisX() && l->axisY())
        return l->numericBoundsFromAxes();
    return QRectF();
}

QRectF QChartWidget::viewRect() const
{
    QChartLayer* l = layer2D();
    if (l && l->camera() && l->camera()->viewRect().width() > 0.0)
        return l->camera()->viewRect();
    return QRectF();
}

void QChartWidget::setViewRect(const QRectF& r)
{
    if (r.width() <= 0.0 || r.height() <= 0.0) return;
    if (QChartLayer* l = layer2D())
        l->camera()->setViewRect(r);   // 相机变化 → layer 转发 viewChanged → updateAxes
    scheduleRepaint();
}

// ===== 驱动链（轴 ↔ 相机）=====

void QChartWidget::onAxisRangeChanged(qreal min, qreal max)
{
    Q_UNUSED(min); Q_UNUSED(max);
    if (m_cameraTriggered) return;   // 本类写轴引起的 rangeChanged，忽略（防回环）
    QChartLayer* l = layer2D();
    if (!l || !m_projection) return;
    const QRectF db = dataBounds();
    if (db.isEmpty()) return;        // 轴未绑/范围退化：不 fit
    l->setViewRect(m_projection->computeViewRect(db));
    scheduleRepaint();
}

void QChartWidget::updateAxes(const QRectF& viewRect)
{
    if (!m_projection || axes().isEmpty()) return;
    m_cameraTriggered = true;
    const QRectF db = m_projection->computeDataBounds(viewRect);
    if (QChartLayer* l = layer2D()) {
        if (l->axisX()) l->axisX()->setRange(db.left(), db.right());
        if (l->axisY()) l->axisY()->setRange(db.top(), db.top() + db.height());
    }
    m_cameraTriggered = false;
    scheduleRepaint();
}

void QChartWidget::panViewCartesian(qreal dx, qreal dy)
{
    if (QChartLayer* l = layer2D())
        l->camera()->panViewCartesian(dx, dy);   // 相机变化 → viewChanged → updateAxes
    scheduleRepaint();
}

void QChartWidget::zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY)
{
    if (QChartLayer* l = layer2D())
        l->camera()->zoomViewCartesian(cx, cy, factorX, factorY);
    scheduleRepaint();
}

// ===== 4f：鼠标交互接线（像素级操作由相机完成，widget 只传像素）=====

// 滚轮 → 缩放因子：120/格 → 1.15 倍；上滚（正值）放大（视图窗口收缩 → factor < 1）
qreal QChartWidget::wheelZoomFactor(int angleDeltaY)
{
    if (angleDeltaY == 0) return 1.0;
    return qPow(1.15, -qreal(angleDeltaY) / 120.0);
}

void QChartWidget::onMousePress(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    m_panning = true;
    m_lastPixel = e->position();
}

void QChartWidget::onMouseMove(QMouseEvent* e)
{
    if (!m_panning) return;
    const QPointF pos = e->position();
    const QPointF delta = pos - m_lastPixel;
    m_lastPixel = pos;
    if (delta.isNull()) return;
    if (QChartLayer* l = layer2D())
        l->camera()->panByPixels(delta, m_plotArea);   // 像素 → 数据的换算在相机内
}

void QChartWidget::onMouseRelease(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) m_panning = false;
}

void QChartWidget::onWheel(QWheelEvent* e)
{
    const qreal f = wheelZoomFactor(e->angleDelta().y());
    if (qFuzzyCompare(f, 1.0)) return;
    if (QChartLayer* l = layer2D())
        l->camera()->zoomAtPixel(e->position(), f, m_plotArea);   // 像素 → 数据的换算在相机内
}

// ===== 坐标转换（转发层相机）=====

QPointF QChartWidget::cartesianToPixel(qreal cx, qreal cy) const
{
    if (QChartLayer* l = layer2D()) {
        if (l->camera()) {
            const QChartProjectedPoint pp =
                l->camera()->project(QVector3D(cx, cy, 0.0f), m_plotArea);
            return pp.screen;
        }
    }
    return QPointF(qQNaN(), qQNaN());
}

QPointF QChartWidget::pixelToCartesian(const QPointF& pixel) const
{
    if (QChartLayer* l = layer2D()) {
        if (l->camera()) {
            const Ray ray = l->camera()->unproject(pixel, m_plotArea);
            return QPointF(ray.origin.x(), ray.origin.y());
        }
    }
    return QPointF(qQNaN(), qQNaN());
}

// ===== 布局 =====

void QChartWidget::layoutAxes()
{
    relayout();   // calculatePlotArea → 广播 plotAreaChanged + 摆放 GL 子控件
}

// ===== 渲染前（指纹机制已删除）=====

void QChartWidget::onBeforePaint()
{
    // 视图/内容指纹已全部删除：cull 每帧全量跑、cart 由段的 cartValid 判，
    // 收集只由脏表驱动（轴走 invalidateAxis、系列走 invalidateSeries）。
}

// ===== 像素侧驱动（2D）：plotArea 变化 → layer 相机按 fit 模式适配宽比 =====

void QChartWidget::onPlotAreaChanged(const QRectF& newPlotArea)
{
    if (QChartLayer* l = layer2D())
        l->fitToPlotArea(newPlotArea);   // 相机变化 → 转发 viewChanged → updateAxes
}

// ===== 外部内容：边框轴 drawAtEdge（plotArea 外，CPU/GL 共用）=====

void QChartWidget::drawExternalContent(QPainter& painter)
{
    QChartLayer* layer = layer2D();
    if (!layer || !layer->axesValid() || m_plotArea.width() <= 0.0) return;

    DrawContext ctx;
    ctx.plotArea = m_plotArea;
    ctx.dataBounds = dataBounds();   // 4b：按需从层/轴组装（等价于迁移前的缓存值）
    ctx.viewRect = viewRect();
    ctx.projection = m_projection.get();

    painter.save();
    {
        const QChartAxis* axes[2] = { layer->axisX(), layer->axisY() };
        for (const QChartAxis* a : axes) {
            if (!a) continue;
            const Qt::Alignment al = a->alignment();
            if (al != Qt::AlignBottom && al != Qt::AlignTop
                && al != Qt::AlignLeft && al != Qt::AlignRight)
                continue;   // 数据主脊（HCenter/VCenter）不进外部边框
            painter.save();
            a->drawAtEdge(&painter, ctx, true, true, true);
            painter.restore();
        }
    }
    painter.restore();
}
