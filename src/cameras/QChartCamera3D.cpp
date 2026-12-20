// QChartCamera3D.cpp
#include "QChartCamera3D.h"
#include <QDebug>
#include <QtMath>
#include <QVariantAnimation>

QChartCamera3D::QChartCamera3D(QObject* parent)
    : QChartAbstractCamera(parent)
{
    // 注册 QVector3D 插值器（动画需要）
    static const bool registered = []() {
        qRegisterAnimationInterpolator<QVector3D>([](const QVector3D& from,
                                                     const QVector3D& to,
                                                     qreal progress) {
            return QVariant::fromValue(from + (to - from) * progress);
        });
        return true;
    }();
    Q_UNUSED(registered);

    // 根据初始 viewCube 和 fov 计算合理的 distance，并初始化 near/far
    auto& state = m_config.current;
    state.viewCube = QCube({0,0,0}, {10,10,10});
    state.yaw = 45;
    state.pitch = 30;
    state.fov = 45;
    state.autoFit = true;
    computeUpdateCachedRadius(state);
    state.distance = state.radius / qSin(qDegreesToRadians(state.fov) * 0.5);
    resetNearFar();
}

// ---- viewCube 操作 ----
void QChartCamera3D::setViewCube(const QCube& box) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetViewCube(editable(), notify, box);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetViewCube(CameraConfiguration& state, bool& notify, const QCube& box) {
    if (state.viewCube.value().min == box.min && state.viewCube.value().max == box.max)
        return;
    state.viewCube.value() = box;
    computeUpdateCachedRadius(state);
    notify = true;
}

void QChartCamera3D::setViewCubeCenter(const QVector3D& c) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetViewCubeCenter(editable(), notify, c);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetViewCubeCenter(CameraConfiguration& state, bool& notify, const QVector3D& c) {
    const QVector3D delta = c - ((state.viewCube->min + state.viewCube->max) * 0.5f);
    if (delta.lengthSquared() < 1e-12f)
        return;
    state.viewCube.value().min += delta;
    state.viewCube.value().max += delta;
    notify = true;
}

void QChartCamera3D::setViewCubeSize(const QVector3D& s) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetViewCubeSize(editable(), notify, s);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetViewCubeSize(CameraConfiguration& state, bool& notify, const QVector3D& s) {
    if (s.x() < 0.0f || s.y() < 0.0f || s.z() < 0.0f) {
        qWarning() << "QChartCamera3D::setViewCubeSize: size must be >= 0";
        return;
    }
    const QVector3D center = ((state.viewCube->min + state.viewCube->max) * 0.5f);
    const QVector3D half = s * 0.5f;
    const QCube box{ center - half, center + half };
    if (box.min == state.viewCube.value().min && box.max == state.viewCube.value().max)
        return;
    state.viewCube.value() = box;
    computeUpdateCachedRadius(state);
    notify = true;
}

// ---- 姿态 ----
void QChartCamera3D::setYaw(qreal deg) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetYaw(editable(), notify, deg);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetYaw(CameraConfiguration& state, bool& notify, qreal deg) {
    if (qFuzzyCompare(state.yaw, deg))
        return;
    state.yaw = deg;
    notify = true;
}

void QChartCamera3D::setPitch(qreal deg) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetPitch(editable(), notify, deg);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetPitch(CameraConfiguration& state, bool& notify, qreal deg) {
    // 4d：直接超范围调用也钳制到 ±89°（与 orbit 的增量钳制同一语义，避免万向节退化）
    const qreal clamped = qBound<qreal>(-89.0, deg, 89.0);
    if (qFuzzyCompare(state.pitch, clamped))
        return;
    state.pitch = clamped;
    notify = true;
}

void QChartCamera3D::setRoll(qreal deg) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetRoll(editable(), notify, deg);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetRoll(CameraConfiguration& state, bool& notify, qreal deg) {
    if (qFuzzyCompare(state.roll, deg))
        return;
    state.roll = deg;
    notify = true;
}

// ---- 镜头参数 ----
void QChartCamera3D::setFov(qreal deg) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetFov(editable(), notify, deg);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetFov(CameraConfiguration& state, bool& notify, qreal deg) {
    if (deg <= 1.0 || deg > 179.0) {
        qWarning() << "QChartCamera3D::setFov: fov must be in (1, 179]";
        return;
    }
    if (qFuzzyCompare(state.fov, deg))
        return;
    state.fov = deg;
    notify = true;
}

