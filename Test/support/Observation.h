// Observation.h —— 测试 support：日志捕获 / GL 批次日志解析
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

namespace qchart_test {

/// 捕获 qDebug/qWarning 等消息；析构恢复原 handler，并链回原 handler 保证测试输出不丢。
/// 单实例/多实例均可（引用计数），但同一时刻只保留一份捕获缓冲。
class LogCapture
{
public:
    LogCapture();
    ~LogCapture();

    LogCapture(const LogCapture&) = delete;
    LogCapture& operator=(const LogCapture&) = delete;

    QStringList lines() const;
    void clear();
    bool contains(const QString& text) const;
    int count() const;

private:
    static void messageHandler(QtMsgType type, const QMessageLogContext& context,
                               const QString& message);

    static QtMessageHandler s_previous;
    static QVector<QString> s_lines;
    static int s_refCount;
};

/// QCHART_GL_DEBUG=1 时 QOpenGLChartRenderer 输出的每批次日志：
/// [BATCH] kind=1 primitive=0x4 verts=6 idx=0 transl=0 lineWidth=1 prims=1
struct BatchLogEntry {
    int kind = -1;
    quint32 primitive = 0;
    int verts = 0;
    int idx = 0;
    bool translucent = false;
    float lineWidth = 0.0f;
    int prims = 0;
};

/// 解析 [BATCH] 行；坏行忽略。
QVector<BatchLogEntry> parseBatchLogs(const QStringList& lines);

/// 只保留包含 "[dirty]" 的行。
QStringList dirtyLogLines(const QStringList& lines);

} // namespace qchart_test
