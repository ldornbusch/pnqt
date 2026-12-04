#include "app/FileAssociations.h"

#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace FileAssociations {

namespace {

Runner &runner()
{
    static Runner r;
    return r;
}

QString run(const QString &program, const QStringList &args)
{
    if (runner())
        return runner()(program, args);
    QProcess p;
    p.start(program, args);
    if (!p.waitForFinished(5000) || p.exitStatus() != QProcess::NormalExit)
        return QString();
    return QString::fromLocal8Bit(p.readAllStandardOutput());
}

QString methodKey(Method m)
{
    switch (m) {
    case Method::Open: return QStringLiteral("open");
    case Method::Edit: return QStringLiteral("edit");
    case Method::EditWith: return QStringLiteral("editwith");
    }
    return QStringLiteral("open");
}

Method methodFromKey(const QString &k)
{
    if (k == QLatin1String("edit"))
        return Method::Edit;
    if (k == QLatin1String("editwith"))
        return Method::EditWith;
    return Method::Open;
}

#ifdef Q_OS_WIN
QString exe()
{
    return QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
}
QString command()
{
    return QStringLiteral("\"%1\" \"%2\"").arg(exe(), QStringLiteral("%1"));
}
#endif

} // namespace

QList<Entry> load()
{
    QSettings &ini = Settings::ini();
    QList<Entry> out;
    const int n = ini.beginReadArray(QStringLiteral("associations"));
    for (int i = 0; i < n; ++i) {
        ini.setArrayIndex(i);
        out.append({ini.value(QStringLiteral("extension")).toString(),
                    methodFromKey(ini.value(QStringLiteral("method")).toString())});
    }
    ini.endArray();
    return out;
}

void save(const QList<Entry> &list)
{
    QSettings &ini = Settings::ini();
    ini.remove(QStringLiteral("associations"));
    ini.beginWriteArray(QStringLiteral("associations"), int(list.size()));
    for (int i = 0; i < list.size(); ++i) {
        ini.setArrayIndex(i);
        ini.setValue(QStringLiteral("extension"), list[i].extension);
        ini.setValue(QStringLiteral("method"), methodKey(list[i].method));
    }
    ini.endArray();
    ini.sync();
}

QList<QPair<QString, Method>> methodChoices()
{
#ifdef Q_OS_WIN
    return {{QCoreApplication::translate("FileAssociations", "Open"), Method::Open},
            {QCoreApplication::translate("FileAssociations", "Edit"), Method::Edit},
            {QCoreApplication::translate("FileAssociations", "Edit with PN-Qt"), Method::EditWith}};
#else
    // Linux has no separate "Edit" action: Open and Edit are the same.
    return {{QCoreApplication::translate("FileAssociations", "Open (default application)"), Method::Open},
            {QCoreApplication::translate("FileAssociations", "Offer in \"Open With\" only"), Method::EditWith}};
#endif
}

QString methodName(Method m)
{
    for (const auto &[label, method] : methodChoices())
        if (method == m)
            return label;
    return methodChoices().first().first;
}

void setRunner(Runner r)
{
    runner() = std::move(r);
}

QString mimeType(const QString &extension)
{
    const QMimeType t = QMimeDatabase().mimeTypeForFile(QStringLiteral("x.") + extension, QMimeDatabase::MatchExtension);
    return t.isValid() ? t.name() : QStringLiteral("text/plain");
}

QString desktopName()
{
    // Not "pnqt.desktop": distrobox names its entry for a box "pnqt" that way.
    return QStringLiteral("pn-qt.desktop");
}

QString desktopFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications/") + desktopName();
}

QString desktopFileText(const QList<Entry> &list)
{
    QStringList types{QStringLiteral("text/plain")};
    for (const Entry &e : list) {
        const QString t = mimeType(e.extension);
        if (!types.contains(t))
            types << t;
    }
    QString exec = QCoreApplication::applicationFilePath();
    if (const QByteArray appImage = qgetenv("APPIMAGE"); !appImage.isEmpty())
        exec = QString::fromLocal8Bit(appImage);   // the AppImage, not its mount point
    return QStringLiteral("[Desktop Entry]\n"
                          "Type=Application\n"
                          "Name=PN-Qt\n"
                          "GenericName=Text Editor\n"
                          "Comment=Programmer's Notepad for Linux and Windows\n"
                          "Exec=\"%1\" %F\n"
                          "Icon=pnqt\n"
                          "Terminal=false\n"
                          "Categories=Development;TextEditor;Utility;\n"
                          "MimeType=%2;\n"
                          "X-PNQt-Generated=true\n")
        .arg(exec, types.join(QLatin1Char(';')));
}

