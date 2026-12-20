// QChartCamera.cpp —— 2D 相机实现
#include "QChartCamera.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QtMath>

Q_LOGGING_CATEGORY(logCamera, "chart.camera")

// ===== 构造 =====
QChartCamera::QChartCamera(QObject* parent) : QChartAbstractCamera(parent) {
    m_config.current.viewRect = QRectF(0, 0, 10, 10);
}

// ===== 视窗状态 =====
void QChartCamera::setViewRect(const QRectF& r) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetViewRect(editable(), notify, r);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computeSetViewRect(CameraConfiguration& state, bool& notify, const QRectF& r) {
    if (state.viewRect.value() == r) return;
    state.viewRect.value() = r;
    notify = true;
}

// ===== center / zoom =====
void QChartCamera::setCenter(const QPointF& c) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetCenter(editable(), notify, c);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computeSetCenter(CameraConfiguration& state, bool& notify, const QPointF& c) {
    if (state.viewRect.value().center() == c) return;
    state.viewRect.value().moveCenter(c);
    notify = true;
}

void QChartCamera::setZoom(qreal z) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetZoom(editable(), notify, z);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computeSetZoom(CameraConfiguration& state, bool& notify, qreal z) {
    if (z <= 0.0) {
        qWarning() << "QChartCamera::setZoom: zoom must be > 0, ignoring" << z;
        return;
    }
    if (qFuzzyCompare(state.viewRect.value().width(), z)) return;
    qreal factor = z / state.viewRect.value().width();
    computeZoomViewCartesian(state, notify, state.viewRect.value().center().x(), state.viewRect.value().center().y(), factor, factor);
}

// ===== 交互操作 =====
void QChartCamera::panViewCartesian(qreal dx, qreal dy) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computePanViewCartesian(editable(), notify, dx, dy);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computePanViewCartesian(CameraConfiguration& state, bool& notify, qreal dx, qreal dy) {
    state.viewRect.value().translate(dx, dy);
    notify = true;
}

void QChartCamera::zoomViewCartesian(qreal cx, qreal cy, qreal factorX, qreal factorY) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeZoomViewCartesian(editable(), notify, cx, cy, factorX, factorY);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computeZoomViewCartesian(CameraConfiguration& state, bool& notify, qreal cx, qreal cy, qreal factorX, qreal factorY) {
    if (factorX <= 0.0 || factorY <= 0.0) return;
    qreal newW = state.viewRect.value().width()  * factorX;
    qreal newH = state.viewRect.value().height() * factorY;
    qreal newLeft = cx - (cx - state.viewRect.value().left()) * factorX;
    qreal newTop  = cy - (cy - state.viewRect.value().top())  * factorY;
    state.viewRect.value() = QRectF(newLeft, newTop, newW, newH);
    notify = true;
}

// ===== 像素级交互（像素 → 数据的换算在相机内完成） =====
void QChartCamera::panByPixels(const QPointF& pixelDelta, const QRectF& plotArea) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computePanByPixels(editable(), notify, pixelDelta, plotArea);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computePanByPixels(CameraConfiguration& state, bool& notify, const QPointF& pixelDelta, const QRectF& plotArea) {
    if (plotArea.width() <= 0.0 || plotArea.height() <= 0.0) return;
    if (state.viewRect.value().width() <= 0.0 || state.viewRect.value().height() <= 0.0) return;
    // 像素位移 → 数据位移：比例 = viewRect 尺寸 / plotArea 尺寸；X 取反（抓住内容拖动），Y 取正
    const qreal dx = -pixelDelta.x() * state.viewRect.value().width()  / plotArea.width();
    const qreal dy = +pixelDelta.y() * state.viewRect.value().height() / plotArea.height();
    computePanViewCartesian(state, notify, dx, dy);
}

void QChartCamera::zoomAtPixel(const QPointF& pixel, qreal factor, const QRectF& plotArea) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeZoomAtPixel(editable(), notify, pixel, factor, plotArea);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera::computeZoomAtPixel(CameraConfiguration& state, bool& notify, const QPointF& pixel, qreal factor, const QRectF& plotArea) {
    if (factor <= 0.0 || plotArea.width() <= 0.0 || plotArea.height() <= 0.0) return;
    const Ray ray = computeUnproject(state, pixel, plotArea);   // 光标处数据坐标（缩放中心）
    if (!qIsFinite(ray.origin.x()) || !qIsFinite(ray.origin.y())) return;
    computeZoomViewCartesian(state, notify, ray.origin.x(), ray.origin.y(), factor, factor);
}