void QChartCamera3D::setDistance(qreal d) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetDistance(editable(), notify, d);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetDistance(CameraConfiguration& state, bool& notify, qreal d) {
    if (d <= 0.0) {
        qWarning() << "QChartCamera3D::setDistance: distance must be > 0";
        return;
    }
    if (qFuzzyCompare(state.distance, d))
        return;
    state.distance = d;
    notify = true;
}

// ---- 近/远裁面（用户可覆盖） ----
void QChartCamera3D::setNearPlane(qreal val) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetNearPlane(editable(), notify, val);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetNearPlane(CameraConfiguration& state, bool& notify, qreal val) {
    if (val <= 0.0 || val >= state.farPlane) {
        qWarning() << "QChartCamera3D::setNearPlane: invalid value (must be > 0 and < far)";
        return;
    }
    state.nearPlane = val;
    state.overridePlanes = true;
    notify = true;
}

void QChartCamera3D::setFarPlane(qreal val) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetFarPlane(editable(), notify, val);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetFarPlane(CameraConfiguration& state, bool& notify, qreal val) {
    if (val <= state.nearPlane) {
        qWarning() << "QChartCamera3D::setFarPlane: invalid value (must be > near)";
        return;
    }
    state.farPlane = val;
    state.overridePlanes = true;
    notify = true;
}

// 4d：内切 near/far 的唯一实现（near = max(0.01, distance − r)、far = distance + r）。
// 只写值、不发射信号、不动 override 标志——resetNearFar()（复位路径）与 fitCameraConfig()（收尾路径）
// 共用本函数，消除此前的双份实现/语义重叠。
bool QChartCamera3D::computeApplyAutoNearFar(CameraConfiguration& state) {
    const qreal r = state.radius;
    const qreal newNear = qMax<qreal>(0.01, state.distance - r);
    const qreal newFar = state.distance + r;
    if (qFuzzyCompare(state.nearPlane, newNear) && qFuzzyCompare(state.farPlane, newFar))
        return false;
    state.nearPlane = newNear;
    state.farPlane = newFar;
    return true;
}

