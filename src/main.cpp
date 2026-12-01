#include "app/MainWindow.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QTimer>

int main(int argc, char *argv[])
{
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
