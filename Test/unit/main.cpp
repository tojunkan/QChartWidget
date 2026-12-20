// Test/unit/main.cpp — drawing core contract tests.
// Supports -test <ClassName> for per-class execution; CPU classes run before GL.
#include <QtTest>
#include <QApplication>
#include <QByteArray>
#include <QVector>
#include <QDebug>
#include <memory>

#include "lifecycle/test_widget_lifecycle.h"
#include "configuration/test_configuration_read.h"
#include "configuration/test_configuration_requests.h"
#include "configuration/test_configuration_commit.h"
#include "configuration/test_configuration_changes.h"
#include "configuration/test_configuration_extensions.h"
#include "lifecycle/test_object_teardown.h"
#include "lifecycle/test_gl_host_lifecycle.h"
#include "test_grid_series.h"
#include "test_support_data_probe.h"
#include "test_test_support_gl.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    Q_UNUSED(app);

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

    run(new TestWidgetLifecycle, "TestWidgetLifecycle");
    run(new TestObjectTeardown, "TestObjectTeardown");
    run(new TestConfigurationRead, "TestConfigurationRead");
    run(new TestConfigurationRequests, "TestConfigurationRequests");
    run(new TestConfigurationCommit, "TestConfigurationCommit");
    run(new TestConfigurationChanges, "TestConfigurationChanges");
    run(new TestConfigurationExtensions, "TestConfigurationExtensions");
    run(new TestGridSeries, "TestGridSeries");
    run(new TestSupportDataProbe, "TestSupportDataProbe");
    run(new TestSupportGL, "TestSupportGL");
    run(new TestGlHostLifecycle, "TestGlHostLifecycle");

    if (!selected.isEmpty() && !ranSelected) {
        qWarning() << "unknown test class:" << selected;
        return 1;
    }
    return rc;
}
