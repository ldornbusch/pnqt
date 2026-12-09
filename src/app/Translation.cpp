#include "app/Translation.h"

#include "settings/Settings.h"

#include <QCoreApplication>
#include <QHash>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace Translation {

namespace {

// A language counts once its translation has texts: an empty one would only
// switch Qt's own buttons and leave the rest English.
bool hasTranslation(const QString &lang)
{
    if (lang == QLatin1String("en"))
        return true;
    // Asked each time the help opens: load each file once.
    static QHash<QString, bool> known;
    if (auto it = known.constFind(lang); it != known.cend())
        return *it;
    QTranslator t;
    const bool has = t.load(QStringLiteral(":/i18n/pnqt_%1.qm").arg(lang)) && !t.isEmpty();
    known.insert(lang, has);
    return has;
}

} // namespace

QString language()
{
    // Read before the options registry exists, on purpose: the registry
    // translates its labels when it is built, so it must come after the
    // translation is installed. Key and default as interface.language.
    const QString chosen = Settings::ini().value(QStringLiteral("interface/language"), QStringLiteral("auto")).toString();
    if (chosen != QLatin1String("auto") && hasTranslation(chosen))
        return chosen;
    for (const QString &ui : QLocale::system().uiLanguages()) {
        const QString lang = ui.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('_'), 0, 0).toLower();
        if (hasTranslation(lang))
            return lang;
    }
    return QStringLiteral("en");
}

void install(QCoreApplication *app)
{
    const QString file = qEnvironmentVariable("PNQT_TRANSLATION");
    const QString lang = language();
    if (file.isEmpty() && lang == QLatin1String("en"))
        return;
    auto *own = new QTranslator(app);
    if (own->load(file.isEmpty() ? QStringLiteral(":/i18n/pnqt_%1.qm").arg(lang) : file))
        app->installTranslator(own);
    // Qt's texts (OK, Cancel, the file dialog): next to the program on
    // Windows, from the Qt installation on Linux.
    auto *qt = new QTranslator(app);
    const QString name = QStringLiteral("qtbase_%1").arg(lang);
    if (qt->load(name, QCoreApplication::applicationDirPath() + QStringLiteral("/translations"))
        || qt->load(name, QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app->installTranslator(qt);
}

} // namespace Translation
