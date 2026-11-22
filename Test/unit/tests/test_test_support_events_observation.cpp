// test_test_support_events_observation.cpp —— support 自测：事件/等待/重绘计数/日志
#include "test_test_support_events_observation.h"

#include <QtTest>
#include <QDebug>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QWheelEvent>
#include <QWidget>

#include "Events.h"
#include "Observation.h"

using namespace qchart_test;

namespace {

class ProbeWidget : public QWidget
{
public:
    int press = 0;
    int move = 0;
    int release = 0;
    int wheel = 0;
    int keyPress = 0;
    int keyRelease = 0;
    QPointF lastPos;
    Qt::MouseButton lastButton = Qt::NoButton;
    int lastDelta = 0;
    int lastKey = 0;

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        ++press;
        lastPos = event->position();
        lastButton = event->button();
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        ++move;
        lastPos = event->position();
    }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        ++release;
        lastPos = event->position();
        lastButton = event->button();
    }
    void wheelEvent(QWheelEvent* event) override
    {
        ++wheel;
        lastDelta = event->angleDelta().y();
    }
    void keyPressEvent(QKeyEvent* event) override
    {
        ++keyPress;
        lastKey = event->key();
    }
    void keyReleaseEvent(QKeyEvent* event) override
    {
        ++keyRelease;
        lastKey = event->key();
    }
};

} // namespace

void TestSupportEventsObservation::mouseDrag()
{
    ProbeWidget widget;
    widget.setMouseTracking(true);

    sendMouse(&widget, QEvent::MouseButtonPress, QPointF(10, 10),
              Qt::LeftButton, Qt::LeftButton);
    sendMouse(&widget, QEvent::MouseMove, QPointF(20, 20),
              Qt::NoButton, Qt::LeftButton);
    sendMouse(&widget, QEvent::MouseButtonRelease, QPointF(30, 30),
              Qt::LeftButton, Qt::NoButton);

    QCOMPARE(widget.press, 1);
    QCOMPARE(widget.move, 1);
    QCOMPARE(widget.release, 1);
    QCOMPARE(widget.lastButton, Qt::LeftButton);
    QCOMPARE(widget.lastPos, QPointF(30, 30));

    widget.press = widget.move = widget.release = 0;
    sendMouseDrag(&widget, QPointF(10, 10), QPointF(110, 10), 10, Qt::LeftButton);
    QCOMPARE(widget.press, 1);
    QCOMPARE(widget.move, 10);
    QCOMPARE(widget.release, 1);
    QCOMPARE(widget.lastPos, QPointF(110, 10));
}

void TestSupportEventsObservation::wheelKey()
{
    ProbeWidget widget;
    sendWheel(&widget, QPointF(50, 50), 120);
    QCOMPARE(widget.wheel, 1);
    QCOMPARE(widget.lastDelta, 120);

    sendKey(&widget, QEvent::KeyPress, Qt::Key_A);
    sendKey(&widget, QEvent::KeyRelease, Qt::Key_A);
    QCOMPARE(widget.keyPress, 1);
    QCOMPARE(widget.keyRelease, 1);
    QCOMPARE(widget.lastKey, static_cast<int>(Qt::Key_A));
}

void TestSupportEventsObservation::waitForPredicate()
{
    bool flag = false;
    QTimer::singleShot(50, [&flag]() { flag = true; });
    QVERIFY(waitFor([&flag]() { return flag; }, 1000, 10));

    QVERIFY(!waitFor([]() { return false; }, 50, 10));
}

void TestSupportEventsObservation::repaintCounter()
{
    QWidget widget;
    widget.resize(50, 50);
    widget.show();
    processEvents(50);

    {
        RepaintCounter counter(&widget);
        widget.update();
        processEvents(100);
        QVERIFY(counter.count() >= 1);
        counter.reset();
        QCOMPARE(counter.count(), 0);
    }

    // 析构后不再拦截；这里只验证不崩溃
    widget.update();
    processEvents(50);
}

void TestSupportEventsObservation::logCapture()
{
    {
        LogCapture capture;
        capture.clear();
        qDebug() << "support-log-inside";
        QVERIFY(capture.contains(QStringLiteral("support-log-inside")));
        QCOMPARE(capture.count(), 1);
    }

    {
        LogCapture capture;
        QVERIFY(!capture.contains(QStringLiteral("support-log-inside")));
        capture.clear();
        qDebug() << "support-log-outside";
        QVERIFY(capture.contains(QStringLiteral("support-log-outside")));
    }
}

void TestSupportEventsObservation::batchParser()
{
    const QStringList lines = {
        QStringLiteral("[BATCH] kind=1 primitive=0x4 verts=6 idx=0 transl=0 lineWidth=1 prims=1"),
        QStringLiteral("[BATCH] kind=3 primitive=0x10 verts=9 idx=4 transl=1 lineWidth=2.5 prims=2"),
        QStringLiteral("garbage line"),
        QStringLiteral("[dirty] t=12ms collect BEGIN")
    };

    const QVector<BatchLogEntry> entries = parseBatchLogs(lines);
    QCOMPARE(entries.size(), 2);

    QCOMPARE(entries[0].kind, 1);
    QCOMPARE(entries[0].primitive, quint32(0x4));
    QCOMPARE(entries[0].verts, 6);
    QCOMPARE(entries[0].idx, 0);
    QVERIFY(!entries[0].translucent);
    QCOMPARE(entries[0].lineWidth, 1.0f);
    QCOMPARE(entries[0].prims, 1);

    QCOMPARE(entries[1].kind, 3);
    QCOMPARE(entries[1].primitive, quint32(0x10));
    QCOMPARE(entries[1].verts, 9);
    QCOMPARE(entries[1].idx, 4);
    QVERIFY(entries[1].translucent);
    QCOMPARE(entries[1].lineWidth, 2.5f);
    QCOMPARE(entries[1].prims, 2);

    const QStringList dirty = dirtyLogLines(lines);
    QCOMPARE(dirty.size(), 1);
    QVERIFY(dirty.first().contains(QStringLiteral("[dirty]")));
}
