#include "../../../support/WidgetAccess.h"
#include "test_gl_host_lifecycle.h"
#include "lifecycle_helpers.h"

using namespace lifecycle;
using namespace qchart_test;

#include <QOpenGLWidget>

namespace {
using Backend = QChartAbstractWidget::RenderBackend;
bool startGL(Chart& c)
{
    c.widget.setRenderBackend(Backend::OpenGL);
    if (!firstFrame(c.widget)) return false;
    auto* gl = qobject_cast<QOpenGLWidget*>(qchart_test::WidgetAccess::glHostWidget(c.widget));
    return gl && gl->isValid() && !gl->grabFramebuffer().isNull();
}
} // namespace

// W10 GL
void TestGlHostLifecycle::projectionReplacedWithPendingGLFrame()
{
    if (!hasRealGL()) QSKIP("no GL 4.3 Core context");
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(startGL(c));
    qchart_test::WidgetAccess::glHostWidget(c.widget)->update();
    auto next = std::make_unique<QPolarProjection>();
    auto* expected = next.get();
    c.widget.setProjection(std::move(next));
    processEvents(100);
    QVERIFY(c.layer->scene().projection == expected);
    QVERIFY(!grabWidget(&c.widget).isNull());
}

// W11
void TestGlHostLifecycle::glHostDestroyedWithWidget()
{
    if (!hasRealGL()) QSKIP("no GL 4.3 Core context");
    QPointer<QWidget> host;
    {
        Chart c;
        QVERIFY(c.attach());
        QVERIFY(startGL(c));
        host = qchart_test::WidgetAccess::glHostWidget(c.widget);
        host->update();
    }
    QVERIFY(!host);
    processEvents(0);
}

// W15
void TestGlHostLifecycle::parentAndMemberDoubleOwnership()
{
    if (!hasRealGL()) QSKIP("no GL 4.3 Core context");
    auto c = std::make_unique<Chart>();
    QVERIFY(c->attach());
    QVERIFY(startGL(*c));
    QPointer<QWidget> host(qchart_test::WidgetAccess::glHostWidget(c->widget));
    QVERIFY(host && host->parentWidget() == &c->widget);
    QSignalSpy destroyed(host.data(), &QObject::destroyed);
    c.reset();
    QVERIFY(!host);
    QCOMPARE(destroyed.size(), 1);
}

// W33
void TestGlHostLifecycle::switchBackendWithPendingFrame()
{
    if (!hasRealGL()) QSKIP("no GL 4.3 Core context");
    auto c = std::make_unique<Chart>();
    QVERIFY(c->attach());
    c->widget.setRenderBackend(Backend::QPainter);
    QVERIFY(firstFrame(c->widget));
    c->widget.update();
    QVERIFY(startGL(*c));
    QPointer<QWidget> old(qchart_test::WidgetAccess::glHostWidget(c->widget));
    QSignalSpy retired(old.data(), &QObject::destroyed);
    old->update();
    c->widget.setRenderBackend(Backend::QPainter);
    processEvents(50);
    QVERIFY(!old && !qchart_test::WidgetAccess::glHostWidget(c->widget));
    QCOMPARE(retired.size(), 1);
    QVERIFY(c->widget.layer() == c->layer && c->canPan());
    QVERIFY(startGL(*c));
    QVERIFY(c->widget.layer() == c->layer);
    QSignalSpy last(qchart_test::WidgetAccess::glHostWidget(c->widget), &QObject::destroyed);
    c.reset();
    QCOMPARE(last.size(), 1);
    QCOMPARE(retired.size(), 1);
}
