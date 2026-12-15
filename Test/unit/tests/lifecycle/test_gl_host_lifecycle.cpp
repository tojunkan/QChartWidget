#include "test_gl_host_lifecycle.h"
#include "lifecycle_helpers.h"
#include "../../../support/WidgetAccess.h"

#include <QOpenGLWidget>

using namespace lifecycle;
using namespace qchart_test;

namespace {

bool startGL(QChartAbstractWidget& widget)
{
    widget.setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    if (!firstFrame(widget))
        return false;
    auto* gl = qobject_cast<QOpenGLWidget*>(WidgetAccess::glHostWidget(widget));
    return gl && gl->isValid() && !gl->grabFramebuffer().isNull();
}

} // namespace

// W10 GL variant
void TestGlHostLifecycle::projectionReplacedWithPendingGLFrame()
{
    if (!hasRealGL())
        QSKIP("no GL 4.3 Core context");
    Chart c;
    QVERIFY(c.attach());
    QVERIFY(startGL(c.widget));
    auto* host = qobject_cast<QOpenGLWidget*>(WidgetAccess::glHostWidget(c.widget));
    QVERIFY(host);
    host->update();

    c.widget.setProjection(std::make_unique<QPolarProjection>());
    auto* expected = c.widget.projection();
    processEvents(100);
    QVERIFY(c.layer->projection() == expected);
    QVERIFY(c.widget.parameters()->projection() == expected);
    QVERIFY(c.layer->parameters()->projection() == expected);
    QVERIFY(!host->grabFramebuffer().isNull());
}

// W11
void TestGlHostLifecycle::glHostDestroyedWithWidget()
{
    if (!hasRealGL())
        QSKIP("no GL 4.3 Core context");
    QPointer<QWidget> host;
    {
        auto c = std::make_unique<Chart>();
        QVERIFY(c->attach());
        QVERIFY(startGL(c->widget));
        host = WidgetAccess::glHostWidget(c->widget);
        QVERIFY(host);
        host->update();
    }
    QVERIFY(!host);
    processEvents(0);
}

// W15
void TestGlHostLifecycle::parentAndMemberDoubleOwnership()
{
    if (!hasRealGL())
        QSKIP("no GL 4.3 Core context");
    auto c = std::make_unique<Chart>();
    QVERIFY(c->attach());
    QVERIFY(startGL(c->widget));
    QPointer<QWidget> host(WidgetAccess::glHostWidget(c->widget));
    QVERIFY(host);
    QVERIFY(host->parentWidget() == &c->widget);
    QSignalSpy destroyed(host, &QObject::destroyed);
    c.reset();
    QVERIFY(!host);
    QCOMPARE(destroyed.size(), 1);
}

// W33
void TestGlHostLifecycle::switchBackendWithPendingFrame()
{
    if (!hasRealGL())
        QSKIP("no GL 4.3 Core context");
    auto c = std::make_unique<Chart>();
    QVERIFY(c->attach());
    c->widget.setRenderBackend(QChartAbstractWidget::RenderBackend::QPainter);
    QVERIFY(firstFrame(c->widget));
    c->widget.update();
    QVERIFY(startGL(c->widget));

    QPointer<QWidget> oldHost(WidgetAccess::glHostWidget(c->widget));
    QVERIFY(oldHost);
    QSignalSpy retired(oldHost, &QObject::destroyed);
    oldHost->update();
    c->widget.setRenderBackend(QChartAbstractWidget::RenderBackend::QPainter);
    processEvents(50);
    QVERIFY(!oldHost);
    QVERIFY(!WidgetAccess::glHostWidget(c->widget));
    QCOMPARE(retired.size(), 1);
    QVERIFY(c->widget.layer() == c->layer);

    QVERIFY(startGL(c->widget));
    QVERIFY(c->widget.layer() == c->layer);
    QPointer<QWidget> lastHost(WidgetAccess::glHostWidget(c->widget));
    QVERIFY(lastHost);
    QSignalSpy last(lastHost, &QObject::destroyed);
    c.reset();
    QVERIFY(!lastHost);
    QCOMPARE(last.size(), 1);
    QCOMPARE(retired.size(), 1);
}
