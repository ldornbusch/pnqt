#pragma once

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QtGlobal>

// Tests must never touch the user's real settings, and must not see what an
// earlier run left behind: every test process gets a new, empty config
// folder (also under ctest), removed again when the process ends. Runs
// before main(), so before Settings is used.
namespace {
struct TestConfigGuard {
    TestConfigGuard()
    {
        m_dir.setAutoRemove(true);
        qputenv("PNQT_CONFIG_DIR", m_dir.path().toUtf8());
    }
    QTemporaryDir m_dir{QDir::tempPath() + QStringLiteral("/pnqt-test-XXXXXX")};
};
const TestConfigGuard testConfigGuard;

// "/a/b.txt" as the program sees it: unchanged on Linux, with the current
// drive ("D:/a/b.txt") on Windows.
[[maybe_unused]] inline QString absPath(const char *path)
{
    return QFileInfo(QString::fromLatin1(path)).absoluteFilePath();
}
} // namespace
