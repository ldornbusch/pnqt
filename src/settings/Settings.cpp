#include "settings/Settings.h"

#include <QDir>
#include <QStandardPaths>

namespace Settings {

QString configDir()
{
    static const QString dir = [] {
        QString d = qEnvironmentVariable("PNQT_CONFIG_DIR");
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
