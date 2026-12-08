#include "session/SessionStore.h"

#include "editor/TextFile.h"

#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QSysInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#endif

namespace SessionStore {

namespace {

bool processAlive(qint64 pid)
{
    if (pid <= 0)
        return false;
#ifdef Q_OS_WIN
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(pid));
    if (!h)
        return false;
    DWORD code = 0;
    const bool alive = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
    CloseHandle(h);
    return alive;
#else
    return ::kill(pid_t(pid), 0) == 0 || errno == EPERM;
#endif
}

bool writeAtomic(const QString &path, const QByteArray &bytes, QString *error)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QString why;
    if (TextFile::writeAtomic(path, bytes, &why))
        return true;
    if (error)
        *error = QStringLiteral("%1: %2").arg(QDir::toNativeSeparators(path), why);
    return false;
}

QString lockPath(const QString &name)
{
    return dir(name) + QStringLiteral("/session.lock");
}

bool parse(const QString &path, QJsonObject *out)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    *out = doc.object();
    return true;
}

} // namespace

QString root()
{
    return Settings::configDir() + QStringLiteral("/sessions");
}

QString dir(const QString &name)
{
    return root() + QLatin1Char('/') + name;
}

bool isValidName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("^[\\w .-]{1,64}$"), QRegularExpression::UseUnicodePropertiesOption);
    return re.match(name).hasMatch() && !name.contains(QLatin1String("..")) && name.trimmed() == name;
}

QStringList names()
{
    QStringList out;
    for (const QFileInfo &fi : QDir(root()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        if (QFileInfo::exists(fi.filePath() + QStringLiteral("/session.json"))
            || QFileInfo::exists(fi.filePath() + QStringLiteral("/session.json.bak")))
            out << fi.fileName();
    return out;
}

bool exists(const QString &name)
{
    return isValidName(name) && names().contains(name);
}

bool remove(const QString &name)
{
    return isValidName(name) && QDir(dir(name)).removeRecursively();
}

bool read(const QString &name, QJsonObject *out, bool *fromBackup, QString *error)
{
    if (fromBackup)
        *fromBackup = false;
    const QString path = dir(name) + QStringLiteral("/session.json");
    QJsonObject json;
    if (!parse(path, &json)) {
        if (!parse(path + QStringLiteral(".bak"), &json)) {
            if (error)
                *error = QFileInfo::exists(path) ? QObject::tr("The session file is damaged and has no usable backup")
                                                 : QObject::tr("No saved session");
            return false;
        }
        if (fromBackup)
            *fromBackup = true;
    }
    // Versions: 1 is current; a newer file is read as far as we understand it.
    if (json.value(QStringLiteral("version")).toInt() < 1)
        json.insert(QStringLiteral("version"), kVersion);
    *out = json;
    return true;
}

bool write(const QString &name, const QJsonObject &json, QString *error)
{
    const QString path = dir(name) + QStringLiteral("/session.json");
    QJsonObject j = json;
    j.insert(QStringLiteral("version"), kVersion);
    const QByteArray bytes = QJsonDocument(j).toJson(QJsonDocument::Indented);
    // The previous version as .bak (only if it was readable).
    QJsonObject previous;
    if (parse(path, &previous)) {
        QFile::remove(path + QStringLiteral(".bak"));
        QFile::copy(path, path + QStringLiteral(".bak"));
    }
    return writeAtomic(path, bytes, error);
}

bool isFileName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9_.-]{1,100}$"));
    return re.match(name).hasMatch() && !name.contains(QLatin1String("..")) && !name.startsWith(QLatin1Char('.'));
}

bool writeBuffer(const QString &name, const QString &file, const QByteArray &bytes, QString *error)
{
    if (!isFileName(file)) {
        if (error)
            *error = QCoreApplication::translate("SessionStore", "\"%1\" is not a file name for a session buffer.").arg(file);
        return false;
    }
    return writeAtomic(dir(name) + QStringLiteral("/buffers/") + file, bytes, error);
}

QByteArray readBuffer(const QString &name, const QString &file, bool *ok)
{
    QFile f(dir(name) + QStringLiteral("/buffers/") + file);
    *ok = isFileName(file) && f.open(QIODevice::ReadOnly);
    return *ok ? f.readAll() : QByteArray();
}

void removeBuffersExcept(const QString &name, const QSet<QString> &keep)
{
    QDir buffers(dir(name) + QStringLiteral("/buffers"));
    for (const QString &f : buffers.entryList(QDir::Files))
        if (!keep.contains(f))
            buffers.remove(f);
}

Lock lockState(const QString &name)
{
    QFile f(lockPath(name));
    if (!f.open(QIODevice::ReadOnly))
        return Lock::Free;
    const QList<QByteArray> parts = f.readAll().split('\n');
    const qint64 pid = parts.value(0).trimmed().toLongLong();
    const QString host = QString::fromUtf8(parts.value(1).trimmed());
    if (pid == QCoreApplication::applicationPid() && host == QSysInfo::machineHostName())
        return Lock::Free;   // our own
    // A lock from another computer (shared config folder) counts as held.
    if (host != QSysInfo::machineHostName())
        return Lock::Held;
    return processAlive(pid) ? Lock::Held : Lock::Stale;
}

bool lock(const QString &name)
{
    if (lockState(name) == Lock::Held)
        return false;
    const QByteArray content =
        QByteArray::number(QCoreApplication::applicationPid()) + '\n' + QSysInfo::machineHostName().toUtf8() + '\n';
    return writeAtomic(lockPath(name), content, nullptr);
}

void unlock(const QString &name)
{
    if (lockState(name) == Lock::Free)
        QFile::remove(lockPath(name));
}

QJsonObject migrateFromIni()
{
    // Version 0: the open files of the last run and the projects in pnqt.ini.
    QSettings &ini = Settings::ini();
    const QStringList files = ini.value(QStringLiteral("session/files")).toStringList();
    QJsonObject json;
    if (files.isEmpty() && !ini.contains(QStringLiteral("projects/group")) && !ini.contains(QStringLiteral("projects/open")))
        return json;
    const QString active = ini.value(QStringLiteral("session/active")).toString();
    QJsonArray windows;
    for (const QString &f : files)
        windows.append(QJsonObject{{QStringLiteral("kind"), QStringLiteral("document")},
                                   {QStringLiteral("path"), f},
                                   {QStringLiteral("active"), f == active}});
    json.insert(QStringLiteral("version"), kVersion);
    json.insert(QStringLiteral("windows"), windows);
    QJsonObject projects;
    projects.insert(QStringLiteral("group"), ini.value(QStringLiteral("projects/group")).toString());
    projects.insert(QStringLiteral("open"), QJsonArray::fromStringList(ini.value(QStringLiteral("projects/open")).toStringList()));
    projects.insert(QStringLiteral("name"), ini.value(QStringLiteral("projects/name")).toString());
    projects.insert(QStringLiteral("active"), ini.value(QStringLiteral("projects/active")).toString());
    json.insert(QStringLiteral("projects"), projects);
    return json;
}

} // namespace SessionStore
