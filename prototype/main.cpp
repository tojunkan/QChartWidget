#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QLineSeries.h"
#include "QBarSeries.h"
#include "QScatterSeries.h"
#include "QChartSurfaceSeries.h"
#include "QSphericalProjection3D.h"
#include "QPolarProjection.h"
#include "QCartesianProjection.h"
#include <QApplication>
#include <QtCore/qtestsupport_core.h>
#include <QOpenGLWidget>
#include <QTimer>
#include <QEventLoop>
#include <QDebug>
#include <functional>

#define CHECK(condition) do { if (!(condition)) { \
    qCritical() << "Failed at line" << __LINE__ << #condition; return 1; \
} } while (false)

class Coastline final : public QLineSeries {
public:
    mutable int translations = 0;
    void collectPrimitives(QChartSegment& out) const override {
        ++translations;
        QLineSeries::collectPrimitives(out);
    }
};

class PolarLayer final : public QChartLayer {
public:
    using QChartLayer::QChartLayer;
    bool acceptsProjection(const QChartAbstractProjection& p) const override {
        return dynamic_cast<const QPolarProjection*>(&p);
    }
};

// A custom Series can produce only text and invalidate itself while translating.
class Caption final : public QChartSeries {
public:
    mutable int translations = 0;
    std::function<void()> onFirst;
    int count() const override { return 1; }

protected:
    void collectPrimitives(QChartSegment& out) const override {
        QChartTextLabel label;
        label.text = name();
        label.color = QColor(Qt::red);
        label.numericAnchor = {0, 0, 0};
        out.labels.append(label);
        if (++translations == 1 && onFirst) onFirst();
    }
};

// Count actual paints before grabbing pixels (grab() itself can force a repaint).
class PaintCounter final : public QObject {
public:
    int paints = 0;
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::Paint) ++paints;
        return false;
    }
};

static void settle()
{
    QEventLoop loop;
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
}