// ===== fit 几何（内部使用 state.strategy） =====
bool QChartCamera::fitToPlotArea(const QRectF& plotArea) {
    if (m_admit && !m_admit()) return false;
    bool notify = false;
    const bool result = computeFitToPlotArea(editable(), notify, plotArea);
    if (notify && !m_admit) emit viewChanged();
    return result;
}

bool QChartCamera::computeFitToPlotArea(CameraConfiguration& state, bool& notify, const QRectF& plotArea) {
    if (state.fitMode == ViewRectFitMode::Stretch) return false;
    if (plotArea.width() <= 0.0 || plotArea.height() <= 0.0) return false;

    qreal viewW = state.viewRect.value().width();
    qreal viewH = state.viewRect.value().height();
    qreal plotW = plotArea.width();
    qreal plotH = plotArea.height();

    QPointF oldCenter = state.viewRect.value().center();
    qreal oldLeft = state.viewRect.value().left();
    qreal oldTop = state.viewRect.value().top();
    qreal oldRight = state.viewRect.value().right();
    qreal oldBottom = state.viewRect.value().bottom();

    qreal viewAspect = viewW / viewH;
    qreal plotAspect = plotW / plotH;
    bool sameAspect = qFuzzyCompare(viewAspect, plotAspect);

    qreal newW = viewW;
    qreal newH = viewH;

    if (!sameAspect) {
        if (viewAspect > plotAspect) { // view 更宽
            if (state.fitMode == ViewRectFitMode::Expand)
                newH = newW / plotAspect;
            else
                newW = newH * plotAspect;
        } else { // view 更高
            if (state.fitMode == ViewRectFitMode::Expand)
                newW = newH * plotAspect;
            else
                newH = newW / plotAspect;
        }
    }

    // 额外缩放
    if (state.fitMode == ViewRectFitMode::Preserve) {
        qreal oldArea = viewW * viewH;
        qreal newArea = newW * newH;
        if (newArea > 0.0) {
            qreal areaScale = qSqrt(oldArea / newArea);
            newW *= areaScale;
            newH *= areaScale;
        }
    } else if (state.scale > 0.0 && !qFuzzyCompare(state.scale, 1.0)) {
        newW *= state.scale;
        newH *= state.scale;
    }

    qCDebug(logCamera) << "fitViewRectToPlotArea: viewRect" << state.viewRect.value()
                       << "plotArea" << plotArea
                       << "newW" << newW << "newH" << newH
                       << "fitMode" << static_cast<int>(state.fitMode)
                       << "strategy" << static_cast<int>(state.strategy)
                       << "scale" << state.scale;

    if (qFuzzyCompare(newW, state.viewRect.value().width()) && qFuzzyCompare(newH, state.viewRect.value().height()))
        return false;

    // 根据 state.strategy 锚点定位
    qreal left, top;
    switch (state.strategy) {
    case FitStrategy::KeepCenter:
        left = oldCenter.x() - newW / 2.0;
        top  = oldCenter.y() - newH / 2.0;
        break;
    case FitStrategy::KeepTopLeft:
        left = oldLeft;
        top  = oldTop;
        break;
    case FitStrategy::KeepTopRight:
        left = oldRight - newW;
        top  = oldTop;
        break;
    case FitStrategy::KeepBottomLeft:
        left = oldLeft;
        top  = oldBottom - newH;
        break;
    case FitStrategy::KeepBottomRight:
        left = oldRight - newW;
        top  = oldBottom - newH;
        break;
    case FitStrategy::KeepLeft:
        left = oldLeft;
        top  = oldCenter.y() - newH / 2.0;
        break;
    case FitStrategy::KeepRight:
        left = oldRight - newW;
        top  = oldCenter.y() - newH / 2.0;
        break;
    case FitStrategy::KeepTop:
        left = oldCenter.x() - newW / 2.0;
        top  = oldTop;
        break;
    case FitStrategy::KeepBottom:
        left = oldCenter.x() - newW / 2.0;
        top  = oldBottom - newH;
        break;
    default:
        left = oldCenter.x() - newW / 2.0;
        top  = oldCenter.y() - newH / 2.0;
        break;
    }

    state.viewRect.value() = QRectF(left, top, newW, newH);
    notify = true;
    return true;
}

// ============================================================
// 实现统一矩阵接口（CPU/GPU 双路）
// ============================================================

QMatrix4x4 QChartCamera::viewMatrix() const {
    return computeViewMatrix(m_config.current);
}

