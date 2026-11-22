// GL.h —— 测试 support：GL 观察工具（上下文 / FBO / 探针程序 / GL host）
// 只观察，不读私有 m_batches/VBO 字节；上传内容用 QCHART_GL_DEBUG 日志 + parseBatchLogs。
#pragma once

#include <QColor>
#include <QImage>
#include <QOpenGLContext>
#include <QOpenGLFunctions_4_3_Core>
#include <QOffscreenSurface>
#include <QPoint>
#include <QSize>
#include <QString>
#include <memory>

class QChartAbstractWidget;
class QOpenGLFramebufferObject;
class QOpenGLShaderProgram;
class QOpenGLWidget;

namespace qchart_test {

QString glPlatformInfo();
bool canCreateGLContext(QString* error = nullptr);
bool hasRealGL();

/// 离屏 GL 上下文（QChartGL::surfaceFormat()，4.3 Core）。
/// create() 成功后上下文保持 current；析构/显式 doneCurrent 释放。
class OffscreenGLContext
{
public:
    OffscreenGLContext();
    ~OffscreenGLContext();

    OffscreenGLContext(const OffscreenGLContext&) = delete;
    OffscreenGLContext& operator=(const OffscreenGLContext&) = delete;

    bool create(QString* error = nullptr);
    bool makeCurrent();
    void doneCurrent();
    bool isValid() const { return m_created; }

    QOpenGLContext* context() { return &m_context; }
    QOpenGLFunctions_4_3_Core* funcs();

    QString info() const;

private:
    QOffscreenSurface m_surface;
    QOpenGLContext m_context;
    QOpenGLFunctions_4_3_Core* m_funcs = nullptr;
    bool m_created = false;
};

/// FBO 包装：readImage 返回 DPR=1 的 raw device image；readPixel 收左上 origin 的 device 坐标。
class Fbo
{
public:
    Fbo();
    ~Fbo();

    Fbo(const Fbo&) = delete;
    Fbo& operator=(const Fbo&) = delete;

    bool create(const QSize& size, bool depth = true);
    bool bind();
    void release();
    QSize size() const { return m_size; }

    QImage readImage();
    QColor readPixel(const QPoint& deviceTopLeft);

private:
    std::unique_ptr<QOpenGLFramebufferObject> m_fbo;
    QSize m_size;
};

/// 编译/链接探针 shader；不实现产品 shader 缓存。
class GlProgramProbe
{
public:
    GlProgramProbe();
    ~GlProgramProbe();

    GlProgramProbe(const GlProgramProbe&) = delete;
    GlProgramProbe& operator=(const GlProgramProbe&) = delete;

    bool compile(const QString& vertexSource, const QString& fragmentSource,
                 QString* log = nullptr);
    bool isLinked() const;
    QOpenGLShaderProgram* program() const { return m_program.get(); }

private:
    std::unique_ptr<QOpenGLShaderProgram> m_program;
};

/// widget↔GL host 观察 harness：用 QChartAbstractWidget::glHostWidget()，不猜类型。
class GlHostProbe
{
public:
    explicit GlHostProbe(QChartAbstractWidget* widget);

    QOpenGLWidget* host() const;
    bool waitReady(int timeoutMs = 2000);
    bool makeCurrent();
    void doneCurrent();
    QImage grabFramebuffer();
    QSize fboSize() const;
    qreal dpr() const;

private:
    QChartAbstractWidget* m_widget = nullptr;
};

bool glNoError(const char* where, QString* error = nullptr);
QString glErrorString();

} // namespace qchart_test
