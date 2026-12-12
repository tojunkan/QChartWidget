// Test/unit/main.cpp —— 单元测试入口
// 支持 -test <ClassName> 只跑指定测试类（QTest 本身不支持类选择，这里先剥离该参数）。
// 注：QtTest 的 QSKIP 类之后的 qExec 类可能零执行；GL 类必须排最后。
#include <QtTest>
#include <QApplication>
#include <QByteArray>
#include <QVector>
#include <QDebug>
#include <memory>

#include "test_test_support_assertions.h"
#include "test_test_support_pixels.h"
#include "test_test_support_events_observation.h"
#include "test_test_support_fixtures_data_probe.h"
#include "test_widget_smoke.h"
#include "lifecycle/test_widget_lifecycle.h"
#include "lifecycle/test_object_teardown.h"
#include "lifecycle/test_gl_host_lifecycle.h"
#include "test_test_support_gl.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    Q_UNUSED(app);

    // 剥离 -test <ClassName>；剩余参数原样交给 QTest。
    QString selected;
    QVector<char*> filtered;
    filtered.append(argv[0]);
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "-test") {
            if (i + 1 >= argc) {
                qWarning() << "-test requires a test class name";
                return 1;
            }
            selected = QString::fromLocal8Bit(argv[++i]);
            continue;
        }
        filtered.append(argv[i]);
    }

    int qargc = filtered.size();
    char** qargv = filtered.data();

    int rc = 0;
    bool ranSelected = false;
    auto run = [&](QObject* test, const char* name) {
        std::unique_ptr<QObject> holder(test);
        if (!selected.isEmpty() && selected != QLatin1String(name))
            return;
        ranSelected = true;
        rc |= QTest::qExec(holder.get(), qargc, qargv);
    };

    run(new TestSupportAssertions, "TestSupportAssertions");
    run(new TestSupportPixels, "TestSupportPixels");
    run(new TestSupportEventsObservation, "TestSupportEventsObservation");
    run(new TestSupportFixturesDataProbe, "TestSupportFixturesDataProbe");
    run(new TestWidgetSmoke, "TestWidgetSmoke");
    run(new TestWidgetLifecycle, "TestWidgetLifecycle");
    run(new TestObjectTeardown, "TestObjectTeardown");
    run(new TestGlHostLifecycle, "TestGlHostLifecycle");
    run(new TestSupportGL, "TestSupportGL");

    if (!selected.isEmpty() && !ranSelected) {
        qWarning() << "unknown test class:" << selected;
        return 1;
    }
    return rc;
}
