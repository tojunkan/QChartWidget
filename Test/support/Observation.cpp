// Observation.cpp —— 测试 support：日志捕获 / GL 批次日志解析
#include "Observation.h"

#include <QMutex>
#include <QMutexLocker>

namespace qchart_test {

QtMessageHandler LogCapture::s_previous = nullptr;
QVector<QString> LogCapture::s_lines;
int LogCapture::s_refCount = 0;
static QMutex s_logMutex;

LogCapture::LogCapture()
{
    QMutexLocker locker(&s_logMutex);
    if (s_refCount == 0) {
        s_lines.clear();
        s_previous = qInstallMessageHandler(&LogCapture::messageHandler);
    }
    ++s_refCount;
}

LogCapture::~LogCapture()
{
    QMutexLocker locker(&s_logMutex);
    if (s_refCount > 0) --s_refCount;
    if (s_refCount == 0) {
        qInstallMessageHandler(s_previous);
        s_previous = nullptr;
        s_lines.clear();
    }
}

QStringList LogCapture::lines() const
{
    QMutexLocker locker(&s_logMutex);
    return QStringList(s_lines.begin(), s_lines.end());
}

void LogCapture::clear()
{
    QMutexLocker locker(&s_logMutex);
    s_lines.clear();
}

bool LogCapture::contains(const QString& text) const
{
    QMutexLocker locker(&s_logMutex);
    for (const QString& line : s_lines)
        if (line.contains(text)) return true;
    return false;
}

int LogCapture::count() const
{
    QMutexLocker locker(&s_logMutex);
    return s_lines.size();
}

void LogCapture::messageHandler(QtMsgType type, const QMessageLogContext& context,
                                const QString& message)
{
    QtMessageHandler previous = nullptr;
    {
        QMutexLocker locker(&s_logMutex);
        s_lines.append(message);
        previous = s_previous;
    }
    // 锁外链回原 handler：避免原 handler 再次日志时死锁。
    if (previous)
        previous(type, context, message);
}

QVector<BatchLogEntry> parseBatchLogs(const QStringList& lines)
{
    QVector<BatchLogEntry> out;
    for (const QString& line : lines) {
        if (!line.contains(QStringLiteral("[BATCH]"))) continue;

        BatchLogEntry entry;
        bool okKind = false, okPrim = false, okVerts = false, okPrims = false;
        const QStringList tokens = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const QString& token : tokens) {
            if (token.startsWith(QStringLiteral("kind="))) {
                entry.kind = token.mid(5).toInt(&okKind);
            } else if (token.startsWith(QStringLiteral("primitive="))) {
                QString value = token.mid(10);
                if (value.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive))
                    value = value.mid(2);
                bool ok = false;
                entry.primitive = value.toUInt(&ok, 16);
                okPrim = ok;
            } else if (token.startsWith(QStringLiteral("verts="))) {
                entry.verts = token.mid(6).toInt(&okVerts);
            } else if (token.startsWith(QStringLiteral("idx="))) {
                entry.idx = token.mid(4).toInt();
            } else if (token.startsWith(QStringLiteral("transl="))) {
                entry.translucent = (token.mid(7).toInt() != 0);
            } else if (token.startsWith(QStringLiteral("lineWidth="))) {
                entry.lineWidth = token.mid(10).toFloat();
            } else if (token.startsWith(QStringLiteral("prims="))) {
                entry.prims = token.mid(6).toInt(&okPrims);
            }
        }
        if (okKind && okPrim && okVerts && okPrims)
            out.append(entry);
    }
    return out;
}

QStringList dirtyLogLines(const QStringList& lines)
{
    QStringList out;
    for (const QString& line : lines)
        if (line.contains(QStringLiteral("[dirty]")))
            out.append(line);
    return out;
}

} // namespace qchart_test
