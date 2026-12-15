#include "QChartWidget.h"
#include "QChartWidget3D.h"
#include "QChartSurfaceSeries.h"
#include "QLineSeries.h"
#include "QSphericalProjection3D.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QOpenGLWidget>
#include <QRegularExpression>
#include <QScreen>
#include <QTimer>
#include <QTextStream>
#include <QtMath>
#include <cmath>

namespace {
// Latitude points up (+Y) in the orbit camera. Signed longitude is shared
// with the flat map, including in the GL numeric clipping bounds.
class Earth final : public QSphericalProjection3D {
public:
    QVector3D toCartesian(qreal lon, qreal lat, qreal radius) const override {
        const auto p = QSphericalProjection3D::toCartesian(lon, lat, radius);
        return {p.y(), p.z(), p.x()};
    }
    QVector3D fromCartesian(const QVector3D& p) const override {
        auto geo = QSphericalProjection3D::fromCartesian({p.z(), p.x(), p.y()});
        if (geo.x() > 180) geo.setX(geo.x() - 360);
        return geo;
    }
    QCube computeDataBounds(const QCube& box) const override {
        if (!box.isValid()) return {};
        auto extent = [](const QVector3D& p) { return QVector3D(p.z(), p.x(), p.y()); };
        auto b = QSphericalProjection3D::computeDataBounds({extent(box.min), extent(box.max)});
        // A single interval cannot represent a view straddling the antimeridian.
        b.min.setX(-180);
        b.max.setX(180);
        return b;
    }
    QString glslToCartesian() const override {
        return "(" + QSphericalProjection3D::glslToCartesian() + ").yzx";
    }
    QString glslFromCartesian() const override {
        return "vec3(degrees(atan(cart.x,cart.z)), degrees(asin(clamp(cart.y / max(length(cart),1e-8),-1.,1.))), length(cart))";
    }
};

struct Shore {
    QVector<QVector3D> points;
    int records = 0, vertices = 0, splits = 0;
    void gap() {
        if (!points.isEmpty()) points.append({float(qQNaN()), float(qQNaN()), 1});
    }
    void append(double lon, double lat) {
        const float x = float(std::remainder(lon, 360.0));
        if (!points.isEmpty() && qIsFinite(points.last().x())) {
            const auto prev = points.last();
            const float dx = x - prev.x();
            if (qAbs(dx) > 180) {
                const float edge = dx > 0 ? -180 : 180;
                const float delta = dx + 2 * edge;
                const float t = delta == 0 ? 0 : (edge - prev.x()) / delta;
                const float y = prev.y() + t * (lat - prev.y());
                points.append({edge, y, 1});
                gap();
                points.append({-edge, y, 1});
                ++splits;
            }
        }
        points.append({x, float(lat), 1});
        ++vertices;
    }

    bool read(const QDir& dir, const QString& part) {
        QFile f(dir.filePath("GSHHS_c_" + part + ".txt"));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCritical() << f.fileName() << f.errorString();
            return false;
        }
        const QRegularExpression sizePattern(R"(\bN\s*=\s*(\d+))");
        int remaining = 0, line = 0;
        auto error = [&] {
            qCritical() << "Invalid GSHHS record:" << f.fileName() << "line" << line << "remaining" << remaining;
            return false;
        };
        while (!f.atEnd()) {
            const auto row = f.readLine().simplified();
            ++line;
            if (row.isEmpty() || row.startsWith('#')) continue;
            if (row.startsWith('>')) {
                if (remaining != 0) return error();
                remaining = sizePattern.match(QString::fromLatin1(row)).captured(1).toInt();
                if (remaining < 2) return error();
                ++records;
                gap();
                continue;
            }
            const auto fields = row.split(' ');
            if (remaining <= 0 || fields.size() != 2) return error();
            bool okX, okY;
            const double lon = fields[0].toDouble(&okX), lat = fields[1].toDouble(&okY);
            if (!okX || !okY || !qIsFinite(lon) || !qIsFinite(lat) || qAbs(lat) > 90) return error();
            append(lon, lat);
            --remaining;
        }
        return remaining == 0 || error();
    }
};