bool isOurs(const Entry &e)
{
#ifdef Q_OS_WIN
    QSettings classes(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"), QSettings::NativeFormat);
    if (e.method == Method::EditWith)
        return classes.value(QStringLiteral("*/shell/Edit with PN-Qt/command/.")).toString().contains(exe(), Qt::CaseInsensitive);
    const QString progId = classes.value(QStringLiteral(".%1/.").arg(e.extension)).toString();
    const QString verb = e.method == Method::Edit ? QStringLiteral("edit") : QStringLiteral("open");
    return !progId.isEmpty()
           && classes.value(QStringLiteral("%1/shell/%2/command/.").arg(progId, verb)).toString().contains(exe(), Qt::CaseInsensitive);
#else
    const QString mime = mimeType(e.extension);
    if (e.method == Method::EditWith) {
        QFile f(desktopFilePath());
        return f.open(QIODevice::ReadOnly) && QString::fromUtf8(f.readAll()).contains(mime + QLatin1Char(';'));
    }
    return run(QStringLiteral("xdg-mime"), {QStringLiteral("query"), QStringLiteral("default"), mime}).trimmed()
           == desktopName();
#endif
}

QList<Entry> conflicts(const QList<Entry> &list)
{
    QList<Entry> out;
    for (const Entry &e : list)
        if (!isOurs(e))
            out << e;
    return out;
}

bool apply(const QList<Entry> &list, QString *error)
{
#ifdef Q_OS_WIN
    QSettings classes(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"), QSettings::NativeFormat);
    for (const Entry &e : list) {
        if (e.method == Method::EditWith) {
            classes.setValue(QStringLiteral("*/shell/Edit with PN-Qt/command/."), command());
            continue;
        }
        QString progId = classes.value(QStringLiteral(".%1/.").arg(e.extension)).toString();
        if (progId.isEmpty() || e.method == Method::Open) {
            progId = QStringLiteral("PNQt.%1").arg(e.extension);
            classes.setValue(QStringLiteral(".%1/.").arg(e.extension), progId);
        }
        const QString verb = e.method == Method::Edit ? QStringLiteral("edit") : QStringLiteral("open");
        classes.setValue(QStringLiteral("%1/shell/%2/command/.").arg(progId, verb), command());
        classes.setValue(QStringLiteral("%1/DefaultIcon/.").arg(progId), exe() + QStringLiteral(",0"));
    }
    classes.sync();
    if (classes.status() != QSettings::NoError) {
        if (error)
            *error = QCoreApplication::translate("FileAssociations", "Could not write to the registry");
        return false;
    }
    return true;
#else
    const QString path = desktopFilePath();
    {
        // Never overwrite a desktop entry someone else wrote.
        QFile old(path);
        if (old.open(QIODevice::ReadOnly) && !old.readAll().contains("X-PNQt-Generated=true")) {
            if (error)
                *error = QCoreApplication::translate("FileAssociations", "%1 exists and was not written by PN-Qt; "
                                                                         "move it away first").arg(path);
            return false;
        }
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    const QByteArray text = desktopFileText(list).toUtf8();
    if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size() || !f.commit()) {
        if (error)
            *error = QCoreApplication::translate("FileAssociations", "Could not write %1: %2").arg(path, f.errorString());
        return false;
    }
    run(QStringLiteral("update-desktop-database"), {QFileInfo(path).absolutePath()});   // optional
    QStringList failed;
    for (const Entry &e : list) {
        if (e.method == Method::EditWith)
            continue;
        if (run(QStringLiteral("xdg-mime"), {QStringLiteral("default"), desktopName(), mimeType(e.extension)})
                .isNull())
            failed << e.extension;
    }
    if (!failed.isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("FileAssociations", "xdg-mime failed for: %1 (is xdg-utils installed?)")
                         .arg(failed.join(QStringLiteral(", ")));
        return false;
    }
    return true;
#endif
}

} // namespace FileAssociations
