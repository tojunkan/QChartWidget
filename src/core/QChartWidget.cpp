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
    : QChartAbstractWidget(parent)
{
    // 容器唯一投影默认 Cartesian（恒等 Numeric↔View）；可经 setProjection 替换
    m_projection = std::make_unique<QCartesianProjection>();
}

QChartWidget::~QChartWidget()
{
    // 析构期静默：先断开轴到本 widget 的所有连接，避免轴作为 QObject 子对象在
    // ~QObject 里被删时回调到已析构的派生部分。
    m_tearingDown = true;
    for (QChartAxis* a : m_axes)
        disconnect(a, nullptr, this, nullptr);
    m_axes.clear();
}

// ===== 图层管理 =====

void QChartWidget::addLayer(QChartAbstractLayer* layer)
{
    if (!layer || m_layer.data() == layer) return;

    // 便捷轴绑定只对二维层生效（三维层无 axisX/axisY 语义）
    QChartLayer* l2 = dynamic_cast<QChartLayer*>(layer);
    if (l2) {
        QChartAxis* ax = l2->axisX();
        QChartAxis* ay = l2->axisY();
        if (!ax || !ay) {
            qWarning() << "QChartWidget::addLayer: layer axes must be non-null; layer rejected";
            return;
        }
        // attached 轴必须是本 widget 的子对象：所有权单一、直删不 double free
        if (ax->parent() != this || ay->parent() != this) {
            qWarning() << "QChartWidget::addLayer: layer axes must be children of this widget; layer rejected";
            return;
        }
        if (m_axes.isEmpty()) {
            // 未预登记：以 layer 的两根轴为唯一轴集合
            registerAxis(ax);
            registerAxis(ay);
        } else if (m_axes.size() != 2 || !m_axes.contains(ax) || !m_axes.contains(ay)) {
            // 已登记集合与 layer 不一致：拒绝（B 契约：单一轴集合，不自动合并）
            qWarning() << "QChartWidget::addLayer: registered axes do not match the layer axes; layer rejected";
            return;
        }
    }

    QChartAbstractWidget::addLayer(layer);
    if (!l2) return;

    connect(l2, &QChartLayer::viewChanged, this, &QChartWidget::updateAxes, Qt::UniqueConnection);
    // 数值侧同步一次（轴范围 → 相机窗口）
    if (m_projection) {
        const QRectF db = dataBounds();
        if (!db.isEmpty()) l2->setViewRect(m_projection->computeViewRect(db));
    }
    scheduleRepaint();
}

QChartLayer* QChartWidget::layer2D() const
{
    return dynamic_cast<QChartLayer*>(m_layer.data());
}

// ===== 轴管理 =====

void QChartWidget::registerAxis(QChartAxis* a)
{
    if (!a || m_axes.contains(a)) return;
    m_axes.append(a);
    const QString title = a->title();   // destroyed 期间派生部分已析构，标题必须提前捕获

    // 4e：轴范围变化 = 数值侧驱动（首帧后同样生效——取代 4c 的一次性闩锁语义）
    connect(a, &QChartAxis::rangeChanged, this, &QChartWidget::onAxisRangeChanged, Qt::UniqueConnection);
    // 4g-fix（t58 F1）：轴样式类变化 → 同样必须重收集（网格脊/刻度/标签由轴刻度与样式生成）。
    auto markContentDirty = [this]() {
        if (QChartLayer* l = layer2D()) l->invalidateAxis();
        scheduleRepaint();
    };
    connect(a, &QChartAxis::tickCountChanged, this, [markContentDirty]() { markContentDirty(); });
    connect(a, &QChartAxis::subTickCountChanged, this, [markContentDirty]() { markContentDirty(); });
    connect(a, &QChartAxis::styleChanged, this, [markContentDirty]() { markContentDirty(); });
    connect(a, &QChartAxis::visibleChanged, this, [markContentDirty]() { markContentDirty(); });
    // 轴占哪条边（对齐）与是否占位（可见性）变化 → 外边距变了 → 必须重算布局。
    connect(a, &QChartAxis::alignmentChanged, this, [this]() {
        m_layoutDirty = true;
        scheduleRepaint();
    });
    connect(a, &QChartAxis::visibleChanged, this, [this]() { m_layoutDirty = true; });
    // 误删兜底：QPointer 负责"能不能用"，这里负责撤派生状态（registry/布局/重绘）并告警。
    connect(a, &QObject::destroyed, this, [this, a, title]() {
        m_axes.removeAll(a);
        m_layoutDirty = true;
        if (m_tearingDown) return;
        qWarning() << "QChartWidget: axis" << title
                   << "destroyed while still registered/attached; rebuild the layer or keep it alive until teardown";
        scheduleRepaint();
    });
}

