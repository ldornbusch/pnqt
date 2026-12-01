#include "app/MainWindow.h"
#include "prefs/Registry.h"
#include "schemes/PnSchemeImport.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QTimer>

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

} // namespace

int main(int argc, char *argv[])
{
    if (isImport(argc, argv))
        return importSchemes(argc, argv);

    QElapsedTimer startup;
    startup.start();

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("pnqt"));
    QApplication::setApplicationDisplayName(QStringLiteral("Programmer's Notepad"));
    QApplication::setApplicationVersion(QStringLiteral(PNQT_VERSION));
    QApplication::setOrganizationName(QStringLiteral("pnqt"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Programmer's Notepad (PN-Qt)"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption timing(QStringLiteral("startup-time"),
                              QStringLiteral("Print the time to first paint and quit."));
    parser.addOption(timing);
    // Handled before the GUI starts (importSchemes); listed for --help.
    parser.addOption(QCommandLineOption(QStringLiteral("import-scheme"),
                                        QStringLiteral("Convert a Programmer's Notepad .scheme file to a PN-Qt scheme "
                                                       "(with --output-dir DIR, --force) and quit."),
                                        QStringLiteral("file")));
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Files to open."),
                                 QStringLiteral("[files...]"));
    parser.process(app);

    SchemeRegistry &registry = SchemeRegistry::instance();
    registry.load();
    ThemeManager::instance().init();

    MainWindow window;
    const QStringList files = parser.positionalArguments();
    const int restored = window.restoreSession();   // Options > General: remember open files
    if (!files.isEmpty())
        window.openFiles(files);
    else if (restored == 0 && Prefs::flag(QStringLiteral("general.newFileOnStart")))
        window.newDocument();
    window.show();

    // Work that isn't needed for the first paint.
    QTimer::singleShot(0, &app, [&] {
        registry.setWatchUserFiles(true);
        if (parser.isSet(timing)) {
            qInfo("startup: %lld ms to first paint", static_cast<long long>(startup.elapsed()));
            QTimer::singleShot(0, &app, &QApplication::quit);
        }
    });
    return app.exec();
}
