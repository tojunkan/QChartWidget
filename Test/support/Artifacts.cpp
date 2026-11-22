// Artifacts.cpp —— 测试支撑：产物与临时目录
#include "Artifacts.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace qchart_test {

namespace {
QString ensureDir(const QString& path)
{
    QDir dir(path);
    if (!dir.exists())
        dir.mkpath(QStringLiteral("."));   // 用目录自身创建，避免不同根路径下的 mkpath 差异
    return path;
}
} // namespace

QString artifactPath(const QString& name)
{
    const QString dir = ensureDir(QDir(QCoreApplication::applicationDirPath())
                                      .filePath(QStringLiteral("test_artifacts")));
    QString base = QFileInfo(name).fileName();
    if (base.isEmpty()) base = QStringLiteral("artifact");
    return QDir(dir).filePath(base);
}

QString tempDir()
{
    // 统一落 build 目录：不依赖系统 %TEMP% 的写权限（沙箱/CI 下可能只允许 workspace 写）。
    return ensureDir(QDir(QCoreApplication::applicationDirPath())
                         .filePath(QStringLiteral("test_temp")));
}

} // namespace qchart_test
