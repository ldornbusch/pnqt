#pragma once

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QtGlobal>

// Tests must never touch the user's real settings: when a test binary is
// started directly (not through ctest, which sets PNQT_CONFIG_DIR), it gets
// a throwaway config dir. Runs before main(), so before Settings is used.
namespace {
struct TestConfigGuard {
    TestConfigGuard()
    {
        if (qEnvironmentVariableIsEmpty("PNQT_CONFIG_DIR"))
            qputenv("PNQT_CONFIG_DIR", (QDir::tempPath() + QStringLiteral("/pnqt-test-config")).toUtf8());
    }
};
const TestConfigGuard testConfigGuard;

// "/a/b.txt" as the program sees it: unchanged on Linux, with the current
// drive ("D:/a/b.txt") on Windows.
[[maybe_unused]] inline QString absPath(const char *path)
{
    return QFileInfo(QString::fromLatin1(path)).absoluteFilePath();
}
} // namespace
