// Artifacts.h —— 测试支撑：产物与临时目录
// 产物一律写 build 目录，不污染源码树。
#pragma once

#include <QString>

namespace qchart_test {

/// applicationDirPath()/test_artifacts/<name>；目录自动创建。
/// name 只取 basename，防止路径穿越。
QString artifactPath(const QString& name);

/// applicationDirPath()/test_temp；目录自动创建（不依赖系统 %TEMP% 权限）。
QString tempDir();

} // namespace qchart_test