int countInk(const QImage& im) {
    int ink = 0;
    for (int y = 0; y < im.height(); ++y)
        for (int x = 0; x < im.width(); ++x)
            if (im.pixelColor(x, y).red() < 120) ++ink;
    return ink;
}
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QCommandLineParser args;
    args.addHelpOption();
    args.addPositionalArgument("directory", "Directory of original GSHHS_c_*.txt files");
    args.addOption({"inland", "Include levels 2-4"});
    args.addOption({"grounding", "Use Antarctica_G instead of Antarctica"});
    args.addOption({"capture", "Write map.png and globe.png then exit", "directory"});
    args.process(app);
    if (args.positionalArguments().size() != 1) args.showHelp(2);
    const QDir data(args.positionalArguments().first());
    QStringList parts{"Africa", "Eurasia", "Australia", "NAmerica", "SAmerica",
                      args.isSet("grounding") ? "Antarctica_G" : "Antarctica", "Level_1"};
    if (args.isSet("inland")) parts << "Level_2" << "Level_3" << "Level_4";
    Shore shore;
    for (const auto& part : parts) if (!shore.read(data, part)) return 2;
    QLineSeries coast("GSHHS");
    coast.setPoints(shore.points);
    coast.setColor(QColor("#005969"));
    coast.setLineWidth(1.4);
    const auto source = coast.snapshot();
    qInfo() << shore.records << "records," << shore.vertices << "input vertices,"
            << shore.splits << "seam splits," << source.prims.size() << "paths";
    for (const auto& path : source.prims)
        for (int i = 1; i < path.numVerts.size(); ++i)
            if (qAbs(path.numVerts[i].x() - path.numVerts[i-1].x()) > 180) return 3;

    QChartSurfaceSeries ocean;
    ocean.setColor(QColor("#d9edf4"));
    QVector<QVector3D> grid;
    for (int lat = -90; lat <= 90; lat += 5)
        for (int lon = -180; lon <= 180; lon += 5)
            grid.append({float(lon), float(lat), 0.998f});
    ocean.setGrid(37, 73, grid);

    QChartWidget map;
    QChartWidget3D globe;
    auto* flat = new QChartLayer(&map);
    auto* sphere = new QChartLayer3D(&globe);
    map.setLayer(flat);
    globe.setProjection3D(std::make_unique<Earth>());
    globe.setLayer(sphere);
    if (!flat->addSeries(&coast) || !sphere->addSeries(&ocean) || !sphere->addSeries(&coast)) return 3;
    flat->camera()->setFitMode(ViewRectFitMode::Expand);
    flat->fitToNumericBounds({-180, -90, 360, 180});
    globe.setRenderBackend(QChartAbstractWidget::RenderBackend::OpenGL);
    globe.setViewCube({{-0.63f,-0.63f,-0.63f}, {0.63f,0.63f,0.63f}});
    globe.camera3D()->setYaw(32);
    globe.camera3D()->setPitch(-20);

    const auto screen = app.primaryScreen()->availableGeometry();
    const int side = args.isSet("capture") ? 760 : qMin(screen.height()-100, (screen.width()-80)/3);
    map.resize(side*2 + 40, side+40);
    globe.resize(side+40, side+40);
    map.move(screen.topLeft());
    globe.move(screen.topRight() - QPoint(globe.width(), 0));
    map.setWindowTitle("GSHHS  |  Longitude / Latitude  |  QPainter");
    globe.setWindowTitle("GSHHS  |  Earth  |  OpenGL");
    map.show();
    globe.show();
    if (args.isSet("capture")) QTimer::singleShot(500, &app, [&] {
        const QDir out(args.value("capture"));
        auto* host = globe.findChild<QOpenGLWidget*>();
        if (!host || !host->isValid() || !out.mkpath(".")) { app.exit(4); return; }
        const auto plane = map.grab().toImage();
        const auto ball = host->grabFramebuffer();
        const int a = countInk(plane), b = countInk(ball);
        qInfo() << "Ink pixels:" << a << b;
        QFile stats(out.filePath("summary.txt"));
        if (!stats.open(QIODevice::WriteOnly | QIODevice::Text)) { app.exit(4); return; }
        QTextStream(&stats) << "records=" << shore.records << " vertices=" << shore.vertices
                            << " splits=" << shore.splits << " paths=" << source.prims.size()
                            << " mapInk=" << a << " globeInk=" << b << '\n';
        const bool saved = plane.save(out.filePath("map.png")) && ball.save(out.filePath("globe.png"));
        app.exit(saved && a > 200 && b > 200 && coast.snapshot().prims.constData() == source.prims.constData() ? 0 : 5);
    });
    return app.exec();
}
