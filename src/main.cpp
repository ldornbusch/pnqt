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

#include <QApplication>
#include <QIcon>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QTimer>

#include <cstdio>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

// pnqt --import-scheme FILE... [--output-dir DIR] [--force]: converts PN
// .scheme files without starting the GUI (works without a display).
bool isImport(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], "--import-scheme") == 0 || qstrncmp(argv[i], "--import-scheme=", 16) == 0)
            return true;
    return false;
}

int importSchemes(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("pnqt"));
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Converts Programmer's Notepad .scheme files to PN-Qt schemes."));
    parser.addHelpOption();
    QCommandLineOption import(QStringLiteral("import-scheme"),
                              QStringLiteral("PN .scheme file to convert (repeatable)."), QStringLiteral("file"));
    QCommandLineOption output(QStringLiteral("output-dir"),
                              QStringLiteral("Where to write the .toml files (default: <config>/schemes)."),
                              QStringLiteral("dir"));
    QCommandLineOption force(QStringLiteral("force"), QStringLiteral("Overwrite existing files."));
    parser.addOptions({import, output, force});
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("More .scheme files."), QStringLiteral("[files...]"));
    parser.process(app);
    SchemeRegistry::instance().load();   // built-in extensions for languages extmap.dat lacks
    return PnSchemeImport::run(parser.values(import) + parser.positionalArguments(), parser.value(output),
                               parser.isSet(force));
}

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
    if (isImport(argc, argv))
        return importSchemes(argc, argv);
    // pnqt --mcp [--mcp-port N]: stdio bridge for AI clients that start the
    // MCP server as a program; it talks to the running editor (started if
    // needed) over its localhost HTTP endpoint. No display needed.
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--mcp") != 0)
            continue;
        QCoreApplication app(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("pnqt"));
        QCoreApplication::setOrganizationName(QStringLiteral("pnqt"));
        int port = Prefs::number(QStringLiteral("mcp.port"));
        for (int j = 1; j + 1 < argc; ++j)
            if (qstrcmp(argv[j], "--mcp-port") == 0)
                port = QByteArray(argv[j + 1]).toInt();
        return Mcp::runStdioBridge(quint16(port), QCoreApplication::applicationFilePath());
    }

    // --help and --version need no window system: answered before the
    // application object that would connect to one (a server without a
    // display, a build script).
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a != "--help" && a != "-h" && a != "-?" && a != "--version" && a != "-v")
            continue;
        QCoreApplication app(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("pnqt"));
        QCoreApplication::setOrganizationName(QStringLiteral("pnqt"));
        Translation::install(&app);
        const CommandLine::Args args = CommandLine::parse(app.arguments().mid(1), QDir::currentPath());
        if (!args.help && !args.version)
            break;   // it was the value of another option
#ifdef Q_OS_WIN
        // A program for the desktop has no console of its own: write to
        // the one it was started from.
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
