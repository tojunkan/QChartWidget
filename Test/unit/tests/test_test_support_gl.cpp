// test_test_support_gl.cpp —— support 自测：GL 上下文/FBO/program/host 探针
#include "test_test_support_gl.h"

#include <QtTest>
#include <QDebug>
#include <QImage>
#include <QOpenGLShaderProgram>
#include <QOpenGLWidget>
#include <QtMath>

#include "Assertions.h"
#include "Events.h"
#include "Fixtures.h"
#include "GL.h"
#include "../../support/WidgetAccess.h"
#include "QChartPlotAreaLayout.h"

using namespace qchart_test;

namespace {

bool requireGL()
{
    return hasRealGL();
}

} // namespace

void TestSupportGL::glContext()
{
    if (!requireGL())
        QSKIP("no GL 4.3 Core context");

    OffscreenGLContext context;
    QString error;
    QVERIFY2(context.create(&error), qPrintable(error));
    QVERIFY(context.isValid());
    QVERIFY(context.funcs() != nullptr);
    QVERIFY(!glPlatformInfo().isEmpty());
    qInfo().noquote() << "GL platform:" << glPlatformInfo();

    const QSurfaceFormat format = context.context()->format();
    QVERIFY(format.majorVersion() > 4
            || (format.majorVersion() == 4 && format.minorVersion() >= 3));
    QCOMPARE(format.profile(), QSurfaceFormat::CoreProfile);
}

void TestSupportGL::fboReadback()
{
    if (!requireGL())
        QSKIP("no GL 4.3 Core context");

    OffscreenGLContext context;
    QString error;
    QVERIFY2(context.create(&error), qPrintable(error));

    Fbo fbo;
    QVERIFY(fbo.create(QSize(64, 64)));
    QVERIFY(fbo.bind());

    QOpenGLFunctions_4_3_Core* functions = context.funcs();
    QVERIFY(functions != nullptr);
    functions->glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
    functions->glClear(GL_COLOR_BUFFER_BIT);
    fbo.release();

    const QColor center = fbo.readPixel(QPoint(32, 32));
    QVERIFY2(colorNear(center, QColor(255, 0, 0, 255), 1, true),
             qPrintable(QStringLiteral("center=%1,%2,%3,%4")
                            .arg(center.red()).arg(center.green())
                            .arg(center.blue()).arg(center.alpha())));

    const QImage image = fbo.readImage();
    QCOMPARE(image.size(), QSize(64, 64));
    QCOMPARE(image.devicePixelRatio(), 1.0);
}

void TestSupportGL::programProbe()
{
    if (!requireGL())
        QSKIP("no GL 4.3 Core context");

    OffscreenGLContext context;
    QString error;
    QVERIFY2(context.create(&error), qPrintable(error));

    const QString vertex = QStringLiteral(
        "#version 430 core\n"
        "layout(location = 0) in vec3 a_pos;\n"
        "void main() { gl_Position = vec4(a_pos, 1.0); }\n");
    const QString fragment = QStringLiteral(
        "#version 430 core\n"
        "out vec4 fragColor;\n"
        "void main() { fragColor = vec4(1.0); }\n");

    GlProgramProbe probe;
    QString log;
    QVERIFY2(probe.compile(vertex, fragment, &log), qPrintable(log));
    QVERIFY(probe.isLinked());
    QVERIFY(probe.program() != nullptr);

    GlProgramProbe bad;
    log.clear();
    QVERIFY(!bad.compile(QStringLiteral("bad"), QStringLiteral("bad"), &log));
    QVERIFY(!bad.isLinked());
    QVERIFY(!log.isEmpty());
}

void TestSupportGL::glError()
{
    if (!requireGL())
        QSKIP("no GL 4.3 Core context");

    OffscreenGLContext context;
    QString error;
    QVERIFY2(context.create(&error), qPrintable(error));
    QVERIFY2(glNoError("after-context-create", &error), qPrintable(error));
    QVERIFY(!glErrorString().isEmpty());
}

void TestSupportGL::glHostProbe()
{
    if (!requireGL())
        QSKIP("no GL 4.3 Core context");

    WidgetFixture fixture(QSize(200, 150));
    QChartWidget* widget = fixture.chartWidget();
    widget->setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    widget->show();
    processEvents(100);

    GlHostProbe probe(widget);
    if (!probe.waitReady(2000))
        QSKIP("GL host did not become ready");

    QVERIFY(probe.host() != nullptr);
    QVERIFY(probe.makeCurrent());
    probe.doneCurrent();

    const QImage image = probe.grabFramebuffer();
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(), probe.fboSize());
    QCOMPARE(probe.fboSize(),
             QSize(qRound(probe.host()->width() * probe.dpr()),
                   qRound(probe.host()->height() * probe.dpr())));
}

void TestSupportGL::hostLayout()
{
    if (!requireGL()) QSKIP("no GL 4.3 Core context");
    WidgetFixture fixture(QSize(720, 540));
    auto& chart = *fixture.chartWidget();
    auto* layout = WidgetAccess::plotAreaLayout(chart);
    QVERIFY(layout && !layout->host());
    chart.setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    chart.show();
    GlHostProbe probe(&chart);
    QVERIFY(probe.waitReady(2000));
    QPointer<QWidget> host = probe.host();
    QVERIFY(host && layout->host() == host);
    QTRY_VERIFY(chart.plotArea().isValid());
    QTRY_COMPARE(host->geometry(), chart.plotArea().toRect());

    const auto old = host->geometry();
    chart.setMargins(40, 32, 20, 20);
    WidgetAccess::relayout(chart);
    QVERIFY(chart.plotArea().toRect() != old);
    QCOMPARE(host->geometry(), old);
    QTRY_COMPARE(host->geometry(), chart.plotArea().toRect());

    layout->resetCounters();
    for (int i = 0; i < 3; ++i) {
        WidgetAccess::relayout(chart);
        layout->activate();
    }
    QCOMPARE(layout->applyCount(), 0);
    QVERIFY(layout->skipCount() > 0);
    chart.setRenderBackend(QChartAbstractWidget::RenderBackend::QPainter);
    QVERIFY(!host && !layout->host());
}
