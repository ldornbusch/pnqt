#pragma once

#include <QDir>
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
} // namespace