void QChartWidget::addAxis(QChartAxis* a)
{
    if (!a) return;
    // attached 轴必须由本 widget 拥有（heap + parent=this）；栈轴/外部 parent 的轴拒绝。
    if (a->parent() != this) {
        qWarning() << "QChartWidget::addAxis: axis must be created with this widget as parent";
        return;
    }
    if (QChartLayer* l = layer2D()) {
        // attach 之后只接受 layer 已绑定的轴（单一轴集合；外来轴拒绝）
        if (a != l->axisX() && a != l->axisY()) {
            qWarning() << "QChartWidget::addAxis: axis is not bound to the current layer";
            return;
        }
    }
    if (m_axes.contains(a)) return;
    registerAxis(a);
    if (QChartLayer* l = layer2D()) {
        // 层已存在时顺带同步一次窗口（轴范围 → 相机）
        if (m_projection) {
            const QRectF db = dataBounds();
            if (!db.isEmpty()) l->setViewRect(m_projection->computeViewRect(db));
        }
        scheduleRepaint();
    }
}

void QChartWidget::removeAxis(QChartAxis* a)
{
    if (!a) return;
    // ★ 轴在 layer 构造时绑定、**运行期不可更换**：
    //   换轴会同时改变 Data→Numeric 映射、range 的权威、相机窗口与外边距，
    //   而且既有系列数据未必还能被新轴映射（典型：分类轴 "苹果" → 数值轴 → 全 NaN → 空图）。
    //   要换轴请重建 layer（轴随构造传入）。
    if (QChartLayer* l = layer2D()) {
        if (l->axisX() == a || l->axisY() == a) {
            qWarning() << "QChartWidget::removeAxis: 该轴已绑定到图层，运行期不可移除（请重建图层）";
            return;
        }
    }
    if (!m_axes.contains(a)) return;
    disconnect(a, nullptr, this, nullptr);   // 解除信号 + destroyed 监听（轴非持有，防悬挂连接）
    m_axes.removeAll(a);
    m_layoutDirty = true;
    scheduleRepaint();
}

bool QChartWidget::isAxisAttached(QChartAxis* a) const
{
    QChartLayer* l = layer2D();
    return l && (l->axisX() == a || l->axisY() == a);
}

// ===== Projection =====

void QChartWidget::setProjection(std::unique_ptr<QChartProjection> proj)
{
    if (!proj) return;

    // ★ "切换" = 原来已经有一个投影、现在换成另一个。构造期第一次设置不算切换。
    //   判据用"旧投影是否存在"，不用相机状态（相机构造即有默认值，判不出来）。
    const bool isSwitch = (m_projection != nullptr && m_projection.get() != proj.get());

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
    if (!m_projection) return;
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

QRectF QChartWidget::calculatePlotArea() const
{
    QRectF area = QRectF(rect());
    if (area.width() <= 0.0 || area.height() <= 0.0) return QRectF();

    qreal l = m_marginLeft, t = m_marginTop, r = m_marginRight, b = m_marginBottom;
    const QFont f = font();
    // 边框轴 sizeHint 占用外边距（4a：维度无关钩子——二维层用 axisX/axisY，三维层用其自身轴绑定；
    // 算术与迁移前内联逻辑逐字一致）
    if (m_layer)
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
    if (!m_layer || m_plotArea.width() <= 0.0) return;

    DrawContext ctx;
    ctx.plotArea = m_plotArea;
    ctx.dataBounds = dataBounds();   // 4b：按需从层/轴组装（等价于迁移前的缓存值）
    ctx.viewRect = viewRect();
    ctx.projection = m_projection.get();

    painter.save();
    if (QChartLayer* layer = layer2D()) {   // 边框轴 drawAtEdge 属二维专属路径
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