static int coloredPixels(const QImage& image, bool red)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const auto c = image.pixelColor(x, y);
            const int diff = c.red() - c.blue();
            if (red ? diff > 50 : diff < -50) ++count;
        }
    return count;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const bool gl = app.arguments().contains("--gl");
    Coastline coast;
    coast.setLineWidth(3);
    coast.setColor(Qt::blue);
    // Synthetic longitude, latitude and radius.
    coast.setPoints({{-70, 15, 1}, {-30, 40, 1}, {10, 15, 1},
                     {25, -35, 1}, {50, -10, 1}, {80, 35, 1}});
    auto original = coast.snapshot();
    CHECK(original.prims.size() == 1 && coast.translations == 1);

    QChartWidget map;
    QChartWidget3D globe;
    map.resize(480, 320);
    globe.resize(400, 400);
    auto* flat = new QChartLayer(&map);
    auto* sphere = new QChartLayer3D(&globe);
    flat->camera()->setFitMode(ViewRectFitMode::Stretch);
    map.setLayer(flat);
    globe.setLayer(sphere);
    map.show();
    globe.show();
    settle();
    CHECK(map.layer() == flat && globe.layer() == sphere);
    CHECK(map.viewRect().isValid() && globe.viewCube().isValid());
    CHECK(!coloredPixels(map.grab().toImage(), false));
    CHECK(flat->fitToNumericBounds(QRectF(-100, -60, 200, 120)));
    CHECK(map.dataBounds() == map.viewRect());
    globe.setProjection3D(std::make_unique<QSphericalProjection3D>());
    globe.setViewCube(QCube({-1,-1,-1}, {1,1,1}));
    if (gl) globe.setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    CHECK(flat->addSeries(&coast) && flat->addSeries(&coast));
    CHECK(sphere->addSeries(&coast));
    CHECK(flat->seriesList().size() == 1 && !coast.parent());
    QBarSeries bars;
    QChartSurfaceSeries surface;
    CHECK(!sphere->addSeries(&bars) && !flat->addSeries(&surface));
    settle();
    auto* host = globe.findChild<QOpenGLWidget*>();
    CHECK(!gl || (host && host->isValid()));
    auto globeImage = [&] { return gl ? host->grabFramebuffer() : globe.grab().toImage(); };
    CHECK(coloredPixels(map.grab().toImage(), false) > 20);
    CHECK(coloredPixels(globeImage(), false) > 20);
    CHECK(coast.translations == 1);
    CHECK(coast.snapshot().prims.constData() == original.prims.constData());
    if (app.arguments().contains("--demo")) return app.exec();

    PaintCounter a, b;
    map.installEventFilter(&a);
    globe.installEventFilter(&b);
    coast.setColor(Qt::red);
    settle();
    CHECK(a.paints && b.paints);
    CHECK(coloredPixels(map.grab().toImage(), true) > 20);
    CHECK(coloredPixels(globeImage(), true) > 20);
    CHECK(original.prims.first().color == Qt::blue && coast.translations == 2);
    const auto box = globe.viewCube();
    map.panViewCartesian(1, 1);
    map.zoomViewCartesian(0, 0, 1.1, 1.1);
    settle();
    CHECK(box.min == globe.viewCube().min && box.max == globe.viewCube().max);
    CHECK(coast.translations == 2);

    const auto view = map.viewRect();
    auto* polar = new PolarLayer(&map);
    map.setLayer(polar);
    CHECK(map.layer() == flat);
    map.setProjection(std::make_unique<QPolarProjection>());
    map.setLayer(polar);
    settle();
    CHECK(map.layer() == polar && !flat->projection());
    const auto* accepted = map.projection();
    map.setProjection(std::make_unique<QCartesianProjection>());
    CHECK(map.projection() == accepted && polar->projection() == accepted);
    map.unsetLayer();
    map.setProjection(std::make_unique<QCartesianProjection>());
    map.setLayer(flat);
    settle();
    CHECK(map.viewRect() == view);

    flat->removeSeries(&coast);
    CHECK(sphere->seriesList().contains(&coast));
    bars.append(-30, 20, 30, -20);
    CHECK(flat->addSeries(&bars));
    CHECK(coloredPixels(map.grab().toImage(), false) > 20);
    flat->clearSeries();
    CHECK(!coloredPixels(map.grab().toImage(), false));
    auto* points = new QScatterSeries;
    points->append(0, 0);
    CHECK(flat->addSeries(points) && sphere->addSeries(points));
    auto held = points->snapshot();
    delete points;
    CHECK(!held.owner && held.prims.size() == 1);
    CHECK(flat->seriesList().isEmpty() && sphere->seriesList().size() == 1);

    Caption caption;
    caption.setName("first");
    auto* pending = new QLineSeries;
    caption.onFirst = [&] {
        flat->clearSeries(); // a structural edit during collection must be refused
        delete pending;      // external destruction cannot be refused
        caption.setName("second");
    };
    CHECK(flat->addSeries(&caption) && flat->addSeries(pending));
    CHECK(QTest::qWaitFor([&] { return caption.translations >= 2; }, 5000));
    CHECK(flat->seriesList().size() == 1);
    CHECK(caption.translations == 2);
    CHECK(caption.snapshot().labels.first().text == "second");
    CHECK(coloredPixels(map.grab().toImage(), true) > 5);
    caption.setVisible(false);
    CHECK(!coloredPixels(map.grab().toImage(), true));
    flat->clearSeries();
    {
        QChartWidget transient;
        auto* other = new QChartLayer(&transient);
        CHECK(other->addSeries(&coast));
        transient.setLayer(other);
    }
    coast.setColor(Qt::blue);
    settle();
    CHECK(coloredPixels(globeImage(), false) > 20);
    delete sphere;
    CHECK(!globe.layer());
    settle();
    qInfo() << "Shared pipeline passed:" << (gl ? "CPU + GL" : "CPU + CPU");
}