// 用户/构造显式复位路径：内切值 + 清除 override + 无条件通知（既有语义保持）
void QChartCamera3D::resetNearFar() {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeResetNearFar(editable(), notify);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeResetNearFar(CameraConfiguration& state, bool& notify) {
    computeApplyAutoNearFar(state);
    state.overridePlanes = false;
    notify = true;
}

// ---- 投影模式 ----
void QChartCamera3D::setProjectionMode(ProjectionMode m) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeSetProjectionMode(editable(), notify, m);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeSetProjectionMode(CameraConfiguration& state, bool& notify, ProjectionMode m) {
    if (state.orthographic == (m == ProjectionMode::Orthographic))
        return;
    state.orthographic = m == ProjectionMode::Orthographic;
    notify = true;
}

// ---- 辅助函数 ----
void QChartCamera3D::computeUpdateCachedRadius(CameraConfiguration& state) {
    state.radius = (state.viewCube.value().max - state.viewCube.value().min).length() * 0.5;
}

void QChartCamera3D::computeFrame(const CameraConfiguration& state, QVector3D& outForward, QVector3D& outUp, QVector3D& outRight) {
    const QVector3D worldUp(0, 1, 0);

    // 1. Yaw (绕世界 Y)
    QQuaternion yawQ = QQuaternion::fromAxisAndAngle(worldUp, float(state.yaw));
    QVector3D f = yawQ.rotatedVector(QVector3D(0, 0, -1));
    QVector3D u = yawQ.rotatedVector(worldUp);

    // 2. Pitch (绕右轴)
    QVector3D right = QVector3D::crossProduct(f, u);
    if (right.lengthSquared() < 1e-12f) {
        // 退化（不应发生，因为 pitch 被 clamp）
        outForward = f.normalized();
        outUp = u;
        outRight = QVector3D(1, 0, 0);
        return;
    }
    right.normalize();
    QQuaternion pitchQ = QQuaternion::fromAxisAndAngle(right, float(state.pitch));
    f = pitchQ.rotatedVector(f).normalized();
    u = pitchQ.rotatedVector(u).normalized();

    // 3. Roll (绕前向轴)
    if (!qFuzzyIsNull(state.roll)) {
        QQuaternion rollQ = QQuaternion::fromAxisAndAngle(f, float(state.roll));
        u = rollQ.rotatedVector(u).normalized();
        right = rollQ.rotatedVector(right).normalized();
    }

    outForward = f;
    outUp = u;
    outRight = right;
}

// ---- 派生值 ----
QVector3D QChartCamera3D::position() const {
    return computePosition(m_config.current);
}

QVector3D QChartCamera3D::computePosition(const CameraConfiguration& state) {
    QVector3D f, u, r;
    computeFrame(state, f, u, r);
    return ((state.viewCube->min + state.viewCube->max) * 0.5f) - f * state.distance;
}

QVector3D QChartCamera3D::up() const {
    return computeUp(m_config.current);
}

QVector3D QChartCamera3D::computeUp(const CameraConfiguration& state) {
    QVector3D f, u, r;
    computeFrame(state, f, u, r);
    return u;
}

// ---- 矩阵 ----
QMatrix4x4 QChartCamera3D::viewMatrix() const {
    return computeViewMatrix(m_config.current);
}

QMatrix4x4 QChartCamera3D::computeViewMatrix(const CameraConfiguration& state) {
    QMatrix4x4 m;
    m.lookAt(computePosition(state), ((state.viewCube->min + state.viewCube->max) * 0.5f), computeUp(state));
    return m;
}

QMatrix4x4 QChartCamera3D::projectionMatrix(qreal aspect) const {
    return computeProjectionMatrix(m_config.current, aspect);
}

QMatrix4x4 QChartCamera3D::computeProjectionMatrix(const CameraConfiguration& state, qreal aspect) {
    if (!state.orthographic) {
        return QChartMath::perspectiveMatrix(state.fov, aspect, state.nearPlane, state.farPlane);
    } else {
        const QVector3D half = (state.viewCube->max - state.viewCube->min) * 0.5f;
        return QChartMath::orthographicMatrix(-half.x(), half.x(),
                                              -half.y(), half.y(),
                                              state.nearPlane, state.farPlane);
    }
}

QMatrix4x4 QChartCamera3D::viewProjectionMatrix(qreal aspect) const {
    return computeViewProjectionMatrix(m_config.current, aspect);
}

QMatrix4x4 QChartCamera3D::computeViewProjectionMatrix(const CameraConfiguration& state, qreal aspect) {
    return computeProjectionMatrix(state, aspect) * computeViewMatrix(state);
}

// ---- 投影 / 反投影 ----
QChartProjectedPoint QChartCamera3D::project(const QVector3D& cart, const QRectF& plotArea) const {
    return computeProject(m_config.current, cart, plotArea);
}

QChartProjectedPoint QChartCamera3D::computeProject(const CameraConfiguration& state, const QVector3D& cart, const QRectF& plotArea) {
    qreal aspect = (plotArea.height() > 0) ? plotArea.width() / plotArea.height() : 1.0;
    const QMatrix4x4 view = computeViewMatrix(state);
    const QVector4D clip = computeViewProjectionMatrix(state, aspect) * QVector4D(cart, 1.0f);
    QChartProjectedPoint result;
    result.screen = QChartMath::clipToScreen(clip, plotArea);
    result.depth = QChartMath::viewDepth(view, cart);
    result.cart = cart;
    return result;
}

Ray QChartCamera3D::unproject(const QPointF& pixel, const QRectF& plotArea) const {
    return computeUnproject(m_config.current, pixel, plotArea);
}

Ray QChartCamera3D::computeUnproject(const CameraConfiguration& state, const QPointF& pixel, const QRectF& plotArea) {
    qreal ndcX = (pixel.x() - plotArea.left()) / plotArea.width() * 2.0 - 1.0;
    qreal ndcY = 1.0 - (pixel.y() - plotArea.top()) / plotArea.height() * 2.0;

    const QVector4D nearNDC(ndcX, ndcY, -1.0, 1.0);
    const QVector4D farNDC(ndcX, ndcY,  1.0, 1.0);

    qreal aspect = plotArea.width() / plotArea.height();
    QMatrix4x4 invVP = computeViewProjectionMatrix(state, aspect).inverted();

    QVector4D worldNear = invVP * nearNDC;
    QVector4D worldFar  = invVP * farNDC;
    if (qFuzzyIsNull(worldNear.w()) || qFuzzyIsNull(worldFar.w())) {
        return Ray{ QVector3D(), QVector3D(0,0,1) };
    }
    QVector3D origin = QVector3D(worldNear.x() / worldNear.w(),
                                 worldNear.y() / worldNear.w(),
                                 worldNear.z() / worldNear.w());
    QVector3D farPoint = QVector3D(worldFar.x() / worldFar.w(),
                                   worldFar.y() / worldFar.w(),
                                   worldFar.z() / worldFar.w());
    QVector3D direction = (farPoint - origin).normalized();
    return Ray{ origin, direction };
}

// ---- fitCameraConfig（核心求解器） ----
bool QChartCamera3D::fitCameraConfig(const QRectF& plotArea, FitConstraints constraints) {
    if (m_admit && !m_admit()) return false;
    bool notify = false;
    const bool result = computeFitCameraConfig(editable(), notify, plotArea, constraints);
    if (notify && !m_admit) emit viewChanged();
    return result;
}

bool QChartCamera3D::computeFitCameraConfig(CameraConfiguration& state, bool& notify, const QRectF& plotArea, FitConstraints constraints) {
    // ── 退化输入策略（4d 明确，与头文件 FitConstraint 注释一致）──
    //  · r ≤ 0（零尺寸盒）：无几何可适配 → 不改动任何参数并返回 false
    //  · plotArea 零/负/非有限尺寸：aspect 视为 1.0（垂直基准）后**继续求解**——
    //    FixedFov 只依赖 r 与 fov，不因退化 plotArea 变成 no-op（与 4c fitWorld 内联解算逐位一致）
    qreal r = state.radius;
    if (r <= 0.0)
        return false;
    const qreal aspect = (plotArea.width() > 0.0 && plotArea.height() > 0.0)
                             ? plotArea.width() / plotArea.height() : 1.0;

    // 判断临界轴（窄边）
    qreal halfFovY = qDegreesToRadians(state.fov) * 0.5;
    qreal halfFovX = qAtan(qTan(halfFovY) * aspect);
    qreal criticalHalfAngle = (aspect >= 1.0) ? halfFovY : halfFovX;

    bool changed = false;

    // 处理约束冲突：按优先级 Fov > Dist > Near > Far（4d 钉死：只解最高优先级项；
    // 其余掩码位不参与求解，仅 FixedNear/FixedFar 影响上面的 near/far 保护判定）
    FitConstraint primary = FitConstraint::None;
    if (constraints & FitConstraint::FixedFov)
        primary = FitConstraint::FixedFov;
    else if (constraints & FitConstraint::FixedDist)
        primary = FitConstraint::FixedDist;
    else if (constraints & FitConstraint::FixedNear)
        primary = FitConstraint::FixedNear;
    else if (constraints & FitConstraint::FixedFar)
        primary = FitConstraint::FixedFar;

    // 如果 primary 为 None，默认使用 FixedFov 行为（与 fitToPlotArea 一致）
    if (primary == FitConstraint::None)
        primary = FitConstraint::FixedFov;

    // 根据主要约束求解
    switch (primary) {
    case FitConstraint::FixedFov: {
        // 固定 fov → 求解 distance（4c fitWorld 手写式的等价形式：halfDiag/sin(fov/2)；
        // 下限 0.05 与迁移前一致，避免极小 fov 时距离发散）
        qreal newDist = r / qMax<qreal>(0.05, qSin(criticalHalfAngle));
        if (!qFuzzyCompare(state.distance, newDist)) {
            state.distance = newDist;
            changed = true;
        }
        break;
    }
    case FitConstraint::FixedDist: {
        // 固定 distance → 求解 fov
        qreal sinVal = r / state.distance;
        if (sinVal > 1.0) {
            // 距离太近，无法完全包含球体，只能尽可能放大 fov
            if (!qFuzzyCompare(state.fov, 179.0)) {
                state.fov = 179.0;
                changed = true;
            }
        } else {
            qreal newHalfAngle = qAsin(sinVal);
            qreal newFov = qRadiansToDegrees(newHalfAngle * 2.0);
            newFov = qBound<qreal>(1.0, newFov, 179.0);
            if (!qFuzzyCompare(state.fov, newFov)) {
                state.fov = newFov;
                changed = true;
            }
        }
        break;
    }
    case FitConstraint::FixedNear: {
        // 固定 near → 由 near = distance - radius 推出 distance
        qreal newDist = state.nearPlane + r;
        if (newDist <= 0.0) {
            qWarning() << "fitCameraConfig: FixedNear leads to invalid distance, ignoring";
            break;
        }
        if (!qFuzzyCompare(state.distance, newDist)) {
            state.distance = newDist;
            changed = true;
        }
        // 然后根据新的 distance 重新计算 fov（保持 aspect）
        qreal sinVal = r / state.distance;
        if (sinVal > 1.0) {
            if (!qFuzzyCompare(state.fov, 179.0)) {
                state.fov = 179.0;
                changed = true;
            }
        } else {
            qreal newHalfAngle = qAsin(sinVal);
            qreal newFov = qRadiansToDegrees(newHalfAngle * 2.0);
            newFov = qBound<qreal>(1.0, newFov, 179.0);
            if (!qFuzzyCompare(state.fov, newFov)) {
                state.fov = newFov;
                changed = true;
            }
        }
        break;
    }
    case FitConstraint::FixedFar: {
        // 固定 far → 由 far = distance + radius 推出 distance
        qreal newDist = state.farPlane - r;
        if (newDist <= 0.0) {
            qWarning() << "fitCameraConfig: FixedFar leads to invalid distance, ignoring";
            break;
        }
        if (!qFuzzyCompare(state.distance, newDist)) {
            state.distance = newDist;
            changed = true;
        }
        // 重新计算 fov
        qreal sinVal = r / state.distance;
        if (sinVal > 1.0) {
            if (!qFuzzyCompare(state.fov, 179.0)) {
                state.fov = 179.0;
                changed = true;
            }
        } else {
            qreal newHalfAngle = qAsin(sinVal);
            qreal newFov = qRadiansToDegrees(newHalfAngle * 2.0);
            newFov = qBound<qreal>(1.0, newFov, 179.0);
            if (!qFuzzyCompare(state.fov, newFov)) {
                state.fov = newFov;
                changed = true;
            }
        }
        break;
    }
    default:
        break;
    }

    // ── near/far 收尾（4d：复用 applyAutoNearFar，唯一实现）──
    // 保护策略：用户显式设过 near/far（override）且本次未指定 FixedNear/FixedFar ⇒ 不覆盖、保留用户值；
    // 其余情况由 fit 接管：写内切值（与 resetNearFar 数值完全一致）并清除 override 标志。
    const bool overrideProtected = state.overridePlanes &&
                                   !(constraints & FitConstraint::FixedNear) &&
                                   !(constraints & FitConstraint::FixedFar);
    if (!overrideProtected) {
        if (computeApplyAutoNearFar(state))
            changed = true;
        state.overridePlanes = false;   // fit 显式接管 → clear override
    }

    if (changed)
        notify = true;
    return changed;
}

// ---- 交互操作 ----
void QChartCamera3D::orbit(qreal deltaYawDeg, qreal deltaPitchDeg) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeOrbit(editable(), notify, deltaYawDeg, deltaPitchDeg);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeOrbit(CameraConfiguration& state, bool& notify, qreal deltaYawDeg, qreal deltaPitchDeg) {
    if ((state.viewCube->max - state.viewCube->min).lengthSquared() <= 0.0f)
        return;
    state.yaw += deltaYawDeg;
    state.pitch = qBound<qreal>(-89.0, state.pitch + deltaPitchDeg, 89.0);
    notify = true;
}

void QChartCamera3D::dolly(qreal factor) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computeDolly(editable(), notify, factor);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computeDolly(CameraConfiguration& state, bool& notify, qreal factor) {
    if (factor <= 0.0)
        return;
    if ((state.viewCube->max - state.viewCube->min).lengthSquared() <= 0.0f)
        return;
    computeSetViewCubeSize(state, notify, (state.viewCube->max - state.viewCube->min) * factor);
}

void QChartCamera3D::panViewCube(qreal dxcart, qreal dycart) {
    if (m_admit && !m_admit()) return;
    bool notify = false;
    computePanViewCube(editable(), notify, dxcart, dycart);
    if (notify && !m_admit) emit viewChanged();
}

void QChartCamera3D::computePanViewCube(CameraConfiguration& state, bool& notify, qreal dxcart, qreal dycart) {
    if (dxcart == 0.0 && dycart == 0.0)
        return;
    computeSetViewCubeCenter(state, notify, ((state.viewCube->min + state.viewCube->max) * 0.5f) + QVector3D(dxcart, dycart, 0.0f));
}
