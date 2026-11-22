// Events.cpp —— 测试 support：等待 / 合成事件 / 重绘计数
#include "Events.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QThread>
#include <QWidget>
#include <QWindow>
#include <QWheelEvent>

namespace qchart_test {

void processEvents(int ms)
{
    QCoreApplication::processEvents(QEventLoop::AllEvents, ms);
}

bool waitFor(std::function<bool()> predicate, int timeoutMs, int stepMs)
{
    if (!predicate) return false;
    if (predicate()) return true;

    QElapsedTimer timer;
    timer.start();
    const int step = qMax(1, stepMs);
    while (timer.elapsed() < qMax(0, timeoutMs)) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, step);
        if (predicate()) return true;
        QThread::msleep(1);
    }
    return predicate();
}

bool waitForWindowExposed(QWidget* widget, int timeoutMs)
{
    if (!widget) return false;
    return waitFor([widget]() {
        return widget->isVisible()
            && widget->windowHandle()
            && widget->windowHandle()->isExposed();
    }, timeoutMs);
}

void sendMouse(QWidget* widget, QEvent::Type type, const QPointF& pos,
               Qt::MouseButton button, Qt::MouseButtons buttons,
               Qt::KeyboardModifiers modifiers)
{
    if (!widget) return;
    QMouseEvent event(type, pos, widget->mapToGlobal(pos.toPoint()),
                      button, buttons, modifiers);
    QCoreApplication::sendEvent(widget, &event);
}

void sendMouseDrag(QWidget* widget, const QPointF& from, const QPointF& to,
                   int steps, Qt::MouseButton button)
{
    if (!widget) return;
    const int n = qMax(1, steps);
    sendMouse(widget, QEvent::MouseButtonPress, from, button, button);
    for (int i = 1; i <= n; ++i) {
        const qreal t = qreal(i) / qreal(n);
        const QPointF p = from + (to - from) * t;
        sendMouse(widget, QEvent::MouseMove, p, Qt::NoButton, button);
    }
    sendMouse(widget, QEvent::MouseButtonRelease, to, button, Qt::NoButton);
}

void sendWheel(QWidget* widget, const QPointF& pos, int deltaY,
               Qt::KeyboardModifiers modifiers)
{
    if (!widget) return;
    QWheelEvent event(pos, widget->mapToGlobal(pos.toPoint()),
                      QPoint(0, 0), QPoint(0, deltaY),
                      Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(widget, &event);
}

void sendKey(QWidget* widget, QEvent::Type type, int key,
             Qt::KeyboardModifiers modifiers)
{
    if (!widget) return;
    QKeyEvent event(type, key, modifiers);
    QCoreApplication::sendEvent(widget, &event);
}

RepaintCounter::RepaintCounter(QObject* watched)
    : QObject(watched)
    , m_watched(watched)
{
    if (watched)
        watched->installEventFilter(this);
}

RepaintCounter::~RepaintCounter()
{
    if (m_watched)
        m_watched->removeEventFilter(this);
}

bool RepaintCounter::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_watched && event && event->type() == QEvent::Paint)
        ++m_count;
    return false;
}

} // namespace qchart_test
