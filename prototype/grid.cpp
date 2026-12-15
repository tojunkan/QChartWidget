#include "QChartWidget.h"
#include "QLineSeries.h"
#include <QApplication>
#include <QtCore/qtestsupport_core.h>
#include <QEventLoop>
#include <QOpenGLWidget>
#include <QTimer>
#include <cmath>

using Points = QVector<QVector3D>;

// Choose steps in Numeric units, anchored at zero so a pan doesn't drag the grid.
static Points gridPoints(const QChartParameters& params)
{
    const QRectF bounds = params.dataBounds();
    const QRectF area = params.plotArea();
    Points result;
    if (!bounds.isValid() || !area.isValid()) return result;
    auto lines = [&](double start, double span, double pixels, bool vertical) {
        const double target = span / qMax(1.0, pixels / 65.0);
        const double scale = std::pow(10.0, std::floor(std::log10(target)));
        const double step = scale * (target <= scale ? 1 : target <= 2*scale ? 2 :
                                     target <= 5*scale ? 5 : 10);
        if (!(step > 0) || !std::isfinite(step)) return;
        const double first = std::ceil(start / step);
        for (int i = 0; i <= pixels / 65.0 + 1; ++i) {
            const double value = (first + i) * step;
            if (value > start + span) break;
            if (vertical) {
                result.append(QVector3D(value, bounds.top(), 0));
                result.append(QVector3D(value, bounds.bottom(), 0));
            } else {
                result.append(QVector3D(bounds.left(), value, 0));
                result.append(QVector3D(bounds.right(), value, 0));
            }
            result.append(QVector3D(qQNaN(), qQNaN(), 0));
        }
    };
    lines(bounds.left(), bounds.width(), area.width(), true);
    lines(bounds.top(), bounds.height(), area.height(), false);
    return result;
}

class PaintCounter : public QObject {
public:
    int count = 0;
    bool eventFilter(QObject*, QEvent* e) override {
        if (e->type() == QEvent::Paint) ++count;
        return false;
    }
};

static void settle()
{
    QEventLoop loop;
    QTimer::singleShot(150, &loop, &QEventLoop::quit);
    loop.exec();
}

#define CHECK(expr) do { if (!(expr)) { qCritical() << __LINE__ << #expr; return 1; } } while (false)

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const bool gl = app.arguments().contains("--gl");
    QChartWidget chart;
    chart.setWindowTitle("Grid from QChartParameters  |  Drag to pan, wheel to zoom");
    chart.resize(880, 480);
    auto* layer = new QChartLayer(&chart);
    layer->camera()->setFitMode(ViewRectFitMode::Stretch);
    chart.setLayer(layer);
    chart.setViewRect({-8, -2, 16, 4});
    if (gl) chart.setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);

    int reads = 0;
    QLineSeries grid, wave;
    grid.setColor(QColor("#a2bed3"));
    grid.setLineWidth(1);
    const auto* params = layer->parameters();
    grid.setDataProvider([params, &reads] {
        ++reads;
        return gridPoints(*params);
    }, params);
    QObject::connect(params, &QChartParameters::dataBoundsChanged, &grid, &QLineSeries::invalidateData);
    QObject::connect(params, &QChartParameters::plotAreaChanged, &grid, &QLineSeries::invalidateData);

    Points samples;
    for (int i = -4000; i <= 4000; ++i) {
        const double x = i / 100.0;
        samples.append(QVector3D(x, std::sin(x) + 0.35 * std::sin(3*x + 0.8), 0));
    }
    wave.setPoints(samples);
    wave.setColor(QColor("#cc412b"));
    wave.setLineWidth(3);
    CHECK(layer->addSeries(&grid) && layer->addSeries(&wave));
    auto* host = chart.findChild<QOpenGLWidget*>();
    CHECK(!gl || host);
    // paintGL may first run with a provisional framebuffer before the host
    // has its final geometry. Wait for composition at the actual plot size.
    bool presented = false;
    if (host) QObject::connect(host, &QOpenGLWidget::frameSwapped, &chart, [&] {
        presented = host->geometry() == chart.plotArea().toRect();
    });
    chart.show();
    if (!app.arguments().contains("--check")) return app.exec();

    CHECK(QTest::qWaitFor([&] { return reads >= 1 && (!gl || presented); }, 5000));
    CHECK(!gl || (host && host->isValid()));
    CHECK(reads == 1 && !grid.snapshot().prims.isEmpty());
    auto image = [&] { return gl ? host->grabFramebuffer() : chart.grab().toImage(); };
    const QImage first = image();
    if (app.arguments().contains("--capture")) CHECK(first.save("grid.png"));
    int red = 0, blue = 0;
    for (int y = 0; y < first.height(); ++y)
        for (int x = 0; x < first.width(); ++x) {
            const QColor c = first.pixelColor(x, y);
            red += c.red() - c.blue() > 80;
            blue += c.blue() - c.red() > 12;
        }
    CHECK(red > 200 && blue > 200);
    const auto waveCache = wave.snapshot();
    const auto gridCache = grid.snapshot();
    PaintCounter paints;
    chart.installEventFilter(&paints);
    if (host) host->installEventFilter(&paints);
    chart.panViewCartesian(0.5, 0.25);
    chart.zoomViewCartesian(0, 0, 0.5, 0.5);
    CHECK(reads == 1);
    CHECK(QTest::qWaitFor([&] { return reads >= 2; }, 5000));
    CHECK(paints.count > 0);
    CHECK(reads == 2);
    CHECK(wave.snapshot().prims.constData() == waveCache.prims.constData());
    CHECK(grid.snapshot().prims.constData() != gridCache.prims.constData());
    CHECK(grid.points().first().y() == params->dataBounds().top());
    CHECK(image() != first);
    chart.resize(650, 350);
    CHECK(QTest::qWaitFor([&] { return reads >= 3; }, 5000));
    CHECK(reads == 3 && params->plotArea() == chart.plotArea());
    paints.count = 0;
    grid.setLineWidth(2);
    CHECK(QTest::qWaitFor([&] { return paints.count > 0; }, 5000));
    // Measure idle paints only after pending resize and style events have drained.
    settle();
    CHECK(reads == 3);
    paints.count = 0;
    settle();
    CHECK(!paints.count && reads == 3);
    qInfo() << "Grid passed" << (gl ? "GL" : "CPU") << reads << "reads, idle paints" << paints.count;
}
