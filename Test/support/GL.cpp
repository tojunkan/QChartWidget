// GL.cpp —— 测试 support：GL 观察工具
#include "WidgetAccess.h"
#include "GL.h"
#include "Events.h"

#include "QChartAbstractWidget.h"
#include "QChartGL.h"

#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLVersionFunctionsFactory>
#include <QOpenGLWidget>
#include <QtMath>

namespace qchart_test {

namespace {

QString glErrorName(GLenum error)
{
    switch (error) {
    case GL_NO_ERROR: return QStringLiteral("GL_NO_ERROR");
    case GL_INVALID_ENUM: return QStringLiteral("GL_INVALID_ENUM");
    case GL_INVALID_VALUE: return QStringLiteral("GL_INVALID_VALUE");
    case GL_INVALID_OPERATION: return QStringLiteral("GL_INVALID_OPERATION");
    case GL_INVALID_FRAMEBUFFER_OPERATION: return QStringLiteral("GL_INVALID_FRAMEBUFFER_OPERATION");
    case GL_OUT_OF_MEMORY: return QStringLiteral("GL_OUT_OF_MEMORY");
    default: return QStringLiteral("GL error 0x%1").arg(quint32(error), 0, 16);
    }
}

QString formatString(const QSurfaceFormat& format)
{
    const QString profile = (format.profile() == QSurfaceFormat::CoreProfile)
        ? QStringLiteral("Core")
        : (format.profile() == QSurfaceFormat::CompatibilityProfile
               ? QStringLiteral("Compatibility")
               : QStringLiteral("NoProfile"));
    return QStringLiteral("%1.%2 %3 depth=%4 samples=%5")
        .arg(format.majorVersion())
        .arg(format.minorVersion())
        .arg(profile)
        .arg(format.depthBufferSize())
        .arg(format.samples());
}

} // namespace

QString glPlatformInfo()
{
    QOpenGLContext* context = QOpenGLContext::currentContext();
    if (!context)
        return QStringLiteral("no current GL context");

    QOpenGLFunctions functions(context);
    functions.initializeOpenGLFunctions();

    const auto stringOf = [&functions](GLenum name) -> QString {
        const GLubyte* value = functions.glGetString(name);
        return value ? QString::fromLatin1(reinterpret_cast<const char*>(value))
                     : QStringLiteral("<null>");
    };

    return QStringLiteral("vendor=%1 | renderer=%2 | version=%3 | format=%4")
        .arg(stringOf(GL_VENDOR), stringOf(GL_RENDERER), stringOf(GL_VERSION),
             formatString(context->format()));
}

bool canCreateGLContext(QString* error)
{
    OffscreenGLContext context;
    QString reason;
    if (!context.create(&reason)) {
        if (error) *error = reason;
        return false;
    }
    context.doneCurrent();
    return true;
}

bool hasRealGL()
{
    return canCreateGLContext(nullptr);
}

OffscreenGLContext::OffscreenGLContext() = default;

OffscreenGLContext::~OffscreenGLContext()
{
    if (m_created)
        m_context.doneCurrent();
    m_funcs = nullptr;
    m_created = false;
}

bool OffscreenGLContext::create(QString* error)
{
    if (m_created) return true;

    const QSurfaceFormat format = QChartGL::surfaceFormat();
    m_surface.setFormat(format);
    m_surface.create();
    if (!m_surface.isValid()) {
        if (error) *error = QStringLiteral("QOffscreenSurface::create failed");
        return false;
    }

    m_context.setFormat(format);
    if (!m_context.create()) {
        if (error) *error = QStringLiteral("QOpenGLContext::create failed");
        return false;
    }
    if (!m_context.makeCurrent(&m_surface)) {
        if (error) *error = QStringLiteral("QOpenGLContext::makeCurrent failed");
        return false;
    }

    const QSurfaceFormat actual = m_context.format();
    if (actual.majorVersion() < 4
        || (actual.majorVersion() == 4 && actual.minorVersion() < 3)) {
        if (error) {
            *error = QStringLiteral("GL context is %1.%2, need >= 4.3")
                         .arg(actual.majorVersion()).arg(actual.minorVersion());
        }
        m_context.doneCurrent();
        return false;
    }

    m_funcs = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_3_Core>(&m_context);
    if (!m_funcs) {
        if (error) *error = QStringLiteral("QOpenGLFunctions_4_3_Core unavailable");
        m_context.doneCurrent();
        return false;
    }

    m_created = true;
    return true;
}

bool OffscreenGLContext::makeCurrent()
{
    if (!m_created) return false;
    return m_context.makeCurrent(&m_surface);
}

void OffscreenGLContext::doneCurrent()
{
    m_context.doneCurrent();
}

QOpenGLFunctions_4_3_Core* OffscreenGLContext::funcs()
{
    if (!m_funcs && QOpenGLContext::currentContext() == &m_context) {
        m_funcs = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_3_Core>(&m_context);
    }
    return m_funcs;
}

QString OffscreenGLContext::info() const
{
    if (QOpenGLContext::currentContext() == &m_context)
        return glPlatformInfo();
    return QStringLiteral("context not current | format=%1")
        .arg(formatString(m_context.format()));
}

Fbo::Fbo() = default;
Fbo::~Fbo() = default;

bool Fbo::create(const QSize& size, bool depth)
{
    if (size.isEmpty()) return false;
    QOpenGLFramebufferObjectFormat format;
    format.setSamples(0);
    if (depth)
        format.setAttachment(QOpenGLFramebufferObject::Depth);

    m_fbo = std::make_unique<QOpenGLFramebufferObject>(size, format);
    if (!m_fbo->isValid()) {
        m_fbo.reset();
        m_size = QSize();
        return false;
    }
    m_size = size;
    return true;
}

bool Fbo::bind()
{
    return m_fbo && m_fbo->bind();
}

void Fbo::release()
{
    if (m_fbo) m_fbo->release();
}

QImage Fbo::readImage()
{
    if (!m_fbo) return QImage();
    QImage image = m_fbo->toImage();
    image.setDevicePixelRatio(1.0);   // raw device image，不替调用方猜 DPR
    return image;
}

QColor Fbo::readPixel(const QPoint& deviceTopLeft)
{
    if (!m_fbo || m_size.isEmpty()) return QColor();
    QOpenGLContext* context = QOpenGLContext::currentContext();
    if (!context) return QColor();
    if (!m_fbo->bind()) return QColor();

    QOpenGLFunctions functions(context);
    functions.initializeOpenGLFunctions();

    unsigned char pixel[4] = {0, 0, 0, 0};
    const int glY = m_size.height() - 1 - deviceTopLeft.y();
    functions.glReadPixels(deviceTopLeft.x(), glY, 1, 1,
                           GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    m_fbo->release();
    return QColor(pixel[0], pixel[1], pixel[2], pixel[3]);
}

GlProgramProbe::GlProgramProbe() = default;
GlProgramProbe::~GlProgramProbe() = default;

bool GlProgramProbe::compile(const QString& vertexSource, const QString& fragmentSource,
                             QString* log)
{
    m_program = std::make_unique<QOpenGLShaderProgram>();
    if (!m_program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertexSource.toUtf8())) {
        if (log) *log = m_program->log();
        return false;
    }
    if (!m_program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentSource.toUtf8())) {
        if (log) *log = m_program->log();
        return false;
    }
    if (!m_program->link()) {
        if (log) *log = m_program->log();
        return false;
    }
    return m_program->isLinked();
}

