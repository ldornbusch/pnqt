#include "app/CommandLine.h"
#include "app/Translation.h"
#include "app/FileAssociations.h"
#include "app/MainWindow.h"
#include "session/SessionManager.h"
#include "session/SessionStore.h"
#include "app/SingleInstance.h"
#include "mcp/McpServer.h"
#include "settings/Settings.h"
#include "prefs/Registry.h"
#include "schemes/PnSchemeImport.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "pnqt_version.h"

#include <QApplication>
#include <QIcon>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QTimer>

#include <cstdio>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

// pnqt --reset: the settings folder is moved aside (not deleted), like
// PN's "clear user settings" for broken schemes or settings.
int resetSettings()
{
    const QString dir = Settings::configDir();
    const QString backup = dir + QStringLiteral(".bak-")
                           + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss"));
    if (!QDir().rename(dir, backup)) {
        fprintf(stderr, "pnqt: cannot move %s aside\n", qPrintable(QDir::toNativeSeparators(dir)));
        return 1;
    }
    fprintf(stdout, "pnqt: settings reset; the old ones are in %s\n", qPrintable(QDir::toNativeSeparators(backup)));
    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    // What needs no window is answered before the application object that
    // would connect to one (a server without a display, a build script):
    // --import-scheme, --mcp, --help, --version.
    if (CommandLine::mayNeedNoWindow(argc, argv)) {
        QCoreApplication app(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("pnqt"));
        QCoreApplication::setOrganizationName(QStringLiteral("pnqt"));
        Translation::install(&app);
        const CommandLine::Args args = CommandLine::parse(app.arguments().mid(1), QDir::currentPath());
        if (args.importScheme) {
            // pnqt --import-scheme FILE... [--output-dir DIR] [--force]
            QStringList files = args.importSchemes;
            for (const CommandLine::Open &o : args.files)
                files << o.file;
            SchemeRegistry::instance().load();   // built-in extensions for languages extmap.dat lacks
            return PnSchemeImport::run(files, args.outputDir, args.force);
        }
        if (args.mcp) {
            // Stdio bridge for AI clients that start the MCP server as a
            // program; it talks to the running editor (started if needed)
            // over its localhost HTTP endpoint.
            const int port = args.mcpPort > 0 ? args.mcpPort : Prefs::number(QStringLiteral("mcp.port"));
            return Mcp::runStdioBridge(quint16(port), QCoreApplication::applicationFilePath());
        }
        if (args.help || args.version) {
#ifdef Q_OS_WIN
            // A program for the desktop has no console of its own: write
            // to the one it was started from.
            if (AttachConsole(ATTACH_PARENT_PROCESS)) {
                freopen("CONOUT$", "w", stdout);
                fputc('\n', stdout);
            }
#endif
            if (args.help)
                fputs(qPrintable(CommandLine::usage()), stdout);
            else
                fprintf(stdout, "pnqt %s\n", PNQT_VERSION);
            fflush(stdout);
            return 0;
        }
        // "--help" was the value of another option: on to the window.
    }

    QElapsedTimer startup;
    startup.start();

    // Qt's own file dialogs everywhere: only they can carry PN's Encoding and
    // File Format choices (File > Open, Save As), and they look the same on
    // every platform.
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("pnqt"));
    QApplication::setApplicationDisplayName(QStringLiteral("Programmer's Notepad"));
    QApplication::setApplicationVersion(QStringLiteral(PNQT_VERSION));
    QApplication::setOrganizationName(QStringLiteral("pnqt"));
    // The application icon (data/icons): window title bars and the task bar;
    // on Wayland the compositor takes it from pn-qt.desktop.
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256})
        icon.addFile(QStringLiteral(":/icons/pnqt-%1.png").arg(size), QSize(size, size));
    QApplication::setWindowIcon(icon);
    // Our desktop entry (FileAssociations::installDesktopEntry): not
    // "pnqt.desktop", which distrobox writes for a box called pnqt.
    QGuiApplication::setDesktopFileName(QStringLiteral("pn-qt"));
    // Before anything translatable is created (options, commands, --help).
    Translation::install(&app);

    // PN's command line (app/CommandLine.h).
    const QStringList rawArgs = app.arguments().mid(1);
    const CommandLine::Args args = CommandLine::parse(rawArgs, QDir::currentPath());
    if (args.help) {
        fputs(qPrintable(CommandLine::usage()), stdout);
        return 0;
    }
    if (args.version) {
        fprintf(stdout, "pnqt %s\n", PNQT_VERSION);
        return 0;
    }
    for (const QString &e : args.errors)
        fprintf(stderr, "pnqt: %s\n", qPrintable(e));
    if (args.reset)
        return resetSettings();
    if (args.exit)
        return 0;

    // Single-instance mode: hand the files to the running window.
    SingleInstance instance;
    if (!args.allowMulti && !Prefs::flag(QStringLiteral("general.multipleInstances"))) {
        if (instance.sendToRunning(rawArgs, QDir::currentPath()))
            return 0;
        instance.listen();
    }

    SchemeRegistry &registry = SchemeRegistry::instance();
    registry.load();
    ThemeManager::instance().init();

    MainWindow window;
    QObject::connect(&instance, &SingleInstance::received, &window, &MainWindow::handleOtherInstance);
    // The session (docs/session-restore.md); command-line files open in addition.
    int restored = 0;
    if (args.noSession)
        window.session()->setName({});
    else if (args.newSession)
        window.session()->startEmpty(args.session.isEmpty() ? QStringLiteral("default") : args.session);
    else if (!args.session.isEmpty()) {
        if (!SessionStore::isValidName(args.session)) {
            std::fprintf(stderr, "pnqt: invalid session name: %s\n", qPrintable(args.session));
            window.session()->setName({});
        } else {
            restored = window.session()->start(args.session);
            if (window.session()->name().isEmpty())
                std::fprintf(stderr, "pnqt: session %s is open in another PN-Qt; running without a session\n",
                             qPrintable(args.session));
        }
    } else
        restored = window.restoreSession();   // Options > General > Session
    if (!args.files.isEmpty())
        window.openRequested(args.files);
    else if (restored == 0 && Prefs::flag(QStringLiteral("general.newFileOnStart")))
        window.newDocument();
    window.show();

    // Work that isn't needed for the first paint.
    QTimer::singleShot(0, &app, [&] {
        registry.setWatchUserFiles(true);
        if (args.startupTime) {
            qInfo("startup: %lld ms to first paint", static_cast<long long>(startup.elapsed()));
            QTimer::singleShot(0, &app, &QApplication::quit);
            return;
        }
        // Our icon and menu entry for the task bar (Linux, real displays only).
        const QString platform = QGuiApplication::platformName();
        if (Prefs::flag(QStringLiteral("integration.desktopEntry")) && platform != QLatin1String("offscreen")
            && platform != QLatin1String("minimal"))
            QTimer::singleShot(1000, &app, [] { FileAssociations::installDesktopEntry(); });
        // PN: check the file associations at start (option) or when asked.
        if (args.checkAssoc || Prefs::flag(QStringLiteral("integration.checkOnStart")))
            QTimer::singleShot(500, &window, [&window, force = args.checkAssoc] { window.checkAssociations(force); });
    });
    return app.exec();
}
