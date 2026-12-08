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
        bool ours = false;
        if (d.isEmpty()) {
            d = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                + QStringLiteral("/pnqt");
            ours = true;
        }
        QDir().mkpath(d);
#ifdef Q_OS_UNIX
        // For the user only: unsaved text of the session, the MCP token and
        // recent file names are in here. (A folder the user named, or the
        // portable one, is left as it is.)
        if (ours)
            QFile::setPermissions(d, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#else
        Q_UNUSED(ours);
#endif
        return d;
    }();
    return dir;
}

QString userSchemesDir() { return configDir() + QStringLiteral("/schemes"); }
QString userThemesDir() { return configDir() + QStringLiteral("/themes"); }

// The options of the General page were stored as "general/...". Qt's INI
// format keeps the section name "General" for keys without a group and
// writes ours as [%General], which it reads back as "General/..." (capital
// G): where keys are case-sensitive (Linux) the values were lost with every
// restart. They are "app/..." now; what an old file holds is taken over.
void migrate(QSettings &settings)
{
    const QStringList keys = settings.allKeys();
    for (const QString &key : keys) {
        if (!key.startsWith(QLatin1String("general/"), Qt::CaseInsensitive))
            continue;
        const QString now = QStringLiteral("app/") + key.mid(8);
        if (!settings.contains(now))
            settings.setValue(now, settings.value(key));
        settings.remove(key);
    }
}

QSettings &ini()
{
    static QSettings settings(configDir() + QStringLiteral("/pnqt.ini"), QSettings::IniFormat);
    static const bool migrated = (migrate(settings), true);
    Q_UNUSED(migrated);
    return settings;
}

} // namespace Settings
