#include "settings/Settings.h"

#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>

namespace Settings {

QString configDir()
{
    static const QString dir = [] {
        QString d = qEnvironmentVariable("PNQT_CONFIG_DIR");
        // Portable mode: a file "portable" next to the program.
        if (d.isEmpty() && QCoreApplication::instance()) {
            const QString app = QCoreApplication::applicationDirPath();
            if (QFileInfo::exists(app + QStringLiteral("/portable")))
                d = app + QStringLiteral("/settings");
        }
        if (d.isEmpty())
            d = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                + QStringLiteral("/pnqt");
        QDir().mkpath(d);
        return d;
    }();
    return dir;
}

QString userSchemesDir() { return configDir() + QStringLiteral("/schemes"); }
QString userThemesDir() { return configDir() + QStringLiteral("/themes"); }

QSettings &ini()
{
    static QSettings settings(configDir() + QStringLiteral("/pnqt.ini"), QSettings::IniFormat);
    return settings;
}

} // namespace Settings
