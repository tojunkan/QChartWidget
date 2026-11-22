// Events.h —— 测试 support：等待 / 合成事件 / 重绘计数
#pragma once

#include <QEvent>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <functional>

class QWidget;

namespace qchart_test {

void processEvents(int ms = 0);

/// 处理事件直到 predicate 为真或超时；返回最终 predicate。
bool waitFor(std::function<bool()> predicate, int timeoutMs = 1000, int stepMs = 10);

/// 等待 widget 的窗口暴露（offscreen 平台可能一直 false）。
bool waitForWindowExposed(QWidget* widget, int timeoutMs = 1000);

/// buttons 默认 NoButton；MouseMove 需要按住键时显式传 buttons。
void sendMouse(QWidget* widget, QEvent::Type type, const QPointF& pos,
               Qt::MouseButton button, Qt::MouseButtons buttons = Qt::NoButton,
               Qt::KeyboardModifiers modifiers = Qt::NoModifier);

/// press(from) → steps 次 move(均带 button) → release(to)
void sendMouseDrag(QWidget* widget, const QPointF& from, const QPointF& to,
                   int steps = 10, Qt::MouseButton button = Qt::LeftButton);

void sendWheel(QWidget* widget, const QPointF& pos, int deltaY,
               Qt::KeyboardModifiers modifiers = Qt::NoModifier);

void sendKey(QWidget* widget, QEvent::Type type, int key,
             Qt::KeyboardModifiers modifiers = Qt::NoModifier);

/// 统计 watched 上的 QEvent::Paint；无 Q_OBJECT，不做 moc。
class RepaintCounter : public QObject
{
public:
    explicit RepaintCounter(QObject* watched);
    ~RepaintCounter() override;

    int count() const { return m_count; }
    void reset() { m_count = 0; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QPointer<QObject> m_watched;
    int m_count = 0;
};

} // namespace qchart_test