QMatrix4x4 QChartCamera::computeViewMatrix(const CameraConfiguration& state) {
    QMatrix4x4 mat;
    // 4h-b：QMatrix4x4::translate/scale 均为**后乘**，故调用顺序与“作用到顶点的顺序”相反：
    //   mat.scale(...)    → mat = I·S
    //   mat.translate(...) → mat = S·T   ⇒ 顶点先平移（把 viewRect 中心移到原点），再缩放（映射到 NDC ±1）
    // 旧写法“先 translate 后 scale”得到 M = T·S：作用顺序变成“先缩放、后平移”，平移量未被缩放 →
    // 视图中心非原点时几何被推出裁剪域（GL 整幅出画；CPU computeProject(state) 是独立线性映射，故表现为 CPU/GL 不一致）。
    // 语义固定为 M = S·T：任意 viewRect 四角映射到 NDC ±1；中心为原点时 T 为零平移，与旧写法逐位一致。
    // t72：Y 缩放**不得**再取负号。GL 视口的 NDC +Y 指向屏幕上方（窗口坐标 Y 向上），而本类 CPU 侧
    // computeProject(state) 的 py = plotArea.bottom() − ny·plotArea.height() 表示“viewRect.top（数值小端）在屏幕下方”。
    // 若此处写 −2/h，viewRect.top 会被映射到 NDC +1（屏幕上方）⇒ GL 画面相对 CPU 呈**垂直镜像**
    // （t71 诊断：整窗抓图行簇逐条镜像、范围上移时 GL 行号递减）。改用 +2/h 后：
    //   viewRect.top → NDC −1 → 屏幕下方；viewRect.bottom → NDC +1 → 屏幕上方，与 computeProject(state) 逐位同向。
    // 判据（已入测试）：同一点经 viewMatrix→NDC→像素 与 computeProject(state) 的像素差 < 1e-6，四角 NDC 符号显式断言。
    mat.scale(2.0f / state.viewRect.value().width(), 2.0f / state.viewRect.value().height(), 1.0f);    // 缩放到 [-1,1]（Y 同向：NDC +1 = 数值大端 = 屏幕上方）
    mat.translate(-state.viewRect.value().center().x(), -state.viewRect.value().center().y(), 0.0f);  // 平移使 viewRect 中心位于原点
    return mat;
}

QMatrix4x4 QChartCamera::projectionMatrix(qreal aspect) const {
    return computeProjectionMatrix(m_config.current, aspect);
}

QMatrix4x4 QChartCamera::computeProjectionMatrix(const CameraConfiguration& state, qreal aspect) {
    // 2D 相机视图矩阵已输出标准 NDC，投影矩阵为单位矩阵
    return QMatrix4x4();
}

QChartProjectedPoint QChartCamera::project(const QVector3D& cart, const QRectF& plotArea) const {
    return computeProject(m_config.current, cart, plotArea);
}

QChartProjectedPoint QChartCamera::computeProject(const CameraConfiguration& state, const QVector3D& cart, const QRectF& plotArea) {
    QChartProjectedPoint result;
    result.cart = cart;

    // 线性映射（与 cartesianToPixel 逻辑一致）
    qreal nx = (cart.x() - state.viewRect.value().left()) / state.viewRect.value().width();
    qreal ny = (cart.y() - state.viewRect.value().top())  / state.viewRect.value().height();
    qreal px = plotArea.left() + nx * plotArea.width();
    qreal py = plotArea.bottom() - ny * plotArea.height();

    result.screen = QPointF(px, py);
    result.depth = 0.0; // 纯 2D 深度为 0
    return result;
}

Ray QChartCamera::unproject(const QPointF& pixel, const QRectF& plotArea) const {
    return computeUnproject(m_config.current, pixel, plotArea);
}

Ray QChartCamera::computeUnproject(const CameraConfiguration& state, const QPointF& pixel, const QRectF& plotArea) {
    // 2D 反投影：像素 → 世界坐标（z=0）
    qreal nx = (pixel.x() - plotArea.left()) / plotArea.width();
    qreal ny = (plotArea.bottom() - pixel.y()) / plotArea.height(); // Y 翻转
    qreal wx = state.viewRect.value().left() + nx * state.viewRect.value().width();
    qreal wy = state.viewRect.value().top()  + ny * state.viewRect.value().height();

    Ray ray;
    ray.origin = QVector3D(wx, wy, 0.0f);
    ray.direction = QVector3D(0.0f, 0.0f, 1.0f); // 垂直于屏幕平面
    return ray;
}