bool GlProgramProbe::isLinked() const
{
    return m_program && m_program->isLinked();
}

GlHostProbe::GlHostProbe(QChartAbstractWidget* widget)
    : m_widget(widget)
{
}

QOpenGLWidget* GlHostProbe::host() const
{
    return m_widget ? qobject_cast<QOpenGLWidget*>(qchart_test::WidgetAccess::glHostWidget(*m_widget)) : nullptr;
}

bool GlHostProbe::waitReady(int timeoutMs)
{
    return waitFor([this]() {
        QOpenGLWidget* widget = host();
        return widget && widget->context() && widget->context()->isValid();
    }, timeoutMs);
}

bool GlHostProbe::makeCurrent()
{
    QOpenGLWidget* widget = host();
    if (!widget) return false;
    widget->makeCurrent();
    return QOpenGLContext::currentContext() != nullptr;
}

void GlHostProbe::doneCurrent()
{
    if (QOpenGLWidget* widget = host())
        widget->doneCurrent();
}

QImage GlHostProbe::grabFramebuffer()
{
    QOpenGLWidget* widget = host();
    return widget ? widget->grabFramebuffer() : QImage();
}

QSize GlHostProbe::fboSize() const
{
    QOpenGLWidget* widget = host();
    if (!widget) return QSize();
    const qreal dpr = widget->devicePixelRatioF();
    return QSize(qRound(widget->width() * dpr), qRound(widget->height() * dpr));
}

qreal GlHostProbe::dpr() const
{
    QOpenGLWidget* widget = host();
    return widget ? widget->devicePixelRatioF() : 1.0;
}

bool glNoError(const char* where, QString* error)
{
    QOpenGLContext* context = QOpenGLContext::currentContext();
    if (!context) {
        if (error) *error = QStringLiteral("no current GL context");
        return false;
    }

    QOpenGLFunctions functions(context);
    functions.initializeOpenGLFunctions();

    const GLenum glError = functions.glGetError();
    if (glError == GL_NO_ERROR) return true;
    if (error) {
        *error = QStringLiteral("%1: %2")
                     .arg(QString::fromLatin1(where ? where : "gl"), glErrorName(glError));
    }
    return false;
}

QString glErrorString()
{
    QOpenGLContext* context = QOpenGLContext::currentContext();
    if (!context) return QStringLiteral("no current GL context");

    QOpenGLFunctions functions(context);
    functions.initializeOpenGLFunctions();

    const GLenum glError = functions.glGetError();
    return glError == GL_NO_ERROR ? QStringLiteral("no error") : glErrorName(glError);
}

} // namespace qchart_test
