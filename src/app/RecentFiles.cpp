#include "app/RecentFiles.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace {

QString normalized(const QString &path)
{
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

bool samePath(const QString &a, const QString &b)
{
#ifdef Q_OS_WIN
    return a.compare(b, Qt::CaseInsensitive) == 0;
#else
    return a == b;
#endif
}

} // namespace

void RecentFiles::add(const QString &path)
{
    const QString p = normalized(path);
    remove(p);
    m_files.prepend(p);
    while (m_files.size() > m_max)
        m_files.removeLast();
}

void RecentFiles::remove(const QString &path)
{
    const QString p = normalized(path);
    m_files.erase(std::remove_if(m_files.begin(), m_files.end(),
                                 [&](const QString &f) { return samePath(f, p); }),
                  m_files.end());
}

void RecentFiles::setMaxSize(int n)
{
    m_max = std::clamp(n, 1, 50);
    while (m_files.size() > m_max)
        m_files.removeLast();
}

void RecentFiles::load(QSettings &ini, const QString &key)
{
    m_files.clear();
    const QStringList stored = ini.value(key).toStringList();
    for (auto it = stored.crbegin(); it != stored.crend(); ++it)
        add(*it);
}

void RecentFiles::save(QSettings &ini, const QString &key) const
{
    ini.setValue(key, m_files);
}
