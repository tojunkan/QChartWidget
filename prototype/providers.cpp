#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QLineSeries.h"
#include "QBarSeries.h"
#include "QLineSeries.h"
#include "QPolarProjection.h"
#include <QApplication>

#define CHECK(expr) do { if (!(expr)) { qCritical() << __LINE__ << #expr; return 1; } } while (false)
using Points = QVector<QVector3D>;

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QChartWidget chart;
    auto* a = new QChartLayer(&chart);
    auto* b = new QChartLayer(&chart);
    const auto* active = &chart;
    const auto* fixed = a;
    a->setViewRect({-1, -2, 3, 4});
    b->setViewRect({-5, -6, 7, 8});
    CHECK(!active->viewRect().isValid() && !fixed->dataBounds().isValid());
    CHECK(fixed->viewRect() == a->viewRect() && !fixed->projection());
    chart.show();
    app.processEvents();
    int changes = 0;
    QObject::connect(active, &QChartAbstractWidget::dataBoundsChanged, &chart, [&] { ++changes; });
    chart.setLayer(a);
    chart.repaint();
    CHECK(changes == 1 && active->dataBounds() == fixed->dataBounds());
    QLineSeries dependent;
    int reads = 0;
    dependent.setDataProvider([&] {
        ++reads;
        const auto r = fixed->dataBounds();
        if (!r.isValid()) return Points{};
        return Points{QVector3D(r.topLeft()), QVector3D(r.bottomRight())};
    }, fixed);
    QObject::connect(fixed, &QChartAbstractLayer::dataBoundsChanged,
                     &dependent, &QLineSeries::invalidateData);
    CHECK(a->addSeries(&dependent) && b->addSeries(&dependent));
    CHECK(reads == 0 && dependent.count() == 2 && reads == 1);
    CHECK(dependent.snapshot().prims.size() == 1 && reads == 1);
    chart.setLayer(b);
    chart.repaint();
    CHECK(changes == 2 && active->viewRect() == b->viewRect());
    CHECK(!fixed->projection() && !fixed->plotArea().isValid());
    CHECK(dependent.snapshot().prims.isEmpty() && reads == 2);
    a->setViewRect({-2, -2, 4, 4});
    b->setViewRect({-3, -3, 6, 6});
    chart.repaint();
    CHECK(changes == 3 && !dependent.count() && reads == 2);
    chart.setLayer(a);
    chart.repaint();
    CHECK(dependent.count() == 2 && reads == 3);
    chart.setProjection(std::make_unique<QPolarProjection>());
    chart.repaint();
    CHECK(fixed->projection() == chart.projection() && fixed->dataBounds() == a->dataBounds());
    dependent.snapshot();
    CHECK(reads == 4 && changes == 5);
    chart.unsetLayer();
    chart.repaint();
    CHECK(!active->dataBounds().isValid() && dependent.count() == 0);
    chart.setLayer(a);
    chart.repaint();
    delete a;
    chart.repaint();
    CHECK(!active->dataBounds().isValid() && !dependent.hasDataProvider());
    CHECK(dependent.snapshot().prims.isEmpty() && changes == 8);

    QChartWidget3D globe;
    auto* sphere = new QChartLayer3D(&globe);
    globe.setLayer(sphere);
    sphere->setViewCube(QCube({-2,-2,-2}, {2,2,2}));
    globe.show();
    app.processEvents();
    globe.repaint();
    CHECK(globe.viewCube() == sphere->viewCube());
    CHECK(!globe.configuration().camera->viewRect);
    CHECK(sphere->numericCube() == sphere->dataBounds());
    QLineSeries edge;
    edge.setDataProvider([p = sphere] {
        auto box = p->numericCube();
        return Points{box.min, box.max};
    }, sphere);
    CHECK(edge.snapshot().prims.size() == 1 && edge.at(1) == sphere->dataBounds().max);
    QBarSeries bars;
    bars.setDataProvider([] { return QVector<QRectF>{{0,0,1,1}, {1,0,1,2}}; });
    CHECK(bars.snapshot().prims.size() == 2);
    bars.clear();
    CHECK(!bars.hasDataProvider() && bars.snapshot().prims.isEmpty());

    QLineSeries line;
    int calls = 0;
    line.setDataProvider([&] {
        if (++calls == 1) {
            line.invalidateData();
            line.snapshot(); // no recursive fetch
        }
        return Points{{0,0,0}, {float(calls),0,0}};
    });
    CHECK(line.snapshot().prims.first().numVerts.last().x() == 1 && calls == 1);
    CHECK(line.snapshot().prims.first().numVerts.last().x() == 2 && calls == 2);
    line.setColor(Qt::green);
    CHECK(line.snapshot().prims.first().color == Qt::green && calls == 2);
    line.invalidateData();
    line.invalidateData();
    CHECK(line.count() == 2 && calls == 3);
    line.append(10, 20);
    CHECK(line.count() == 2);
    line.setDataProvider([&] {
        line.setPoints({{9,8,7}});
        return Points{{0,0,0}};
    });
    CHECK(line.points().first().x() == 9 && !line.hasDataProvider());
    auto* old = new QObject;
    line.setDataProvider([] { return Points{}; }, old);
    line.setDataProvider([] { return Points{{1,2,3}}; });
    delete old;
    CHECK(line.count() == 1);
    auto* temporary = new QLineSeries;
    temporary->setDataProvider([temporary] { delete temporary; return Points{}; });
    CHECK(!temporary->snapshot().owner);
    qInfo() << "Provider and parameter checks passed";
}
